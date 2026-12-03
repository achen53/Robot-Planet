#include "boids.hpp"
#include "mesh_collision.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "map_generation_system.hpp"
#include "spatial_grid.hpp"
#include "tiny_ecs_registry.hpp"

namespace
{
	// Tuning for one boid type. Each force is turned into a steering force with steerTowards, scaled
	// by its weight, and summed into an acceleration, which is capped at max_steer_force.
	struct BoidParams
	{
		// Slowest the boid will move, as a fraction of its move_speed (the max). 1 gives a constant speed.
		float min_speed_ratio = 1.f;

		// Cap on the total steering force (the weighted sum), in units per second squared. Lower values
		// give wider turns.
		float max_steer_force = 1000.f;

		// Flockmates (same type) within perception_radius are aligned with and cohered to. Enemies
		// within avoidance_radius (any type) are separated from.
		float perception_radius = 100.f;
		float avoidance_radius = 25.f;

		float align_weight = 5.f;      // match flockmates' heading
		float cohere_weight = 1.f;     // move toward flockmates' center
		float separate_weight = 1.f;   // move away from close enemies

		// Wall avoidance: when the swept path ahead (wall_look_ahead long, 2 * wall_half_width wide)
		// hits a wall cell, steer toward the nearest clear direction.
		float wall_look_ahead = 200.f;
		float wall_half_width = 25.f;
		float wall_weight = 10.f;

		// Backstop for boids already touching or inside a wall: push away from wall cells.
		float wall_push_radius = 35.f;

		// ORCA collision avoidance (see namespace orca): the final velocity is the closest one to the
		// steered velocity that avoids hitting any of the nearest orca_max_neighbors enemies within
		// orca_neighbor_distance over the next orca_time_horizon seconds.
		float orca_fallback_radius = 20.f; // Only for an entity without a collider (shouldn't happen)
		float orca_time_horizon = 1.f;
		float orca_neighbor_distance = 100.f;
		int orca_max_neighbors = 10;
	};

	// Params for each BoidType, in enum order.
	constexpr std::array<BoidParams, BoidTypeCount> boid_type_params = {
		// Swarm
		BoidParams{},
	};

	// The size ORCA treats an enemy as: its collider's bounding radius, or `fallback` for an entity
	// without a collider.
	float colliderRadius(Entity entity, float fallback)
	{
		if (!registry.colliders.has(entity) || !registry.motions.has(entity))
			return fallback;
		return get_collider_radius(registry.colliders.get(entity), registry.motions.get(entity).scale);
	}

	// True if the swept path of half-width `half_width` from `from` along `direction` for `length`
	// crosses no wall cell (checked along the center line and both edges).
	bool isPathClear(vec2 from, vec2 direction, float length, float half_width)
	{
		const vec2 side(-direction.y, direction.x);
		const vec2 end = from + direction * length;
		for (const float offset : { 0.f, -half_width, half_width })
			if (!spatial_grid.isSegmentClear(from + side * offset, end + side * offset))
				return false;
		return true;
	}

	// Sum of pushes away from wall cells within radius of position.
	vec2 getWallRepulsion(vec2 position, float radius)
	{
		const float half_cell = map_generation::tile_size / 2.f;
		const GridPosition min_cell = spatial_grid.worldToGridPosition(position - vec2(radius));
		const GridPosition max_cell = spatial_grid.worldToGridPosition(position + vec2(radius));
		vec2 push(0.f);
		for (int x = min_cell.first; x <= max_cell.first; ++x) {
			for (int y = min_cell.second; y <= max_cell.second; ++y) {
				if (!spatial_grid.isBlocked({ x, y }))
					continue;
				// Push away from the nearest point of the wall cell, so long walls push straight
				// out instead of toward each cell's center.
				const vec2 center = spatial_grid.gridPositionToWorld({ x, y });
				const vec2 nearest = glm::clamp(position, center - half_cell, center + half_cell);
				vec2 away = position - nearest;
				float distance = glm::length(away);
				if (distance <= 0.f) {
					// Inside the wall cell: push out from its center instead.
					away = position - center;
					distance = glm::length(away);
					if (distance > 0.f)
						push += away / distance;
					continue;
				}
				if (distance < radius)
					push += away / distance * (1.f - distance / radius);
			}
		}
		return push;
	}

	// Steering force toward `direction`: the velocity wanted along it minus the current velocity.
	// The wanted speed is max_speed scaled by the direction's length (clamped to 1), so a short
	// direction vector gives a gentle force and a unit or longer one gives full strength. Zero for a
	// zero direction. Not capped: steerBoid caps the weighted sum.
	vec2 steerTowards(vec2 direction, vec2 velocity, float max_speed)
	{
		const float length = glm::length(direction);
		if (length <= 0.f)
			return vec2(0.f);
		return direction / length * (max_speed * std::min(length, 1.f)) - velocity;
	}

}

// ORCA (Optimal Reciprocal Collision Avoidance, van den Berg et al.), after the RVO2 library.
// Each neighbour yields a half-plane of velocities that avoid colliding with it within a time
// horizon, assuming it takes half the avoidance. The boid then picks the velocity closest to
// its preferred one inside every half-plane, found by 2D linear programming.
namespace orca
{
	struct Line
	{
		vec2 point;
		vec2 direction;
	};

	struct Neighbor
	{
		vec2 position;
		vec2 velocity;
		float radius;
	};

	constexpr float epsilon = 1e-5f;

	float det(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }

	// Optimizes along lines[line_no] within the speed circle and every earlier line.
	bool linearProgram1(const std::vector<Line>& lines, std::size_t line_no, float radius,
		vec2 opt_velocity, bool direction_opt, vec2& result)
	{
		const Line& line = lines[line_no];
		const float dot_product = glm::dot(line.point, line.direction);
		const float discriminant = dot_product * dot_product + radius * radius - glm::dot(line.point, line.point);
		if (discriminant < 0.f)
			return false; // The line misses the speed circle.

		const float sqrt_discriminant = std::sqrt(discriminant);
		float t_left = -dot_product - sqrt_discriminant;
		float t_right = -dot_product + sqrt_discriminant;

		for (std::size_t i = 0; i < line_no; ++i) {
			const float denominator = det(line.direction, lines[i].direction);
			const float numerator = det(lines[i].direction, line.point - lines[i].point);
			if (std::fabs(denominator) <= epsilon) {
				// Parallel lines.
				if (numerator < 0.f)
					return false;
				continue;
			}
			const float t = numerator / denominator;
			if (denominator >= 0.f)
				t_right = std::min(t_right, t);
			else
				t_left = std::max(t_left, t);
			if (t_left > t_right)
				return false;
		}

		if (direction_opt) {
			// Optimize direction.
			result = glm::dot(opt_velocity, line.direction) > 0.f
				? line.point + t_right * line.direction
				: line.point + t_left * line.direction;
		}
		else {
			// Optimize closest point.
			const float t = glm::dot(line.direction, opt_velocity - line.point);
			result = line.point + glm::clamp(t, t_left, t_right) * line.direction;
		}
		return true;
	}

	// Returns lines.size() if every line is satisfied, otherwise the index of the first one that
	// could not be.
	std::size_t linearProgram2(const std::vector<Line>& lines, float radius, vec2 opt_velocity,
		bool direction_opt, vec2& result)
	{
		if (direction_opt)
			result = opt_velocity * radius;
		else if (glm::dot(opt_velocity, opt_velocity) > radius * radius)
			result = glm::normalize(opt_velocity) * radius;
		else
			result = opt_velocity;

		for (std::size_t i = 0; i < lines.size(); ++i) {
			if (det(lines[i].direction, lines[i].point - result) > 0.f) {
				// The result violates line i, so it has to lie on it.
				const vec2 temp_result = result;
				if (!linearProgram1(lines, i, radius, opt_velocity, direction_opt, result)) {
					result = temp_result;
					return i;
				}
			}
		}
		return lines.size();
	}

	// With no valid velocity, picks the one that least violates the lines from begin_line on.
	void linearProgram3(const std::vector<Line>& lines, std::size_t begin_line, float radius, vec2& result)
	{
		float distance = 0.f;
		for (std::size_t i = begin_line; i < lines.size(); ++i) {
			if (det(lines[i].direction, lines[i].point - result) > distance) {
				std::vector<Line> projected;
				for (std::size_t j = 0; j < i; ++j) {
					Line line;
					const float determinant = det(lines[i].direction, lines[j].direction);
					if (std::fabs(determinant) <= epsilon) {
						if (glm::dot(lines[i].direction, lines[j].direction) > 0.f)
							continue; // Same direction.
						line.point = 0.5f * (lines[i].point + lines[j].point);
					}
					else {
						line.point = lines[i].point + (det(lines[j].direction, lines[i].point - lines[j].point) /
							determinant) * lines[i].direction;
					}
					line.direction = glm::normalize(lines[j].direction - lines[i].direction);
					projected.push_back(line);
				}

				const vec2 temp_result = result;
				if (linearProgram2(projected, radius, vec2(-lines[i].direction.y, lines[i].direction.x), true,
					result) < projected.size())
					result = temp_result; // Only happens from rounding error.

				distance = det(lines[i].direction, lines[i].point - result);
			}
		}
	}

	// The velocity closest to `preferred` (within max_speed) that avoids colliding with the
	// neighbours within time_horizon seconds. `radius` is the boid's radius, and each neighbour has its own.
	vec2 computeVelocity(vec2 position, vec2 velocity, vec2 preferred, const std::vector<Neighbor>& neighbors,
		float radius, float max_speed, float time_horizon, float time_step)
	{
		std::vector<Line> lines;
		const float inv_time_horizon = 1.f / time_horizon;
		const float inv_time_step = 1.f / time_step;
		for (const Neighbor& other : neighbors) {
			const float combined_radius = radius + other.radius;
			const float combined_radius_sq = combined_radius * combined_radius;
			const vec2 relative_position = other.position - position;
			const vec2 relative_velocity = velocity - other.velocity;
			const float dist_sq = glm::dot(relative_position, relative_position);

			Line line;
			vec2 u;
			if (dist_sq > combined_radius_sq) {
				// No collision yet.
				const vec2 w = relative_velocity - inv_time_horizon * relative_position;
				const float w_length_sq = glm::dot(w, w);
				const float dot_product1 = glm::dot(w, relative_position);

				if (dot_product1 < 0.f && dot_product1 * dot_product1 > combined_radius_sq * w_length_sq) {
					// Project on the cut-off circle.
					const float w_length = std::sqrt(w_length_sq);
					const vec2 unit_w = w / w_length;
					line.direction = vec2(unit_w.y, -unit_w.x);
					u = (combined_radius * inv_time_horizon - w_length) * unit_w;
				}
				else {
					// Project on a leg of the velocity obstacle cone.
					const float leg = std::sqrt(dist_sq - combined_radius_sq);
					if (det(relative_position, w) > 0.f) {
						line.direction = vec2(
							relative_position.x * leg - relative_position.y * combined_radius,
							relative_position.x * combined_radius + relative_position.y * leg) / dist_sq;
					}
					else {
						line.direction = -vec2(
							relative_position.x * leg + relative_position.y * combined_radius,
							-relative_position.x * combined_radius + relative_position.y * leg) / dist_sq;
					}
					u = glm::dot(relative_velocity, line.direction) * line.direction - relative_velocity;
				}
			}
			else {
				// Already overlapping: separate within one time step.
				const vec2 w = relative_velocity - inv_time_step * relative_position;
				const float w_length = glm::length(w);
				if (w_length <= 0.f)
					continue;
				const vec2 unit_w = w / w_length;
				line.direction = vec2(unit_w.y, -unit_w.x);
				u = (combined_radius * inv_time_step - w_length) * unit_w;
			}

			// Each takes half the responsibility for avoiding the other.
			line.point = velocity + 0.5f * u;
			lines.push_back(line);
		}

		vec2 result;
		const std::size_t line_fail = linearProgram2(lines, max_speed, preferred, false, result);
		if (line_fail < lines.size())
			linearProgram3(lines, line_fail, max_speed, result);
		return result;
	}
}

void steerBoid(Entity boid, float elapsed_ms)
{
	const BoidType type = registry.boids.get(boid).type;
	const BoidParams& params = boid_type_params[static_cast<std::size_t>(type)];

	Motion& motion = registry.motions.get(boid);
	const vec2 position = motion.position;
	const float max_speed = registry.stats.get(boid).move_speed;
	const float min_speed = max_speed * params.min_speed_ratio;

	vec2 avg_flock_heading(0.f);
	vec2 flock_center(0.f);
	vec2 avoidance_heading(0.f);
	int flockmates = 0;
	std::vector<orca::Neighbor> orca_neighbors;

	const float query_radius = std::max({ params.perception_radius, params.avoidance_radius,
		params.orca_neighbor_distance });
	std::vector<Entity> nearby;
	spatial_grid.getNearbyDynamicEntities(position, query_radius, nearby);

	for (Entity other : nearby) {
		if (other == boid || !registry.enemies.has(other) || !registry.motions.has(other))
			continue;
		const Motion& other_motion = registry.motions.get(other);
		const vec2 offset = other_motion.position - position;
		const float sqr_distance = glm::dot(offset, offset);

		// Flockmates: same type boids within perception range.
		if (sqr_distance < params.perception_radius * params.perception_radius &&
			registry.boids.has(other) && registry.boids.get(other).type == type) {
			const float speed = glm::length(other_motion.velocity);
			if (speed > 0.f)
				avg_flock_heading += other_motion.velocity / speed;
			flock_center += other_motion.position;
			++flockmates;
		}

		if (sqr_distance < params.orca_neighbor_distance * params.orca_neighbor_distance)
			orca_neighbors.push_back({ other_motion.position, other_motion.velocity,
				colliderRadius(other, params.orca_fallback_radius) });

		// Separation: away from every close enemy, fading linearly from full strength when touching
		// to none at avoidance_radius.
		if (sqr_distance > 0.f && sqr_distance < params.avoidance_radius * params.avoidance_radius) {
			const float distance = std::sqrt(sqr_distance);
			avoidance_heading -= offset / distance * (1.f - distance / params.avoidance_radius);
		}
	}

	const auto steer = [&](vec2 direction, float weight) {
		return steerTowards(direction, motion.velocity, max_speed) * weight;
	};

	// Close enemies push a boid even when it has no flockmates.
	vec2 acceleration = steer(avoidance_heading, params.separate_weight);
	if (flockmates > 0) {
		flock_center /= static_cast<float>(flockmates);
		// Alignment always at full strength (the heading sum is normalized); cohesion ramps up
		// with distance from the flock center, reaching full strength at perception_radius.
		const float heading_length = glm::length(avg_flock_heading);
		if (heading_length > 0.f)
			acceleration += steer(avg_flock_heading / heading_length, params.align_weight);
		acceleration += steer((flock_center - position) / params.perception_radius, params.cohere_weight);
	}

	// Wall avoidance. If the way ahead is blocked, try directions fanning out from the heading (the
	// facing when standing still) and steer toward the first clear one, left before right.
	const vec2 heading = glm::length(motion.velocity) > 0.f
		? glm::normalize(motion.velocity)
		: vec2(std::cos(motion.angle), std::sin(motion.angle));
	const auto steer_around = [&](const auto& is_clear, float weight) {
		constexpr float angle_step = 15.f * M_PI / 180.f;
		for (int i = 1; i <= 12; ++i) {
			const auto rotated = [&](float angle) {
				const float c = std::cos(angle), s = std::sin(angle);
				return vec2(heading.x * c - heading.y * s, heading.x * s + heading.y * c);
			};
			const vec2 left = rotated(i * angle_step);
			const vec2 right = rotated(-i * angle_step);
			const bool left_clear = is_clear(left);
			const bool right_clear = is_clear(right);
			if (!left_clear && !right_clear)
				continue;
			acceleration += steer(left_clear ? left : right, weight);
			return;
		}
	};
	const auto walls_clear = [&](vec2 direction) {
		return isPathClear(position, direction, params.wall_look_ahead, params.wall_half_width);
	};
	if (!walls_clear(heading))
		steer_around(walls_clear, params.wall_weight);
	acceleration += steer(getWallRepulsion(position, params.wall_push_radius), params.wall_weight);

	// Cap the total, so the weights are relative shares and max_steer_force sets how sharply it turns.
	const float acceleration_length = glm::length(acceleration);
	if (acceleration_length > params.max_steer_force)
		acceleration *= params.max_steer_force / acceleration_length;

	// Integrate, then clamp the speed.
	vec2 velocity = motion.velocity + acceleration * (elapsed_ms / 1000.f);
	// A boid never stops: if the forces cancel its velocity out, keep its previous heading (or its
	// facing if it was at rest).
	if (glm::length(velocity) < 1e-3f) {
		velocity = glm::length(motion.velocity) > 1e-3f
			? motion.velocity
			: vec2(std::cos(motion.angle), std::sin(motion.angle));
	}
	const float speed = glm::length(velocity);
	velocity = velocity / speed * glm::clamp(speed, min_speed, max_speed);
	// ORCA adjusts the steered velocity to avoid the nearest enemies (its speed may drop to do so). Only
	// the nearest orca_max_neighbors matter, so keep just those.
	if (static_cast<int>(orca_neighbors.size()) > params.orca_max_neighbors) {
		std::nth_element(orca_neighbors.begin(), orca_neighbors.begin() + params.orca_max_neighbors,
			orca_neighbors.end(), [&position](const orca::Neighbor& a, const orca::Neighbor& b) {
				const vec2 da = a.position - position, db = b.position - position;
				return glm::dot(da, da) < glm::dot(db, db);
			});
		orca_neighbors.resize(params.orca_max_neighbors);
	}
	if (!orca_neighbors.empty()) {
		velocity = orca::computeVelocity(position, motion.velocity, velocity, orca_neighbors,
			colliderRadius(boid, params.orca_fallback_radius), max_speed, params.orca_time_horizon, elapsed_ms / 1000.f);
	}
	motion.velocity = velocity;
}
