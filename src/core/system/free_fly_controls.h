#pragma once

#include "input_bind.h"
#include "system/entity_system.h"

namespace RGL::component
{
struct FreeFlyCommands
{
	float     forward  { 0.f };
	float     backward { 0.f };
	float     left     { 0.f };
	float     right    { 0.f };
	float     up       { 0.f };
	float     down     { 0.f };
	float     faster   { 0.f };
	float     slower   { 0.f };
	bool      look_enable { false };
	glm::vec2 look { 0 };
};

struct FreeFlyParams
{
	float _normal_speed  { 20.f };
	float _faster_factor { 5.f };
	float _slower_factor { 0.1f };
};

} // RGL::component

namespace RGL::system
{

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
	using Commands = component::FreeFlyCommands;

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
	Commands process_input(uint32_t player_id, const Commands *old_commands);

private:
	dense_map<uint32_t, FreeFlyBinds> _players;
	// TODO: store these in a `FreeFlyParams` component per entity
	float _normal_speed  { 20.f };
	float _faster_factor { 5.f };
	float _slower_factor { 0.1f };
};

} // RGL::system;