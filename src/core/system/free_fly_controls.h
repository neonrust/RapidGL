#pragma once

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

	void set_binds(uint32_t player_id, const FreeFlyBinds &binds);
	const FreeFlyBinds &binds(uint32_t player_id) const;

private:
	Commands process_input(uint32_t player_id, const component::control_scheme::FreeFly *old_commands);

private:
	std::vector<FreeFlyBinds> _players;
};

} // RGL::system;