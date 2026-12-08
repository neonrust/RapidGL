#include "group_system.h"
#include "log.h"

#include <chrono>
using namespace std::chrono;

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

	static std::vector<int64_t> timings;
	timings.resize(size());

	const auto T0 = steady_clock::now();

	auto index = 0u;
	for(const auto &system: *this)
	{
		if(system->enabled)
		{
			const auto T0 = steady_clock::now();
			system->update(entities, frame_time);
			const auto T1 = steady_clock::now();
			timings[index] = duration_cast<microseconds>(T1 - T0).count();
		}
		else
			timings[index] = -1;
		++index;
	}

	const auto T1 = steady_clock::now();

	if(T1 - T0 > 5ms)
	{
		index = 0;
		for(const auto &d: timings)
			Log::debug("world| Updated system[{}]: {} µs", index++, d);
	}
}

} // RGL::system