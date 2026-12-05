#include "system_container.h"

#include "entity_system.h"
#include "log.h"

namespace RGL::system
{

void Container::add(std::shared_ptr<EntitySystem> system)
{
	system->on_pre_add(*this);

	assert(not _nameToIdx.contains(system->name()));
	if(_nameToIdx.contains(system->name()))
	{
		Log::error("System names must be unique in the group: {}", system->name());
		// TODO: throw?
		return;
	}
	_nameToIdx[system->name()] = _systems.size();
	_systems.push_back(system);

	system->on_post_add(*this);
}

std::shared_ptr<EntitySystem> Container::get(std::string_view name)
{
	auto found = _nameToIdx.find(name);
	if(found == _nameToIdx.end())
		return {};

	return _systems[found->second];
}

void Container::reserve(size_t n)
{
	_systems.reserve(n);
}

} // RGL::system