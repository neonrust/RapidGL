#pragma once

#include "container_types.h"
#include <memory>
#include <vector>

namespace RGL::system
{

class EntitySystem;

class Container
{
public:
	using ContainerT = std::vector<std::shared_ptr<system::EntitySystem>>;
	using iterator = ContainerT::iterator;
	using const_iterator = ContainerT::const_iterator;

public:
	inline Container() { _systems.reserve(4); }

	template<typename T, typename ...Args> requires std::is_base_of_v<system::EntitySystem, T>
	std::shared_ptr<T> add(Args && ... args)
	{
		auto s = std::make_shared<T>(std::forward<Args>(args)...);
		add(s);
		return s;
	}
	void add(std::shared_ptr<system::EntitySystem> system);
	std::shared_ptr<system::EntitySystem> get(std::string_view name);

	[[nodiscard]] inline size_t size()  const { return _systems.size(); }
	[[nodiscard]] inline bool   empty() const { return _systems.empty(); }

	void reserve(size_t n);

	[[nodiscard]] inline iterator        begin()       { return _systems.begin(); }
	[[nodiscard]] inline iterator        end()         { return _systems.end(); }
	[[nodiscard]] inline const_iterator  begin() const { return _systems.begin(); }
	[[nodiscard]] inline const_iterator  end()   const { return _systems.end(); }
	[[nodiscard]] inline const_iterator cbegin() const { return _systems.cbegin(); }
	[[nodiscard]] inline const_iterator cend()   const { return _systems.cend(); }

private:
	ContainerT _systems;
	string_map<size_t> _nameToIdx;
};

} // RGL::system