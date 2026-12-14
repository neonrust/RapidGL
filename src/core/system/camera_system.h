#pragma once

#include "container_types.h"

#include "entity_system.h"
#include "scene.h"

namespace RGL
{

namespace component
{
struct CameraGeneral;
struct CameraPerspective;
struct Transform;
} // component

namespace system
{

class CameraSystem : public EntitySystem
{
public:
	CameraSystem();

	void register_subscriptions(entt::registry &entities) override;

	void update(entt::registry &entities, std::chrono::nanoseconds frame_time) override;

	bool set_active(std::string_view name);
	bool set_active(entt::entity camera_id);
	entt::entity active() const { return _active_camera; }

private:
	// void updateExposure(entt::entity cam_ent, component::CameraGeneral cam_general);

	void _camera_added(entt::registry &entities, entt::entity camera_ent);
	void _camera_removed(entt::registry &entities, entt::entity cam_ent);

private:
	dense_map<entt::entity, std::string> _id_to_name;
	string_map<entt::entity>             _name_to_id;
	dense_map<entt::entity, size_t> _hashes;

	entt::entity _active_camera { NO_ENTITY_ID };
};

} // system
} // RGL