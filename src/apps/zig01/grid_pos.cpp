#include "grid_pos.h"

#include <glm/vec3.hpp>

GridPos operator + (const GridPos &A, const GridPos &B)
{
	return GridPos{
		A.x + B.x,
		A.y + B.y,
		A.z + B.z,
	};
}

GridDistance operator - (const GridPos &A, const GridPos &B)
{
	return GridDistance{
		A.x - B.x,
		A.y - B.y,
		A.z - B.z,
	};
}

GridPos operator + (const GridPos &A, const GridDistance &D)
{
	return GridPos{
		A.x + D.x,
		A.y + D.y,
		A.z + D.z,
	};
}

GridPos operator - (const GridPos &A, const GridDistance &D)
{
	return GridPos{
		A.x - D.x,
		A.y - D.y,
		A.z - D.z,
	};
}

glm::vec3 operator * (const GridPos &G, float grid_size)
{
	return {
		float(G.x) * grid_size,
		float(G.y) * grid_size,
		float(G.z) * grid_size,
	};
}

glm::vec3 operator * (const GridDistance &G, float grid_size)
{
	return {
		float(G.x) * grid_size,
		float(G.y) * grid_size,
		float(G.z) * grid_size,
	};
}
