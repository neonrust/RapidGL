#include "camera_system.h"

#include "hash_combine.h"
#include "hash_vec2.h" // IWYU pragma: keep
#include "hash_mat4.h" // IWYU pragma: keep

#include "component/camera.h"
#include "component/transform.h"

#include <entt/entity/registry.hpp>

namespace RGL::system
{

CameraSystem::CameraSystem() :
	EntitySystem("camera")
{
}

void CameraSystem::register_subscriptions(entt::registry &entities)
{
	entities.on_destroy< component::CameraGeneral>().connect<&CameraSystem::_camera_removed>(this);
}

static Frustum makeFrustum(const component::Transform &transform, const component::CameraPerspective &persp, const component::CameraViewport &viewport);
static glm::mat4 inverseRigid(const component::Transform &t);
static glm::mat4 makeProjection(const component::CameraPerspective &persp, const component::CameraViewport &viewport);

void CameraSystem::update(entt::registry &entities, std::chrono::nanoseconds)
{
	// TODO: add support for ortho cameras

	const auto cameras = entities.view<component::CameraGeneral, component::Transform, component::CameraPerspective, component::CameraViewport>();

	for(const auto &[entity_id, general, transform, perspective, viewport]: cameras.each())
	{
		component::CameraMatrices mat;
		mat.view = inverseRigid(transform);
		mat.projection = makeProjection(perspective, viewport);

		mat.view_projection = mat.projection * mat.view;

		mat.inv_view = glm::inverse(mat.view);
		mat.inv_projection = glm::inverse(mat.projection);
		mat.inv_view_projection = glm::inverse(mat.view_projection);
		entities.replace<component::CameraMatrices>(entity_id, mat);

		auto frustum = makeFrustum(transform, perspective, viewport);
		entities.replace<component::CameraFrustum>(entity_id, frustum);
	}
}

static glm::mat4 inverseRigid(const component::Transform &t)
{
	const auto R = glm::mat4_cast(t.orientation());
	const auto T = glm::translate(glm::mat4(1), -t.position());

	return R * T;
}

static glm::mat4 makeProjection(const component::CameraPerspective &persp, const component::CameraViewport &viewport)
{
	return glm::perspectiveFov(persp.vertical_fov, float(viewport.size.x), float(viewport.size.y), persp.near, persp.far);
}

static Frustum makeFrustum(const component::Transform &transform, const component::CameraPerspective &persp, const component::CameraViewport &viewport)
{
	// calculate view frustum
	component::CameraFrustum frustum;

	const auto proj = glm::perspective(persp.vertical_fov, viewport.aspect(), persp.near, persp.far);
	const auto R = glm::mat4_cast(transform.orientation());
	const auto T = glm::translate(glm::mat4(1), -transform.position());
	const auto view = R * T;

	frustum.setFromView(proj, view, transform.position());

	return frustum;
}

// size_t hash(const component::CameraGeneral &g, const component::CameraPerspective &p, const component::Transform &t) const
// {
// 	size_t h { 0 };

// 	h = hash_combine(h, g.brightness);
// 	h = hash_combine(h, g.view_size);

// 	h = hash_combine(h, p.vertical_fov);
// 	h = hash_combine(h, p.far);
// 	h = hash_combine(h, p.near);
// 	h = hash_combine(h, p.focal_length);

// 	h = hash_combine(h, t.transform());

// 	return h;
// }

void CameraSystem::_camera_removed(entt::registry &, entt::entity entity_id)
{
	_hashes.erase(entity_id);
}


} // RGL
