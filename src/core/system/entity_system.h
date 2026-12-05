#pragma once

#include <entt/fwd.hpp>

#include <chrono>

namespace RGL::system
{

class Container;

class EntitySystem
{
public:
	EntitySystem(std::string_view name) : _name(name) {};

	bool enabled { true };

	[[nodiscard]] inline std::string_view name() const { return _name; }

	virtual void register_subscriptions([[maybe_unused]] entt::registry &entities) {};

	virtual void on_pre_add([[maybe_unused]] Container &container) {};
	virtual void on_post_add([[maybe_unused]] Container &container) {};

	virtual void update(entt::registry &entities, std::chrono::nanoseconds frame_time) = 0;

public:
	std::string _name;
};

} // RGL::system
