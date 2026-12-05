#include "world.h"

#include "system/entity_system.h"  // IWYU pragma: keep
#include "log.h"

#include <chrono>

using namespace std::chrono;

namespace RGL
{

World::World() :
	Group("world")
{
	reserve(32);
}

void World::update(std::chrono::nanoseconds frame_time)
{
	const auto T0 = steady_clock::now();

	update(_entities, frame_time);

	const auto T1 = steady_clock::now();
	Log::debug("world| Updated {} systems, in {} µs", size(), duration_cast<microseconds>(T1 - T0).count());
}

} // RGL