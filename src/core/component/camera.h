#pragma once

#include <cstdint>
#include "frustum.h"

#include <string>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/mat4x4.hpp>


namespace RGL
{

enum class ViewProjection : uint_fast8_t
{
	Perspective,
	Ortho
};

namespace component
{

struct CameraGeneral
{
	std::string name;
	ViewProjection projection_type { ViewProjection::Perspective };

	float brightness;  // regulates `exposure`
};

struct CameraViewport
{
	glm::uvec2 size;

	[[nodiscard]] inline float aspect() const { return float(size.x) / float(size.y); }
};

struct CameraPerspective
{
	float vertical_fov  { glm::radians(60.f) };
	float focal_length  { 1.f };
	float near          { 0.1f };
	float far           { 200.f };
};

struct CameraMatrices
{
	glm::mat4 projection          { 1.f };
	glm::mat4 view                { 1.f };

	glm::mat4 view_projection     { 1.f };  // `projection` * `view`

	glm::mat4 inv_view            { 1.f };  // inverse of `view`
	glm::mat4 inv_projection      { 1.f };  // inverse of `projection`
	glm::mat4 inv_view_projection { 1.f };  // inverse of `view_projection`
};

// TODO: might use to avoid updating matrices and frustum each frame
struct CameraMatricesDirty {};
struct FrustumDirty {};

using CameraFrustum = Frustum;

} // component

} // RGL