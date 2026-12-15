#include "camera_view.h"

#include "camera.h" // transitional

#include <entt/entity/registry.hpp>

#include "constants.h"
#include "shader.h"

#include <string_view>
using namespace std::literals;

namespace RGL
{

CameraView CameraView::create(const entt::registry &entities, entt::entity camera_id)
{
	auto general = entities.get<component::CameraGeneral>(camera_id);


	if(general.projection_type == ViewProjection::Perspective)
	{
		const auto [perspective, frustum, matrices, viewport, transform] = entities.get<component::CameraPerspective,
																						component::CameraFrustum,
																						component::CameraMatrices,
																						component::CameraViewport,
																						component::Transform
																						>(camera_id);
		CameraView cv;
		cv._transform = transform;
		cv._perspective = perspective;
		cv._viewport = viewport;
		cv._matrices = matrices;
		cv._frustum = frustum;
		cv._brightness = general.brightness;

		return cv;
	}

	assert(false); // orthographic cameras not implemented!
	return CameraView{};
}

CameraView CameraView::create(const Camera &camera)
{
	// transitional

	component::CameraMatrices mats {
		.projection          = camera.projectionTransform(),
		.view                = camera.viewTransform(),
	};
	mats.view_projection     = mats.projection * mats.view;
	mats.inv_view            = glm::inverse(mats.view);
	mats.inv_projection      = glm::inverse(mats.projection);
	mats.inv_view_projection = glm::inverse(mats.view_projection);

	component::CameraPerspective persp {
		.vertical_fov = glm::radians(camera.verticalFov()),
			.focal_length = 1.f,
			.near         = camera.nearPlane(),
			.far          = camera.farPlane(),
	};

	CameraView cv;

	cv._transform   = component::Transform(mats.view);
	cv._perspective = persp;
	cv._viewport    = component::CameraViewport{
		.size = camera.viewportSize(),
	};
	cv._matrices    = mats;
	cv._frustum     = camera.frustum();
	cv._brightness  = camera.brightness();

	return cv;
}

void CameraView::setUniforms(Shader &shader) const
{
	// TODO: cache locations per shader?  (the shader itself already does caching)
	// TODO: use UBO ?
	// TODO: arguably this could be: shader.setUniforms(camera)

	shader.setUniform("u_cam_pos"sv,         position());
	shader.setUniform("u_projection"sv,      projectionTransform()); // not used ?
	shader.setUniform("u_inv_projection"sv,  glm::inverse(projectionTransform()));
	shader.setUniform("u_view"sv,            viewTransform());       // not used ?
	shader.setUniform("u_inv_view"sv,        glm::inverse(viewTransform()));
	shader.setUniform("u_near_z"sv,          nearPlane());
	shader.setUniform("u_far_z"sv,           farPlane());
	shader.setUniform("u_viewport_size"sv,   viewportSize());
	shader.setUniform("u_fov_y"sv,           _perspective.vertical_fov);

}

glm::mat4 CameraView::projectionTransform(float z_near, float z_far) const
{
	// if(_is_ortho)
	// 	return glm::ortho(_left, _right, _bottom, _top, z_near, z_far);
	return glm::perspectiveFov(_perspective.vertical_fov, float(_viewport.size.x), float(_viewport.size.y), z_near, z_far);
}

const glm::vec3 &CameraView::directionVector() const
{
	if(_direction == glm::vec3{0})
		_direction = glm::normalize(glm::conjugate(_transform.orientation()) * AXIS_Z);
	return _direction;
}

const glm::vec3 &CameraView::rightVector() const
{
	if(_right == glm::vec3{0})
		_right = glm::normalize(glm::conjugate(_transform.orientation()) * AXIS_X);
	return _right;
}

const glm::vec3 &CameraView::upVector() const
{
	if(_up == glm::vec3{0})
		_up = glm::normalize(glm::conjugate(_transform.orientation()) * AXIS_Y);
	return _up;
}

std::pair<float, float> CameraView::pitchYaw() const
{
	const auto angles = _transform.orientation_xyz();
	return { angles.x, angles.y };
}

} // RGL
