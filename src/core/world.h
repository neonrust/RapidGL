#pragma once

#include "system/group_system.h"
#include <entt/entity/registry.hpp>

#include <chrono>

namespace RGL
{

class World : public system::Group
{
public:
	World();

	inline entt::registry &entities() { return _entities; }

	using system::Group::update;

	void update(std::chrono::nanoseconds frame_time);

private:
	entt::registry _entities;
};

} // RGL