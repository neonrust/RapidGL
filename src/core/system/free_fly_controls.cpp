#include "free_fly_controls.h"

#include "component/movement.h"
#include "component/player_controlled.h"
#include "component/transform.h"
#include "component/control_scheme/free_fly.h"
#include "constants.h"
#include "log.h"

#include <entt/entity/registry.hpp>

namespace RGL::system
{

FreeFlyControls::FreeFlyControls() :
	EntitySystem("free_fly")
{
}

void FreeFlyControls::update(entt::registry &entities, [[maybe_unused]] std::chrono::nanoseconds frame_time)
{
	const auto players = entities.view<component::PlayerControlled, component::Transform>();
	for(const auto &[entity_id, player, transform]: players.each())
	{
		assert(_players.size() > player.player_id);
		const auto &binds = _players[player.player_id];
		const auto commands = translateInput(binds);
		entities.emplace_or_replace<component::control_scheme::FreeFly>(entity_id, commands);
	}

	const auto cmd_agents = entities.view<component::control_scheme::FreeFly, component::Transform>();
	for(const auto &[entity_id, commands, transform]: cmd_agents.each())
	{
		const auto facing_dir = transform.direction();

		component::VelocityIntent velocity;
		// TODO: set/add acceleration
		glm::vec3 v { 0 };
		v += facing_dir * (commands.forward - commands.back);
		v += AXIS_Y * (commands.up - commands.down);
		const auto right = glm::normalize(glm::conjugate(transform.orientation()) * AXIS_X);
		v += right * (commands.right - commands.left);

		if(v != glm::vec3(0))
		{
			const auto speed = 100.f * std::max(commands.faster * 5.f, commands.slower * 0.1f);
			// never faster than 'speed' (even diagonally)
			velocity.value = glm::normalize(v) * speed;

			entities.emplace_or_replace<decltype(velocity)>(entity_id, velocity);
		}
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

FreeFlyControls::Commands FreeFlyControls::translateInput(const FreeFlyBinds &binds)
{
	return {
	  .forward = binds.forward? 1.f: 0.f,
	  .back =    binds.back?    1.f: 0.f,
	  .left =    binds.left?    1.f: 0.f,
	  .right =   binds.right?   1.f: 0.f,
	  .up =      binds.up?      1.f: 0.f,
	  .down =    binds.down?    1.f: 0.f,
	  .faster =  binds.faster?  1.f: 0.f,
	  .slower =  binds.slower?  1.f: 0.f,
	  .look_enable = binds.look_enable,
	  .look =    binds.look.value(),
  };
}

} // RGL::system;
