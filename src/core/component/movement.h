#pragma once

#include <glm/vec3.hpp>

#include <optional>

namespace RGL::component
{

struct Acceleration
{
	glm::vec3 value { 0 };
};
struct AccelerationIntent
{
	glm::vec3 value { 0 };
};
struct Velocity
{
	glm::vec3 value { 0 };
};
struct VelocityIntent
{
	glm::vec3 value { 0 };
};

struct MovementParams
{
	float max_acceleration { -1 };  // < 0: unlimited
	float max_speed        { -1 };  // < 0: unlimited

	std::optional<glm::vec3> end_position; // caps each axis independently (i.e. like a 3d-corner)
};

} // RGL::component