#pragma once

#include <entt/fwd.hpp>
#include <glm/fwd.hpp>

namespace RGL
{

class EntityFactory
{
public:
	EntityFactory(entt::registry &entities);

	static EntityFactory &the();

	entt::entity perspective_camera(std::string_view name, glm::uvec2 size, float vertical_fov=70.f, float near=0.1f, float far=200.f);

	// create other stuff...

private:
	entt::registry &_entities;

	static EntityFactory *_instance;
};

} // RGL