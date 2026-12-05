#include "group_system.h"

namespace RGL::system
{

Group::Group(std::string_view name) :
	EntitySystem(name)
{
}

std::shared_ptr<EntitySystem> Group::add_group(std::string_view name)
{
	return add<Group>(name);
}

void Group::update(entt::registry &entities, std::chrono::nanoseconds frame_time)
{
	if(not enabled)
		return;

	for(const auto &system: *this)
	{
		if(system->enabled)
			system->update(entities, frame_time);
	}
}

} // RGL::system