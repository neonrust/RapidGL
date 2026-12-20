#pragma once

#include "entity_system.h"

namespace RGL::system
{

class MovementSystem : public EntitySystem
{
public:
	static constexpr auto DONT_CARE = -1.f;
	static constexpr auto NO_LIMIT  = std::numeric_limits<float>::infinity();

public:
	MovementSystem();
	
	void set_params(entt::registry &entities, entt::entity entity_id, float max_speed, float max_acceleration=DONT_CARE, float max_turn_rate=DONT_CARE);
	
	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;
};

} // RGL