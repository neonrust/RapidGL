#pragma once

#include "entity_system.h"
#include "system_container.h"


namespace RGL::system
{

class Group : public EntitySystem, public Container
{
public:
	Group(std::string_view name);

	std::shared_ptr<EntitySystem> add_group(std::string_view name);

	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;
};

} // RGL::system