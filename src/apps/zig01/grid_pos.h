#pragma once

#include "hash_combine.h"
#include <cstdlib>
#include <glm/fwd.hpp>

#include <glm/vec3.hpp>

using gaxis_t = int32_t;
using GridBase = glm::vec<3, gaxis_t, glm::defaultp>;

struct GridPos : public GridBase
{
	using GridBase::GridBase;

	[[nodiscard]] bool operator == (const GridPos &that) const = default;
	[[nodiscard]] bool operator != (const GridPos &that) const = default;
};

[[nodiscard]] glm::vec3 operator * (const GridPos &G,      float grid_size);

struct GridDiff : GridBase
{
	using GridBase::GridBase;

	// L1/Manhattan distance, also the number of steps
	[[nodiscard]] inline gaxis_t L1() const {
		return std::abs(x) + std::abs(y) + std::abs(z);
	}
};

[[nodiscard]] glm::vec3 operator * (const GridDiff &G, float grid_size);


GridPos  operator + (const GridPos &A, const GridPos &B);
GridDiff operator - (const GridPos &A, const GridPos &B);
GridPos  operator + (const GridPos &A, const GridDiff &D);
GridPos  operator - (const GridPos &A, const GridDiff &D);


namespace std
{
template<>
struct hash<GridPos>
{
	[[nodiscard]] inline size_t operator()(const GridPos &v) const
	{
		size_t h { 0 };
		h = hash_combine(h, v.x);
		h = hash_combine(h, v.y);
		h = hash_combine(h, v.z);
		return h;
	}
};

} // std