#include "free_fly_controls.h"

#include "component/player_controlled.h"
#include "component/transform.h"
#include "component/control_scheme/free_fly.h"
#include "constants.h"
#include "log.h"

#include <entt/entity/registry.hpp>

#include <glm/gtc/matrix_transform.hpp>

namespace RGL::system
{

// 'look' is in degrees, in mouse terms: x = yaw (positive turns right), y = pitch (positive looks down).
//   Turning right/looking down are negative rotations about +Y/+X, hence the negations.
//   Yaw is about the world's Y; pitch about the (yawed) local X, i.e. no roll.
static glm::quat look_orientation(glm::vec2 look)
{
	return glm::angleAxis(glm::radians(-look.x), AXIS_Y) * glm::angleAxis(glm::radians(-look.y), AXIS_X);
}

FreeFlyControls::FreeFlyControls() :
	EntitySystem("free_fly")
{
}

void FreeFlyControls::update(entt::registry &entities, [[maybe_unused]] std::chrono::nanoseconds frame_time)
{
	const auto players = entities.view<component::PlayerControlled, component::Transform>();
	for(const auto &[entity_id, player, transform]: players.each())
	{
		auto *old_commands = entities.try_get<component::control_scheme::FreeFly>(entity_id);
		const auto commands = process_input(player.player_id, old_commands);
		entities.emplace_or_replace<component::control_scheme::FreeFly>(entity_id, commands);
	}

	const auto cmd_agents = entities.view<component::control_scheme::FreeFly, component::Transform>();
	for(const auto &[entity_id, commands, transform]: cmd_agents.each())
	{
		component::VelocityIntent vel_intent;

		glm::vec3 v { 0 };
		v += transform.direction() * (commands.forward - commands.back);
		v += AXIS_Y * (commands.up - commands.down);
		v += (transform.orientation() * AXIS_X) * (commands.right - commands.left);

		if(v != glm::vec3(0))
		{
			const auto speed = _normal_speed * glm::mix(1.f, _faster_factor, commands.faster) * glm::mix(1.f, _slower_factor, commands.slower);
			// OR: std::pow(s_speed_up_factor, commands.faster)

			// never faster than 'speed' (even diagonally)
			vel_intent.value = glm::normalize(v) * speed;
		}

		entities.emplace_or_replace<decltype(vel_intent)>(entity_id, vel_intent);


		component::OrientationIntent ori_intent {
			.value = look_orientation(commands.look),
		};
		entities.emplace_or_replace<decltype(ori_intent)>(entity_id, ori_intent);
	}
}

void FreeFlyControls::attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id)
{
	const auto &transform = entities.get<component::Transform>(entity_id);

	// get current "look" direction  (inverse of look_orientation(); any roll is dropped)
	const auto angles = transform.orientation_yxz();  // yaw, pitch, roll (radians)
	const glm::vec2 look { -glm::degrees(angles.x), -glm::degrees(angles.y) };
	// if(_players.contains(player_id))
	_players[player_id].look.set_infinite_value(look);

	entities.emplace_or_replace<component::PlayerControlled>(entity_id, player_id);
	entities.emplace_or_replace<component::control_scheme::FreeFly>(entity_id, component::control_scheme::FreeFly{
																				   .look = look,
																			   });
	std::ignore = entities.get_or_emplace<component::MovementParams>(entity_id);  // keep existing or create zero-value
}

void FreeFlyControls::attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id, const FreeFlyBinds &binds)
{
	set_binds(player_id, binds);
	attach_player(entities, entity_id, player_id);
}

bool FreeFlyControls::detach_player(entt::registry &entities, entt::entity entity_id)
{
	auto *player_ctrl = entities.try_get<component::PlayerControlled>(entity_id);
	if(not player_ctrl)
		return false;

	const auto player_id = player_ctrl->player_id;
	_players.erase(player_id);

	entities.remove<component::PlayerControlled, component::control_scheme::FreeFly>(entity_id);
	return true;
}

void FreeFlyControls::set_binds(uint32_t player_id, const FreeFlyBinds &binds)
{
	_players[player_id] = binds;
}

const FreeFlyBinds &FreeFlyControls::binds(uint32_t player_id) const
{
	auto found = _players.find(player_id);

	if(found == _players.end())
	{
		Log::warning("fly| No binds for player {} exist", player_id);
		static FreeFlyBinds _binds;
		return _binds;
	}

	return found->second;
}

void FreeFlyControls::set_params(entt::registry &entities, entt::entity entity_id, float speed, float faster_factor, float slower_factor)
	// pre(speed > 0 and fast_factor > 0 and slow_factor > 0 and slow_factor < fast_factor)
{
	assert(speed > 0);
	assert(faster_factor > 0);
	assert(slower_factor > 0);
	assert(slower_factor < faster_factor);

	_normal_speed = speed;
	_faster_factor = std::abs(faster_factor);
	_slower_factor = std::abs(slower_factor);
}

FreeFlyControls::Commands FreeFlyControls::process_input(uint32_t player_id, const component::control_scheme::FreeFly *old_commands)
{
	assert(_players.size() > player_id);
	if(player_id >= _players.size())
		return {};

	auto &binds = _players[player_id];

	Commands cmds;
	cmds.forward =     binds.forward? 1.f: 0.f;
	cmds.back =        binds.back?    1.f: 0.f;
	cmds.left =        binds.left?    1.f: 0.f;
	cmds.right =       binds.right?   1.f: 0.f;
	cmds.up =          binds.up?      1.f: 0.f;
	cmds.down =        binds.down?    1.f: 0.f;
	cmds.faster =      binds.faster?  1.f: 0.f;
	cmds.slower =      binds.slower?  1.f: 0.f;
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

} // RGL::system;
