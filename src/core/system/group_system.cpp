#include "group_system.h"
#include "log.h"

#include <chrono>
using namespace std::chrono;
using namespace std::literals;

namespace RGL::system
{

Group::Group(std::string_view name, entt::registry &entities) :
	EntitySystem(name),
	Container(entities)
{
}

std::shared_ptr<Group> Group::add_group(std::string_view name)
{
	return std::dynamic_pointer_cast<Group>(add<Group>(name, entities()));
}

void Group::update(entt::registry &entities, std::chrono::nanoseconds frame_time)
{
	if(not enabled)
		return;

#if defined(_DEBUG)
	std::vector<int64_t> timings(size());

	const auto T0 = steady_clock::now();
#endif
	auto index = 0u;
	for(const auto &system: *this)
	{
		if(system->enabled)
		{
#if defined(_DEBUG)
			const auto t0 = steady_clock::now();
#endif

			system->update(entities, frame_time);

#if defined(_DEBUG)
			const auto t1 = steady_clock::now();
			timings[index] = duration_cast<microseconds>(t1 - t0).count();
#endif
		}
		else
			timings[index] = -1;
		++index;
	}

#if defined(_DEBUG)
	const auto T1 = steady_clock::now();

	if((T1 - T0) > 5ms)
	{
		index = 0;
		auto iter = begin();
		for(const auto &d: timings)
		{
			Log::debug("world| Updated system[{}] '{}': {} µs", index, (*iter)->name(), d);
			++iter;
			++index;
		}
	}
#endif
}

} // RGL::system