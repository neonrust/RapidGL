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
		if(max >= 0 and len_sq > max*max)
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
	for(auto [entity_id, transform, velocity, params]: entities.view<component::Transform, component::Velocity, component::MovementParams>().each())
	{
		bool clear_end_pos = false;

		if(velocity.value != glm::vec3(0))
		{
			const auto distance = velocity.value * frame_time_f;

			auto position = transform.position() + distance;

			if(params.end_position.has_value())
			{
				// cap position at 'end_position', each axis separately

				const auto end = params.end_position.value();

				if((velocity.value.x > 0 and position.x > end.x) or (velocity.value.x < 0 and position.x < end.x))
					position.x = end.x;
				if((velocity.value.y > 0 and position.y > end.y) or (velocity.value.y < 0 and position.y < end.y))
					position.y = end.y;
				if((velocity.value.z > 0 and position.z > end.z) or (velocity.value.z < 0 and position.z < end.z))
					position.z = end.z;

				if(position == end)  // end position has been reached, clear 'end_position'
					clear_end_pos = true;
			}

			transform.set_position(position);

			entities.replace<component::Transform>(entity_id, transform);
		}
		else if(params.end_position.has_value())
		{
			transform.set_position(params.end_position.value());
			// end position has been reached, clear 'end_position'
			clear_end_pos = true;
		}

		if(clear_end_pos)
		{
			params.end_position = std::nullopt;
			entities.replace<component::MovementParams>(entity_id, params);
		}
	}
}

} // RGL