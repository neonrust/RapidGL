#include "grid_map.h"
#include "log.h"

#include "formatters_entt.h" // IWYU pragma: keep
#include "formatters_grid.h" // IWYU pragma: keep


void GridMap::reserve(size_t count)
{
	_cells.reserve(count);
	_item_to_grid.reserve(count);
	_occupant_to_grid.reserve(64);
	_walkable.reserve(count);
}

void GridMap::clear()
{
	_cells.clear();
	_item_to_grid.clear();
	_occupant_to_grid.clear();
	_walkable.clear();
}

void GridMap::add_walkable(GridPos pos)
{
	if(_walkable.empty())
		_walkable.reserve(DefaultCapacity);

	_walkable.insert(pos);
}

bool GridMap::remove_walkable(GridPos pos)
{
	return _walkable.erase(pos) == 1;
}

bool GridMap::add_occupant(GridPos pos, entt::entity entity_id)
{
	if(_occupant_to_grid.contains(entity_id))
	{
		Log::warning("map| entity {} is already in grid {}", entity_id, _occupant_to_grid[entity_id]);
		assert(false);
		return false;
	}

	if(_cells.empty())
		_cells.reserve(DefaultCapacity);

	auto found = _cells.find(pos);
	if(found == _cells.end())
	{
		GridCell cell;
		cell.occupants.push_back(entity_id);
		_cells[pos] = cell;
	}
	else
	{
		auto &occupants = found->second.occupants;
		if(occupants.size() == MaxOccupants)
		{
			Log::warning("map| adding occupant {}, grid {} already full ({} occupants)", entity_id, pos, MaxOccupants);
			return false;
		}
		occupants.push_back(entity_id);
	}

	_occupant_to_grid[entity_id] = pos;

	return true;
}

bool GridMap::move_occupant(entt::entity entity_id, GridPos new_pos)
{
	if(not remove_occupant(entity_id))
		return false;
	
	add_occupant(new_pos, entity_id);
	return true;
}

bool GridMap::is_occupied(GridPos pos) const
{
	auto found = _cells.find(pos);
	if(found == _cells.end())
		return false;

	return not found->second.occupants.empty();
}

const GridMap::OccupantList &GridMap::occupants(GridPos pos) const
{
	auto found = _cells.find(pos);
	if(found == _cells.end())
	{
		// can't discern between "empty" and "not even a valid grid position"
		static OccupantList sentinel;
		return sentinel;
	}

	return found->second.occupants;
}

bool GridMap::remove_occupant(entt::entity entity_id)
{
	auto found = _occupant_to_grid.find(entity_id);
	if(found == _occupant_to_grid.end())
		return false;

	const auto pos = found->second;

	_occupant_to_grid.erase(found);

	auto cfound = _cells.find(pos);
	assert(cfound != _cells.end());
	if(cfound != _cells.end())
	{
		auto &occupants = cfound->second.occupants;
		[[maybe_unused]] auto n = std::erase_if(occupants, [entity_id](auto occupant) {
			return occupant == entity_id;
		});
		assert(n == 1);
	}

	return true;
}

const GridMap::ItemList &GridMap::items(GridPos pos) const
{
	auto found = _cells.find(pos);
	if(found == _cells.end())
	{
		// can't discern between "empty" and "not even a valid grid position"
		static ItemList sentinel;
		return sentinel;
	}
	return found->second.items;
}

std::optional<GridPos> GridMap::find_item(entt::entity entity_id) const
{
	auto found = _item_to_grid.find(entity_id);
	if(found == _item_to_grid.end())
		return {};

	return found->second;
}

bool GridMap::add_item(GridPos pos, entt::entity entity_id)
{
	if(_item_to_grid.contains(entity_id))
	{
		Log::warning("map| item {} already exist in the map (at {})", entity_id, _item_to_grid[entity_id]);
		return false;
	}

	_item_to_grid[entity_id] = pos;
	auto found = _cells.find(pos);
	if(found == _cells.end())
	{
		GridCell cell;
		cell.items.push_back(entity_id);
		_cells[pos] = cell;
	}
	else
	{
		auto &items = found->second.items;
		if(items.size() == MaxItems)
		{
			Log::warning("map| adding item {}, grid {} already full ({} it4ms)", entity_id, pos, MaxItems);
			return false;
		}
		items.push_back(entity_id);
	}

	return true;
}

bool GridMap::remove_item(entt::entity entity_id)
{
	auto found = _item_to_grid.find(entity_id);
	if(found == _item_to_grid.end())
		return false;

	auto pos = found->second;

	_item_to_grid.erase(found);

	auto cfound = _cells.find(pos);
	assert(cfound != _cells.end());
	if(cfound != _cells.end())
	{
		auto &items = cfound->second.items;
		[[maybe_unused]] auto n = std::erase_if(items, [entity_id](auto item) {
			return item == entity_id;
		});
		assert(n == 1);
	}

	return true;
}

