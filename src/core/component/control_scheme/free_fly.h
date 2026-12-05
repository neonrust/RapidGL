#pragma once

#include <glm/vec2.hpp>

namespace RGL::component::control_scheme
{

struct FreeFly
{
	float     forward;
	float     back;
	float     left;
	float     right;
	float     up;
	float     down;
	float     faster;
	float     slower;
	bool      look_enable;
	glm::vec2 look;
};

} // RGL::component::control_scheme
