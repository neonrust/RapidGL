#pragma once

#include <string_view>

#include "animation/animation_curve.h"
#include "entity_system.h"
#include "component/animation.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

// #include "hash_combine.h"

// struct active_key_t
// {
// 	entt::entity anim_entity_id;
// 	entt::entity subject_entity_id;

// 	bool operator == (const active_key_t &that) const = default;
// };

// namespace std
// {
// template<>
// struct hash<active_key_t>
// {
// 	[[nodiscard]] inline size_t operator()(const active_key_t &k) const
// 	{
// 		size_t h { 0 };
// 		h = hash_combine(h, uint32_t(k.anim_entity_id));
// 		h = hash_combine(h, uint32_t(k.subject_entity_id));
// 		return h;
// 	}
// };
// }

namespace RGL
{

using SpatialCurve = std::array<anim::curve_ref<>, 3>;

struct AnimationSetup
{
	[[nodiscard]] size_t num_curves() const;
	[[nodiscard]] operator bool () const;
	void clear();

	SpatialCurve position;
	SpatialCurve orientation;
	SpatialCurve scale;

	anim::EndState end_state { anim::EndState::Clamp };
	seconds_f end_time { 0 };

	static constexpr size_t InfiniteLoops = 0;
	uint32_t total_loops { 1 };
};

class AnimationSystem : public system::EntitySystem
{
public:
	AnimationSystem(entt::registry &entities);
	
	entt::entity add(std::string_view name, entt::entity entity_id, const AnimationSetup &A);

	bool play(std::string_view name, seconds_f elapsed);
	bool play(std::string_view name, seconds_f elapsed, const glm::vec3 &offset);
	bool play(std::string_view name, seconds_f elapsed, const glm::vec3 &offset, const glm::quat &orientation);

	void stop(std::string_view name, bool reset_transform=false);

	bool is_playing(std::string_view name) const;

	void update(entt::registry &, std::chrono::nanoseconds frame_time) override;

	std::vector<std::string_view> names() const;

private:
	entt::registry &_entities;
	string_map<entt::entity> _nameToId;

	struct sampler_ctrl
	{
		entt::entity subject;

		seconds_f started;
		seconds_f last_update;
		seconds_f end_time;
		size_t loops_done { 0 };

		void reset_hint();
		void tesselate(float density=5.f);
		bool has_tesselation() const;
		seconds_f duration() const;
		seconds_f last_end_time() const;

		// struct
		// {
		// 	glm::vec3 position;
		// 	glm::vec3 orientation;
		// 	glm::vec3 scale;
		// } initial;
		glm::mat4 initial_transform;

		glm::vec3 position_offset;
		glm::quat orientation_offset;

		std::array<anim::curve_sampler<>, 9> samplers;
	};

	string_map<sampler_ctrl> _active;

	float _default_tesselation { 5.f };
};

} // RGL