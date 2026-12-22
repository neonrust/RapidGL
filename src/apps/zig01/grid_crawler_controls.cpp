#include "grid_crawler_controls.h"

#include "component/movement.h"
#include "component/player_controlled.h"
#include "component/transform.h"
#include "constants.h"
#include "log.h"
#include "game_time.h"

#include <entt/entity/registry.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec2.hpp>

using namespace std::literals;

enum class Facing : uint8_t
{
	North = 0,
	East,
	South,
	West
};

constexpr Facing s_turn_right_facing[] = {
	Facing::East,  // fron north, etc
	Facing::South,
	Facing::West,
	Facing::North,
};
constexpr Facing s_turn_left_facing[] = {
	Facing::West,  // from north, etc
	Facing::North,
	Facing::East,
	Facing::South,
};
constexpr GridDistance s_facing_step[] = {
	{  0, 0, -1 }, // north, etc
	{  1, 0,  0 },
	{  0, 0,  1 },
	{ -1, 0,  0 },
};


namespace component
{

struct GridCrawlerState        // logical state, always present
{
	GridPos pos;
	Facing  facing  { Facing::North };
};
struct GridMove
{
	GridPos to_pos;
	Facing  to_facing;

	RGL::seconds_f elapsed  { 0 };
	RGL::seconds_f duration { 0 };
};

}

// Bézier blending (a.k.a. S-curve, I think)
static float smoothstep(float t)
{
	return t * t * (3.f - 2.f*t);
}

// Y-up; north = -Z; turning right is negative about +Y (same sign as look_orientation's -look.x)
static float facing_yaw(Facing facing)
{
	return -float(facing) * glm::half_pi<float>();
}

static glm::quat look_orientation(glm::vec2 look)
{
	return glm::angleAxis(glm::radians(-look.x), AXIS_Y) * glm::angleAxis(glm::radians(-look.y), AXIS_X);
}

GridCrawlerControls::GridCrawlerControls(float grid_size) :
	EntitySystem("crawler"),
	_grid_size(grid_size)
{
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

		// TODO: set GridCrawler component to the intended target grid (step) or target yaw
		if((commands.any_move() or commands.look_enable) and not entities.try_get<component::GridMove>(entity_id))
		{
			if(commands.any_move())
			{
				const auto is_left = commands.turn_left > 0;

				if(is_left or commands.turn_right > 0)
				{
					const auto &next_facing_table = is_left? s_turn_left_facing: s_turn_right_facing;
					const auto to_facing = next_facing_table[uint8_t(crawler.facing)];

					component::GridMove crawl {
						.to_pos = crawler.pos,
						.to_facing = to_facing,
						.elapsed  = RGL::seconds_f(0),
						.duration = params.turn_duration,
					};
					entities.emplace<component::GridMove>(entity_id, crawl);
				}
				else
				{
					const auto to_pos = crawler.pos + s_facing_step[uint8_t(crawler.facing)];

					component::GridMove crawl {
						.to_pos = to_pos,
						.to_facing = crawler.facing,
						.elapsed  = RGL::seconds_f(0),
						.duration = params.step_duration,
					};
					entities.emplace<component::GridMove>(entity_id, crawl);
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
	for(const auto &[entity_id, crawler, transform]: crawlers .each())
	{
		auto   pos = crawler.pos * _grid_size;
		float  yaw = facing_yaw(crawler.facing);

		if(auto *move = entities.try_get<component::GridMove>(entity_id))
		{
			const bool is_move = move->to_pos != crawler.pos;
			const bool is_turn = move->to_facing != crawler.facing;

			bool turn_xor_move = is_move != is_turn;  // not both

			// since `GridMove` can be created by anyone (e.g. AI), it needs to be validated
			const auto valid_move = turn_xor_move and is_move and is_valid_move(crawler.pos, move->to_pos);
			assert(valid_move);
			if(valid_move)
			{
				// TODO: announce the move to the map; the agent will be moved instantly to the new grid

				move->elapsed += frame_time;
				const float t = std::min(1.f, float(move->elapsed / move->duration));
				pos = glm::mix(pos, move->to_pos * _grid_size, t);

				if(move->to_facing != crawler.facing)
				{
					const float t_smooth = smoothstep(t);
					yaw = glm::mix(yaw, facing_yaw(move->to_facing), t_smooth);
				}

				if(t == 1.f)  // we've arrived
					entities.remove<component::GridMove>(entity_id);
			}
			else
				entities.remove<component::GridMove>(entity_id);
		}
		// if there's no `GridMove`, the agent should be non-moving, write velocity intent = 0 ?

		const auto velocity = (pos - transform.position()) / frame_time_f;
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
	// keep existing or create zero-values
	std::ignore = entities.get_or_emplace<RGL::component::MovementParams>(entity_id);
	std::ignore = entities.get_or_emplace<component::GridMovementParams>(entity_id);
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

bool GridCrawlerControls::is_valid_move(const GridPos &from, const GridPos &to)
{
	if((from - to).L1() != 1)
		return false;

	// TODO: check if it's valid (e.g. only one step in either direction
	//   also ask map
	// if(not _move_verify_cb(from, to))
	// 	return false;

	return true;
}
