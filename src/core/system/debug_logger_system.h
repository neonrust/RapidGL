#pragma once

// NOTE: requires -freflection (via formatters_any.h)

#include "entity_system.h"
#include "log.h"

#include "formatters_any.h"
#include "formatters_entt.h"  // IWYU pragma: keep

#include <entt/entity/registry.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace RGL::system
{

// logs (Log::debug) changes to a component (created or updated)
class DebugLogger : public EntitySystem
{
private:
	template<typename CompT>
	struct Handler
	{
		std::string prefix;

		void on_change(entt::registry &entities, entt::entity entity_id)
		{
			Log::debug("{}{} {}", prefix, entity_id, RGL::Reflect{ entities.get<CompT>(entity_id) });
		}
	};

public:
	inline DebugLogger(entt::registry &entities) : EntitySystem("debug_log"), _entities(entities) {};

	template<typename CompT>
	void log([[maybe_unused]] std::string_view prefix={})
	{
#if defined(_DEBUG)
		auto handler = std::make_shared<Handler<CompT>>(std::string(prefix));

		_entities.on_construct<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		_entities.on_update<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		_handlers.push_back(std::move(handler));
#endif
	}

	void update(entt::registry &, std::chrono::nanoseconds) override {};

private:
	std::vector<std::shared_ptr<void>> _handlers;  // `void` but it works
	entt::registry &_entities;
};

} // RGL::system
