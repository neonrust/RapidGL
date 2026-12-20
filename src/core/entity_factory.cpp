#include "entity_factory.h"

#include "component/camera.h"
#include "component/transform.h"

#include <entt/entity/registry.hpp>


namespace RGL
{

EntityFactory *EntityFactory::_instance { nullptr };

EntityFactory::EntityFactory(entt::registry &entities) :
	_entities(entities)
{
	assert(not _instance);
	_instance = this;
}

EntityFactory &EntityFactory::the()
{
	assert(_instance);
	return *_instance;
}

entt::entity EntityFactory::perspective_camera(std::string_view name, glm::uvec2 size, float vertical_fov, float near, float far)
{
	auto camera_ent = _entities.create();

	_entities.emplace<component::CameraViewport>(camera_ent, component::CameraViewport { .size = size });
	_entities.emplace<component::CameraPerspective>(camera_ent, component::CameraPerspective {
																	.vertical_fov = vertical_fov,
																	.focal_length = 10.f,
																	.near = near,
																	.far  = far,
																});
	// add general last, trigger in CameraSystem
	_entities.emplace<component::CameraGeneral>(camera_ent, component::CameraGeneral {
																.name = std::string(name),
																.projection_type = ViewProjection::Perspective,
																.brightness = 1.f,
															});

	_entities.emplace<component::Transform>(camera_ent, glm::mat4(1));

	return camera_ent;
}

} // RGL