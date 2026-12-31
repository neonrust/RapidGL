#include "world.h"

#include "system/entity_system.h"  // IWYU pragma: keep

namespace RGL
{

World::World() :
	Group("world", _entities)
{
	reserve(32);
}

void World::update(std::chrono::nanoseconds delta_time)
{
	if(delta_time.count() > 0)
		update(_entities, delta_time);
}

} // RGL