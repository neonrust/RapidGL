#pragma once

#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>       // glm::quat_identity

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
struct OrientationIntent
{
	glm::quat value { glm::quat_identity<float, glm::defaultp>() };
};


struct MovementParams
{
	float max_acceleration { std::numeric_limits<float>::infinity() };
	float max_speed        { std::numeric_limits<float>::infinity() };
	float max_turn_rate    { std::numeric_limits<float>::infinity() };

	std::optional<glm::vec3> end_position; // caps each axis independently (i.e. like colliding with the inside of a 3d-corner)
};

} // RGL::component