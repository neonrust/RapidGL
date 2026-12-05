#pragma once

#include "system/animation_system.h"

#include <string_view>
#include <string>

#include <glm/fwd.hpp>
#include <glm/vec3.hpp>

namespace RGL
{
class AssetManager;
class AnimationSystem;
class tag_file;
class World;
} // RGL

class ZigScene;

class SceneLoader
{
public:
	SceneLoader(RGL::AssetManager &assets, RGL::World &world);

	uint32_t load(std::string_view name, ZigScene &scene);

private:
	bool read_config(RGL::tag_file &fp, ZigScene &scene);
	bool read_mesh(RGL::tag_file &fp, ZigScene &scene);
	bool read_light(RGL::tag_file &fp, ZigScene &scene);
	bool read_entity(RGL::tag_file &fp, ZigScene &scene);
	bool read_control(RGL::tag_file &fp, ZigScene &scene);
	bool read_trigger(RGL::tag_file &fp, ZigScene &scene);
	bool read_walkable(RGL::tag_file &fp, ZigScene &scene);
	bool read_connection(RGL::tag_file &fp, ZigScene &scene);

	bool read_anim_tag(RGL::tag_file &fp, RGL::AnimationSetup &anim);
	void unexpected_tag(const RGL::tag_file &fp, std::string_view context);

	glm::vec3 pop_grid_pos(std::string_view &value) const;

private:
	std::string _roomName;
	uint32_t _item_start_line { 0 };
	RGL::AssetManager &_assets;
	RGL::AnimationSystem *_anims { nullptr };
	RGL::World &_world;
	std::string_view _filename;

	glm::vec3 _gridSize { 2, 2, 2 };
};
