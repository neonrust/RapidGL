#include "grid_crawler_controls.h"

#include "component/movement.h"
#include "component/player_controlled.h"
#include "component/transform.h"
#include "constants.h"
#include "formatters_entt.h"
#include "formatters_glm.h"
#include "log.h"
#include "game_time.h"

#include <entt/entity/registry.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec2.hpp>

using namespace std::literals;
using namespace std::chrono;

namespace crawler
{

enum class Facing : uint8_t
{
	North = 0,
	East,
	South,
	West
};

enum class StepDir : int8_t
{
	None = -1,
	Forward = 0,
	Right,
	Backward,
	Left,
};

// direction of travel when moving forward in each Facing direction
//   offset (wrapping) with `StepDir`
constexpr GridDiff s_facing_direction[4] = {
	{  0, 0, -1 }, // north
	{  1, 0,  0 }, // east
	{  0, 0,  1 }, // south
	{ -1, 0,  0 }  // west
};

// which move direction is the result when facing `facing` direction and stepping in the relative `step_dir` direction.
[[nodiscard]] static GridDiff step_move_dir(Facing facing, StepDir step_dir)
{
	return s_facing_direction[(uint8_t(facing) + uint8_t(step_dir)) % 4];
}

[[nodiscard]] static StepDir step_from_cmds(const GridCrawlerControls::Commands &cmds)
{
	using enum StepDir;

	if(cmds.forward - cmds.backward > 0)
		return Forward;
	if(cmds.right - cmds.left > 0)
		return Right;
	else if(cmds.backward - cmds.forward > 0)
		return Backward;
	else if(cmds.left - cmds.right > 0)
		return Left;
	return None;
}
[[nodiscard]] static Facing turn_facing_from_cmds(Facing facing, const GridCrawlerControls::Commands &cmds)
{
	using enum Facing;

	if(cmds.turn_left - cmds.turn_right > 0)
		return Facing((4 + uint8_t(facing) - 1) % 4);  // same as +3  :)
	else if(cmds.turn_right - cmds.turn_left > 0)
		return Facing((uint8_t(facing) + 1) % 4);

	return facing;
}

namespace component
{

struct GridCrawlerState        // logical state, always present
{
	GridPos position { 0, 0, 0 };
	Facing  facing  { Facing::North };
};
struct GridMove
{
	GridMove( GridPos pos, Facing facing, nanoseconds dur) :
		to_position(pos),
		to_facing(facing),
		elapsed(0),
		duration(dur),
		_validated(false)
	{
	}

	GridPos to_position;
	Facing  to_facing;

	RGL::seconds_f elapsed  { 0 };
	RGL::seconds_f duration { 0 };

	[[nodiscard]] inline bool is_step_valid() const { return _validated; }

private:
	friend GridCrawlerControls;
	bool _validated { false };
};

bool GridCrawlCommands::any_move() const
{
	// return true, if a move key is pressed, and only one
	const auto num_pressed = 0
		+ (forward    > 0? 1: 0)
		+ (backward   > 0? 1: 0)
		+ (left       > 0? 1: 0)
		+ (right      > 0? 1: 0)
		+ (turn_left  > 0? 1: 0)
		+ (turn_right > 0? 1: 0);
	return num_pressed == 1;
}

}

// Bézier blending (a.k.a. S-curve, I think)
[[nodiscard]] static float smoothstep(float t)
{
	return t * t * (3.f - 2.f*t);
}

// Y-up; north = -Z; turning right is negative about +Y (same sign as look_orientation's -look.x)
[[nodiscard]] static float facing_yaw(Facing facing)
{
	return -float(facing) * glm::half_pi<float>();
}

[[nodiscard]] static glm::quat look_orientation(glm::vec2 look)
{
	return glm::angleAxis(glm::radians(-look.x), AXIS_Y) * glm::angleAxis(glm::radians(-look.y), AXIS_X);
}

GridCrawlerControls::GridCrawlerControls(float grid_size) :
	EntitySystem("crawler"),
	_grid_size(grid_size)
{
	_map.is_walkable_path = [](auto, auto) { return true; };
	_map.confirm_move     = [](auto) {};
}

void GridCrawlerControls::update(entt::registry &entities, [[maybe_unused]] std::chrono::nanoseconds frame_time)
{
	const auto frame_time_f = float(duration_cast<RGL::seconds_f>(frame_time).count());

	const auto players = entities.view<RGL::component::PlayerControlled, component::GridCrawlerState, component::GridMovementParams, RGL::component::Transform>();
	for(const auto &[entity_id, player, crawler, params, transform]: players.each())
	{
		auto *old_commands = entities.try_get<Commands>(entity_id);
		const auto commands = process_input(player.player_id, old_commands);
		entities.emplace_or_replace<Commands>(entity_id, commands);

		const auto any_move = commands.any_move();

		if((any_move or commands.look_enable) and not entities.try_get<component::GridMove>(entity_id))
		{
			if(any_move)
			{
				const auto is_turn_left = commands.turn_left > 0;

				if(is_turn_left or commands.turn_right > 0)
				{
					const auto to_facing = turn_facing_from_cmds(crawler.facing, commands);

					entities.emplace<component::GridMove>(entity_id, crawler.position, to_facing, params.turn_duration);
				}
				else
				{
					const auto step_dir = step_from_cmds(commands);
					assert(step_dir != StepDir::None);
					const auto step_move = step_move_dir(crawler.facing, step_dir);
					const auto to_pos = crawler.position + step_move;

					entities.emplace<component::GridMove>(entity_id, to_pos, crawler.facing, params.step_duration);
				}
			}
		}
		else if(commands.look_enable)
		{
			// TODO: allow free look
			Log::debug("crawler free look");
		}
	}

	const auto crawlers = entities.view<component::GridCrawlerState, RGL::component::Transform>();
	for(const auto &[entity_id, crawler, transform]: crawlers.each())
	{
		auto   pos = crawler.position * _grid_size;
		float  yaw = facing_yaw(crawler.facing);

		if(auto *move_ = entities.try_get<component::GridMove>(entity_id); move_)
		{
			auto &move = *move_;

			const bool is_move = move.to_position != crawler.position;
			const bool is_turn = move.to_facing != crawler.facing;
			// can never be both
			assert(not (is_move and is_turn));
			if(is_move and is_turn)
			{
				Log::warning("crawl| entity {}, illegal GridMove (both turn and step)", entity_id);
				entities.remove<component::GridMove>(entity_id);
				continue;
			}

			// TODO: store 'start' in `GridMove` and compute `elapsed` on the fly
			//   that way, we don't need to update the `GridMove` component every time
			//   (and GridCrawlerControls needs to keep track of `now`)
			move.elapsed += frame_time;
			const float t = std::min(1.f, float(move.elapsed / move.duration));
			bool update_move { false };

			if(is_move)
			{
				// since `GridMove` can be created by anyone (e.g. AI), it needs to be validated
				if(move.is_step_valid() or is_valid_step(crawler.position, move.to_position))
				{
					// announce the move to the map; the agent will be moved instantly to the new grid
					//   validate & move should probably be one, atomic operation
					_map.confirm_move(move.to_position);

					pos = glm::mix(pos, move.to_position * _grid_size, t);
					move._validated = true;
					update_move = true;
				}
				else
				{
					entities.remove<component::GridMove>(entity_id);
					// but still write the `VelocityIntent` below
				}
			}
			else if(is_turn)
			{
				// ease in & out
				const float t_smooth = smoothstep(t);
				auto to_yaw = facing_yaw(move.to_facing);
				// turn the shortest direction
				to_yaw = yaw + std::remainder(to_yaw - yaw, glm::two_pi<float>());

				yaw = glm::mix(yaw, to_yaw, t_smooth);

				update_move = true;
			}
			else
				entities.remove<component::GridMove>(entity_id);

			if(t == 1.f)  // we've arrived
			{
				// update our state
				if(is_move)
					crawler.position = move.to_position;
				else if(is_turn)
					crawler.facing = move.to_facing;
				entities.replace<component::GridCrawlerState>(entity_id, crawler);

				entities.remove<component::GridMove>(entity_id);

				// TODO: confirm new position to map?
			}
			else if(update_move)
				entities.replace<component::GridMove>(entity_id, move);
			else
				entities.replace<component::GridMove>(entity_id, move);
		}

		const auto diff = pos - transform.position();
		const auto velocity = diff / frame_time_f;
		entities.emplace_or_replace<RGL::component::VelocityIntent>(entity_id, velocity);

		const auto orientation = glm::angleAxis(yaw, AXIS_Y);
		// if(auto *crawler = entities.try_get<component::control_scheme::GridCrawling>(entity_id); crawler)
		// 	orientation *= look_orientation(crawler->look);
		entities.emplace_or_replace<RGL::component::OrientationIntent>(entity_id, orientation);
	}

}

void GridCrawlerControls::attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id)
{
	const auto &transform = entities.get<RGL::component::Transform>(entity_id);

	// get current "look" direction  - inverse of look_orientation()
	const auto angles = transform.orientation_yxz();  // yaw, pitch, roll (radians)
	const glm::vec2 look { -glm::degrees(angles.x), -glm::degrees(angles.y) };
	// if(_players.contains(player_id))
	_players[player_id].look.set_infinite_value(look);

	entities.emplace_or_replace<RGL::component::PlayerControlled>(entity_id, player_id);
	entities.emplace_or_replace<Commands>(entity_id, Commands{
														 .look = look,
													 });
	// keep existing or create default
	std::ignore = entities.get_or_emplace<crawler::component::GridCrawlerState>(entity_id);
	std::ignore = entities.get_or_emplace<RGL::component::MovementParams>(entity_id);
	std::ignore = entities.get_or_emplace<component::GridMovementParams>(entity_id, default_step_duration, default_turn_duration);
	std::ignore = entities.get_or_emplace<RGL::component::Transform>(entity_id);

	Log::debug("crawl| player {} attached to {}", player_id, entity_id);
}

void GridCrawlerControls::attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id, const GridCrawlerBinds &binds)
{
	set_binds(player_id, binds);
	attach_player(entities, entity_id, player_id);
}

bool GridCrawlerControls::detach_player(entt::registry &entities, entt::entity entity_id)
{
	auto *player_ctrl = entities.try_get<RGL::component::PlayerControlled>(entity_id);
	if(not player_ctrl)
		return false;

	const auto player_id = player_ctrl->player_id;
	_players.erase(player_id);

	entities.remove<RGL::component::PlayerControlled, Commands, component::GridMovementParams>(entity_id);
	return true;
}

void GridCrawlerControls::set_binds(uint32_t player_id, const GridCrawlerBinds &binds)
{
	_players[player_id] = binds;
}

const GridCrawlerBinds &GridCrawlerControls::binds(uint32_t player_id) const
{
	auto found = _players.find(player_id);

	if(found == _players.end())
	{
		Log::warning("crawler| No binds set for player {}", player_id);
		static GridCrawlerBinds _binds;
		return _binds;
	}

	return found->second;
}

void GridCrawlerControls::set_params(entt::registry &entities, entt::entity entity_id, std::chrono::nanoseconds step_duration, std::chrono::nanoseconds  turn_duration)
{
	component::GridMovementParams params {
		.step_duration = step_duration,
		.turn_duration = turn_duration,
	};
	entities.emplace_or_replace<component::GridMovementParams>(entity_id, params);
}

void GridCrawlerControls::set_map_interface(const MapInterface &map_if)
{
	if(map_if.is_walkable_path)
		_map.is_walkable_path = map_if.is_walkable_path;
	if(map_if.confirm_move)
		_map.confirm_move = map_if.confirm_move;
}

GridCrawlerControls::Commands GridCrawlerControls::process_input(uint32_t player_id, const Commands *old_commands)
{
	auto found = _players.find(player_id);
	assert(found != _players.end());
	if(found == _players.end())
		return {};

	auto &binds = found->second;

	Commands cmds;
	cmds.forward     = binds.forward?    1.f: 0.f;
	cmds.backward    = binds.backward?   1.f: 0.f;
	cmds.left        = binds.left?       1.f: 0.f;
	cmds.right       = binds.right?      1.f: 0.f;
	cmds.turn_left   = binds.turn_left?  1.f: 0.f;
	cmds.turn_right  = binds.turn_right? 1.f: 0.f;
	cmds.look_enable = binds.look_enable;

	if(binds.look_enable)
	{
		if(not binds.look.is_infinite())
			binds.look.set_infinite(true);

		cmds.look = binds.look.value();
	}
	else
	{
		if(binds.look.is_infinite())
			binds.look.set_infinite(false);

		if(old_commands)
			cmds.look = old_commands->look;
	}

	return cmds;
}

bool GridCrawlerControls::is_valid_step(const GridPos &from, const GridPos &to)
{
	// move can only be a single step (one grid)
	if((from - to).L1() != 1)
		return false;

	if(not _map.is_walkable_path(from, to))
		return false;

	// TODO: check if it's valid (e.g. only one step in either direction
	//   also ask map
	// if(not _move_verify_cb(from, to))
	// 	return false;

	return true;
}

} // crawler