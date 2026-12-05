#pragma once

#include "entity_system.h"
#include "log.h"

#include "formatters_entt.h"

#include <entt/entity/registry.hpp>

#include <functional>
#include <memory>
#include <vector>

namespace RGL::system
{

class DebugLogger : public EntitySystem
{
private:
	template<typename CompT>
	struct Handler
	{
		std::function<void(entt::entity, const CompT &)> formatter;

		void on_change(entt::registry &entities, entt::entity entity_id)
		{
			formatter(entity_id, entities.get<CompT>(entity_id));
		}
	};

public:
	inline DebugLogger() : EntitySystem("debug_log") {};

	template<typename CompT>
	void log(entt::registry &entities, std::function<void(entt::entity, const CompT &)> formatter)
	{
		auto handler = std::make_shared<Handler<CompT>>(std::move(formatter));
		entities.on_construct<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		entities.on_update<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		_handlers.push_back(std::move(handler));
	}

	void update(entt::registry &, std::chrono::nanoseconds) override {};

private:
	std::vector<std::shared_ptr<void>> _handlers;  // `void` but it works
};

} // RGL::system
