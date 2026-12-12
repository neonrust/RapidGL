#pragma once

// NOTE: requires -freflection (via formatters_any.h)

#include "entity_system.h"
#include "log.h"

#include "formatters_any.h"
#include "formatters_entt.h"  // IWYU pragma: keep

#include <entt/entity/registry.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace RGL::system
{

// logs (Log::debug) changes to a component (created or updated)
class DebugLogger : public EntitySystem
{
public:
	// returns the text to log (as is); an empty string skips logging
	template<typename CompT>
	using Formatter = std::function<std::string(entt::entity, const CompT &)>;

private:
	template<typename CompT>
	struct Handler
	{
		std::string prefix;
		Formatter<CompT> formatter;  // if not set: reflection-formatted

		void on_change(entt::registry &entities, entt::entity entity_id)
		{
			const auto &component = entities.get<CompT>(entity_id);
			if(formatter)
			{
				if(const auto text = formatter(entity_id, component); not text.empty())
					Log::debug("{}", text);
			}
			else
				Log::debug("{}{} {}", prefix, entity_id, RGL::Reflect{ component });
		}
	};

public:
	inline DebugLogger(entt::registry &entities) : EntitySystem("debug_log"), _entities(entities) {};

	// log as "<prefix><entity> TypeName{ member: value, ... }"
	template<typename CompT>
	void log([[maybe_unused]] std::string_view prefix={})
	{
#if defined(_DEBUG)
		connect(std::make_shared<Handler<CompT>>(std::string(prefix)));
#endif
	}

	// log whatever 'formatter' returns
	template<typename CompT>
	void log([[maybe_unused]] Formatter<CompT> formatter)
	{
#if defined(_DEBUG)
		connect(std::make_shared<Handler<CompT>>(std::string(), std::move(formatter)));
#endif
	}

	void update(entt::registry &, std::chrono::nanoseconds) override {};

private:
	template<typename CompT>
	void connect(std::shared_ptr<Handler<CompT>> handler)
	{
		_entities.on_construct<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		_entities.on_update<CompT>().template connect<&Handler<CompT>::on_change>(*handler);
		_handlers.push_back(std::move(handler));
	}

private:
	std::vector<std::shared_ptr<void>> _handlers;  // `void` but it works
	entt::registry &_entities;
};

} // RGL::system
