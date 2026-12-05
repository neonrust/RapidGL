#pragma once

#include "entity_system.h"
#include <entt/entity/registry.hpp>

namespace RGL::system
{

class DebugLogger : public EntitySystem
{
public:
	template<typename CompT>
	void log(entt::registry &entities, std::function<void(entt::entity, const CompT &)> formatter)
	{
		entities.on_update<CompT>().connect([&](entt::registry &, const auto entity_id) {
			formatter(entity_id, entities.get<CompT>(entity_id));
		});
	}

	void update(entt::registry &, std::chrono::nanoseconds) override {};
};

} // RGL::system