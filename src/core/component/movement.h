#pragma once

#include <glm/vec3.hpp>

#include <optional>

namespace RGL::component
{

template<typename Tag>
struct _vec3 : public glm::vec3
{
	using glm::vec3::operator = ;   // otherwise assignment doesn't work for the derived class
};

struct Acceleration
{
	glm::vec3 value;
};
struct AccelerationIntent
{
	glm::vec3 value;
};
struct Velocity
{
	glm::vec3 value;
};
struct VelocityIntent
{
	glm::vec3 value;
};

struct MovementParams
{
	float max_acceleration;  // only heed when >= 0
	float max_speed;         // only heed when >= 0

	std::optional<glm::vec3> end_position; // caps each axis independently (i.e. like a 3d-corner)
};

} // RGL::component