#include "world.h"

#include "system/entity_system.h"  // IWYU pragma: keep

namespace RGL
{

World::World() :
	Group("world", _entities)
{
	reserve(32);
}

void World::update(std::chrono::nanoseconds frame_time)
{
	if(frame_time.count() > 0)
		update(_entities, frame_time);
}

} // RGL