#pragma once

#include <cstdlib>
#include <glm/fwd.hpp>

using gaxis_t = int32_t;
struct GridPos
{
	gaxis_t x;
	gaxis_t y;
	gaxis_t z { 0 };

	[[nodiscard]] bool operator == (const GridPos &that) const = default;
	[[nodiscard]] bool operator != (const GridPos &that) const = default;
};

glm::vec3    operator * (const GridPos &G,      float grid_size);

struct GridDistance
{
	gaxis_t x, y, z;

	[[nodiscard]] inline gaxis_t L1() const { return std::abs(x) + std::abs(y) + std::abs(z); }
};

glm::vec3    operator * (const GridDistance &G, float grid_size);


GridPos      operator + (const GridPos &A, const GridPos &B);
GridDistance operator - (const GridPos &A, const GridPos &B);
GridPos      operator + (const GridPos &A, const GridDistance &D);
GridPos      operator - (const GridPos &A, const GridDistance &D);

