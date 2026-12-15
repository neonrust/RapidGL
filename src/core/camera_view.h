#pragma once

#include <entt/fwd.hpp>

#include "component/camera.h"
#include "component/transform.h"
#include "frustum.h"

namespace RGL
{

class Camera;
class Shader;

class CameraView
{
public:
	static CameraView create(const entt::registry &entities, entt::entity camera_id);
	static CameraView create(const Camera &camera);  // transitional, see below

	[[nodiscard]] inline float brightness() const { return _brightness; }

	[[nodiscard]] inline const glm::vec3 &position()            const { return _transform.position(); }
	[[nodiscard]] inline const glm::mat4 &viewTransform()       const { return _matrices.view; }
	[[nodiscard]] inline const glm::mat4 &projectionTransform() const { return _matrices.projection; }
	[[nodiscard]] glm::mat4 projectionTransform(float z_near, float z_far) const;
	[[nodiscard]] inline float nearPlane()   const { return _perspective.near; }
	[[nodiscard]] inline float farPlane()    const { return _perspective.far; }
	[[nodiscard]] inline float verticalFov() const { return glm::degrees(_perspective.vertical_fov); }  // degrees, like Camera
	[[nodiscard]] inline glm::uvec2 viewportSize() const { return _viewport.size; }
	[[nodiscard]] inline const Frustum &frustum() const { return _frustum; }

	void setUniforms(Shader &shader) const;

	[[nodiscard]] const glm::vec3 &directionVector() const;
	[[nodiscard]] inline glm::vec3 forwardVector()   const { return -directionVector(); }
	[[nodiscard]] const glm::vec3 &rightVector()     const;
	[[nodiscard]] const glm::vec3 &upVector()        const;

	std::pair<float, float> pitchYaw() const;

private:
	component::Transform         _transform;
	component::CameraPerspective _perspective;
	component::CameraViewport    _viewport;
	component::CameraMatrices    _matrices;
	component::CameraFrustum     _frustum;
	float                        _brightness { 0.f };

	mutable glm::vec3 _direction { 0 };
	mutable glm::vec3 _up        { 0 };
	mutable glm::vec3 _right     { 0 };
};

} // RGL
