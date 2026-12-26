#pragma once

#include "container_types.h"
#include "grid_pos.h"

#include <glm/vec3.hpp>
#include <entt/entity/entity.hpp>

class GridMap
{
public:
	static constexpr auto MaxOccupants = 4u;
	static constexpr auto MaxItems = 8;
	static constexpr auto DefaultCapacity = 256;

	using OccupantList = small_vec<entt::entity, MaxOccupants>;
	using ItemList     = small_vec<entt::entity, MaxItems>;

public:
	inline GridMap() {};

	void reserve(size_t count);
	void  clear();

	// TODO: do 'walkable' grids need connectivity, or is adjacency enough?
	void add_walkable(GridPos pos);
	bool remove_walkable(GridPos pos);
	[[nodiscard]] inline bool is_walkable(GridPos pos) { return _walkable.contains(pos); }
	[[nodiscard]] inline size_t num_walkables() const { return _walkable.size(); }

	bool add_occupant(GridPos pos, entt::entity entity_id);
	bool move_occupant(entt::entity entity_id, GridPos new_pos);
	[[nodiscard]] bool is_occupied(GridPos pos) const;
	[[nodiscard]] const OccupantList &occupants(GridPos pos) const;
	// std::optional<GridPos> find_occupant(entt::entity entity_id);
	bool remove_occupant(entt::entity entity_id);
	[[nodiscard]] inline size_t num_cells() const { return _cells.size(); }

	const ItemList &items(GridPos pos) const;
	std::optional<GridPos> find_item(entt::entity entity_id) const;
	bool add_item(GridPos pos, entt::entity entity_id);
	bool remove_item(entt::entity entity_id);

	// [[nodiscard]] glm::uvec3 extent() const;

private:
	dense_set<GridPos> _walkable; // TODO: store in `GridCell` ? (are they not 100% overlapping?)

	struct GridCell
	{
		OccupantList occupants;
		ItemList     items;
		// TODO: other stuff?
	};
	dense_map<GridPos, GridCell> _cells;

	dense_map<entt::entity, GridPos> _item_to_grid;
	dense_map<entt::entity, GridPos> _occupant_to_grid;

};

