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

	for(auto [entity_id, transform, acceleration, velocity, params]: entities.view<component::Transform, component::Acceleration, component::Velocity, component::MovementParams>().each())
	{
		bool clear_end_pos = false;

		if(acceleration.value != glm::vec3(0))
		{
			if(params.max_acceleration >= 0 and glm::length(acceleration.value) > params.max_acceleration)
				acceleration.value = glm::normalize(acceleration.value) * params.max_acceleration;

			velocity.value += acceleration.value * frame_time_f;

			if(params.max_speed >= 0 and glm::length(velocity.value) > params.max_speed)
				velocity.value = glm::normalize(velocity.value) * params.max_speed;

			const auto distance = velocity.value * frame_time_f;

			auto position = transform.position() + distance;

			if(params.end_position.has_value())
			{
				auto end = params.end_position.value();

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