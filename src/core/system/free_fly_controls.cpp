#include "free_fly_controls.h"

#include "component/movement.h"
#include "component/player_controlled.h"
#include "component/transform.h"
#include "component/control_scheme/free_fly.h"
#include "constants.h"
#include "log.h"

#include <entt/entity/registry.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>

namespace RGL::system
{

static const auto s_speed_up_factor  = 5.f;
static const auto s_slow_down_factor = .1f;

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
		const auto facing_dir = transform.direction();
		v += facing_dir * (commands.forward - commands.back);
		v += AXIS_Y * (commands.up - commands.down);
		const auto right = glm::normalize(glm::conjugate(transform.orientation()) * AXIS_X);
		v += right * (commands.right - commands.left);

		if(v != glm::vec3(0))
		{
			const auto default_speed = 100.f;
			const auto speed = default_speed * glm::mix(1.f, s_speed_up_factor, commands.faster) * glm::mix(1.f, s_slow_down_factor, commands.slower);
			// OR: std::pow(s_speed_up_factor, commands.faster)

			// never faster than 'speed' (even diagonally)
			vel_intent.value = glm::normalize(v) * speed;
		}

		entities.emplace_or_replace<decltype(vel_intent)>(entity_id, vel_intent);


		component::OrientationIntent ori_intent;
		if(commands.look != glm::vec2{0})
		{
			const auto m = glm::eulerAngleXYZ(glm::radians(commands.look.y), glm::radians(commands.look.x), 0.f);
			ori_intent.value = glm::quat_cast(m);
		}

		entities.emplace_or_replace<decltype(ori_intent)>(entity_id, ori_intent);
	}
}

void FreeFlyControls::set_binds(uint32_t player_id, const FreeFlyBinds &binds)
{
	_players.resize(player_id + 1);

	_players[player_id] = binds;
}

const FreeFlyBinds &FreeFlyControls::binds(uint32_t player_id) const
{
	if(_players.size() < player_id + 1)
	{
		Log::warning("fly| Can't get binds for player {} (only {} players exist)", player_id + 1, _players.size());
		static FreeFlyBinds _binds;
		return _binds;
	}

	return _players[player_id];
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
