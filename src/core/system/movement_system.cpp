#include "movement_system.h"

#include <entt/entity/registry.hpp>

#include "component/movement.h"
#include "component/transform.h"
#include "game_time.h"

namespace RGL::system
{

MovementSystem::MovementSystem() :
	EntitySystem("movement")
{
}

void MovementSystem::update(entt::registry &entities, std::chrono::nanoseconds frame_time)
{
	const auto frame_time_f = float(duration_cast<seconds_f>(frame_time).count());

	auto cap = [](glm::vec3 v, float max) -> glm::vec3 {
		const auto len_sq = glm::dot(v, v);
		if(len_sq > max*max)
			return v * max / std::sqrt(len_sq);
		return v;
	};

	// 1. AccelerationIntent -> Acceleration
	// 2. VelocityIntent -> Acceleration
	for(auto [entity_id, transform, params]: entities.view<component::Transform, component::MovementParams>().each())
	{
		const auto curr_velocity = entities.get_or_emplace<component::Velocity>(entity_id);

		glm::vec3 acc { 0 };
		if(const auto *acc_intent = entities.try_get<component::AccelerationIntent>(entity_id))
			acc += acc_intent->value;
		if(const auto *vel_intent = entities.try_get<component::VelocityIntent>(entity_id))
			acc += (vel_intent->value - curr_velocity.value) / frame_time_f;  // what it takes to reach the `velocity` this frame
		acc = cap(acc, params.max_acceleration);

		entities.emplace_or_replace<component::Acceleration>(entity_id, component::Acceleration{ acc });
	}

	// 3. Acceleration -> Velocity
	for(auto [entity_id, acceleration, transform, params]: entities.view<component::Acceleration, component::Transform, component::MovementParams>().each())
	{
		auto velocity = entities.get_or_emplace<component::Velocity>(entity_id);

		velocity.value += acceleration.value * frame_time_f;
		velocity.value = cap(velocity.value, params.max_speed);

		entities.replace<component::Velocity>(entity_id, velocity);
	}

	// 4. Velocity -> Transform
	for(auto [entity_id, transform, params]: entities.view<component::Transform, component::MovementParams>().each())
	{
		bool transform_updated = false;

		if(auto *ori_intent = entities.try_get<component::OrientationIntent>(entity_id); ori_intent)
		{
			const auto current = transform.orientation();

			auto target = ori_intent->value;
			if(glm::dot(current, target) < 0)  // q and -q are the same rotation; pick the short way
				target = -target;

			if(params.max_turn_rate < 0)
				transform.set_orientation(target);
			else
			{
				const auto angle = glm::angle(glm::inverse(current) * target);
				const auto max_step = params.max_turn_rate * frame_time_f;

				transform.set_orientation(angle <= max_step? target: glm::slerp(current, target, max_step / angle));
			}
			transform_updated = true;
		}

		if(auto *velocity = entities.try_get<component::Velocity>(entity_id); velocity and velocity->value != glm::vec3(0))
		{
			const auto distance = velocity->value * frame_time_f;

			auto position = transform.position() + distance;

			if(params.end_position.has_value())
			{
				// cap position at 'end_position', each axis separately

				const auto end = params.end_position.value();

				if((velocity->value.x > 0 and position.x > end.x) or (velocity->value.x < 0 and position.x < end.x))
					position.x = end.x;
				if((velocity->value.y > 0 and position.y > end.y) or (velocity->value.y < 0 and position.y < end.y))
					position.y = end.y;
				if((velocity->value.z > 0 and position.z > end.z) or (velocity->value.z < 0 and position.z < end.z))
					position.z = end.z;

				if(position == end)  // reached end position, clear it
				{
					params.end_position = std::nullopt;
					entities.replace<component::MovementParams>(entity_id, params);
				}
			}

			transform.set_position(position);
			transform_updated = true;
		}

		if(transform_updated)
			entities.replace<component::Transform>(entity_id, transform);
	}
}

void MovementSystem::set_params(entt::registry &entities, entt::entity entity_id, float max_speed, float max_acceleration, float max_turn_rate)
{
	assert(not std::isnan(max_speed) and not std::isnan(max_acceleration) and not std::isnan(max_turn_rate));

	auto set_params = [&](auto &params) {
		params.max_speed = max_speed;
		if(max_acceleration >= 0) // i.e. not DONT_CARE
			params.max_acceleration = max_acceleration;
		if(max_turn_rate >= 0)
			params.max_turn_rate = max_turn_rate;
	};

	auto *params = entities.try_get<component::MovementParams>(entity_id);
	if(params)
	{
		set_params(*params);
		entities.replace<component::MovementParams>(entity_id, *params);
	}
	else
	{
		component::MovementParams params;
		set_params(params);
		entities.emplace<component::MovementParams>(entity_id, params);
	}
}

} // RGL::system