#pragma once

#include "common.hpp"
#include "components.hpp"

struct CollisionResult
{
	bool collided = false;
	vec2 normal = { 0.f, 0.f };
	float depth = 0.f;
};

// Function declarations
CollisionResult mesh_mesh_collision(const Motion& first_motion, Collider& first_collider,
                                    const Motion& second_motion, Collider& second_collider);

CollisionResult mesh_circle_collision(const Motion& mesh_motion, Collider& mesh_collider,
	const Motion& circle_motion, const Collider& circle_collider);

bool check_collision_SAT(const std::vector<vec2>& verticesA, const std::vector<vec2>& verticesB, CollisionResult& result);
bool check_circle_collision_SAT(const std::vector<vec2>& mesh_vertices, const vec2& circle_center, float radius, CollisionResult& result);

// The collider's bounding radius: a circle's radius, or for a mesh the distance from the center to the
// farthest vertex (scaled by `scale`), computed once and cached in Collider::radius.
float get_collider_radius(Collider& collider, const vec2& scale);

void project_vertices(const std::vector<vec2>& vertices, const vec2& axis, float& min, float& max);

// Append separating axes to a reusable buffer.
void append_axes(const std::vector<vec2>& vertices,
	std::vector<vec2>& axes);