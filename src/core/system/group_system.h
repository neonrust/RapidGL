#pragma once

#include "entity_system.h"
#include "system_container.h"

#include <memory>

namespace RGL::system
{

class Group : public EntitySystem, public Container
{
public:
	Group(std::string_view name, entt::registry &entities);
	
	std::shared_ptr<Group> add_group(std::string_view name);

	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;
};

} // RGL::system