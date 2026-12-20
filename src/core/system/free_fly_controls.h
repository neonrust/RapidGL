#pragma once

#include "component/movement.h"
#include "input_bind.h"
#include "system/entity_system.h"

#include <component/control_scheme/free_fly.h>

namespace RGL::component::control_scheme
{
struct FreeFly;
};

namespace RGL::system
{

// TODO: how to allow AI to control?
//   derive ActionBind? (pref not)


struct FreeFlyBinds
{
	ActionBind forward;
	ActionBind back;
	ActionBind left;
	ActionBind right;
	ActionBind up;
	ActionBind down;
	ActionBind faster;
	ActionBind slower;
	ActionBind look_enable;
	AxisBind2d look;
};

class FreeFlyControls : public EntitySystem
{
public:
	using Commands = component::control_scheme::FreeFly;
public:
	FreeFlyControls();

	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;

	void attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id);
	void attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id, const FreeFlyBinds &binds);
	bool detach_player(entt::registry &entities, entt::entity entity_id);

	void set_binds(uint32_t player_id, const FreeFlyBinds &binds);
	const FreeFlyBinds &binds(uint32_t player_id) const;

	void set_params(entt::registry &entities, entt::entity entity_id, float speed, float faster_factor=5.f, float slower_factor=0.1f);

private:
	Commands process_input(uint32_t player_id, const component::control_scheme::FreeFly *old_commands);

private:
	dense_map<uint32_t, FreeFlyBinds> _players;
	float _normal_speed  { 20.f };
	float _faster_factor { 5.f };
	float _slower_factor { 0.1f };
};

} // RGL::system;