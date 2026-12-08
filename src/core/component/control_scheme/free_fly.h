#pragma once

#include <glm/vec2.hpp>

namespace RGL::component::control_scheme
{

struct FreeFly
{
	float     forward { 0.f };
	float     back   { 0.f };
	float     left   { 0.f };
	float     right  { 0.f };
	float     up     { 0.f };
	float     down   { 0.f };
	float     faster { 0.f };
	float     slower { 0.f };
	bool      look_enable { false };
	glm::vec2 look { 0 };
};

} // RGL::component::control_scheme
