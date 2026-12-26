#pragma once

#include "input_bind.h"
#include "system/entity_system.h"
#include "grid_pos.h"

#include <functional>

namespace crawler
{

namespace component
{
struct GridCrawlCommands
{
	float     forward     { 0.f };
	float     backward    { 0.f };
	float     left        { 0.f };
	float     right       { 0.f };
	float     turn_left   { 0.f };
	float     turn_right  { 0.f };
	bool      look_enable { false };
	glm::vec2 look { 0 };

	[[nodiscard]] bool any_move() const;
};

struct GridMovementParams
{
	std::chrono::nanoseconds step_duration;
	std::chrono::nanoseconds turn_duration;
};

} // component


struct GridCrawlerBinds
{
	RGL::ActionBind forward;
	RGL::ActionBind backward;
	RGL::ActionBind left;
	RGL::ActionBind right;
	RGL::ActionBind turn_left;
	RGL::ActionBind turn_right;
	RGL::ActionBind look_enable;
	RGL::AxisBind2d look;
};

struct MapInterface
{
	std::function<bool(entt::entity, GridPos, GridPos)> is_walkable_path { nullptr }; // from -> to
	std::function<void(entt::entity, GridPos)> confirm_move { nullptr };
};


class GridCrawlerControls : public RGL::system::EntitySystem
{
public:
	using Commands = component::GridCrawlCommands;

	static constexpr auto default_step_duration = std::chrono::milliseconds(500);
	static constexpr auto default_turn_duration = std::chrono::milliseconds(300);

public:
	GridCrawlerControls(float grid_size=2.f);

	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;

	void attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id);
	void attach_player(entt::registry &entities, entt::entity entity_id, uint32_t player_id, const GridCrawlerBinds &binds);
	bool detach_player(entt::registry &entities, entt::entity entity_id);

	void set_binds(uint32_t player_id, const GridCrawlerBinds &binds);
	const GridCrawlerBinds &binds(uint32_t player_id) const;

	void set_params(entt::registry &entities, entt::entity entity_id, std::chrono::nanoseconds step_duration, std::chrono::nanoseconds turn_duration=default_turn_duration);

	void set_map_interface(const MapInterface &map_if);

private:
	Commands process_input(uint32_t player_id, const Commands *old_commands);
	bool is_valid_step(entt::entity entity_id, const GridPos &from, const GridPos &to);

private:
	dense_map<uint32_t, GridCrawlerBinds> _players;
	float _grid_size { 2.f };

	MapInterface _map;
};

} // crawler