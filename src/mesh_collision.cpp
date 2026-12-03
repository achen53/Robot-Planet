#include "mesh_collision.hpp"
#include <algorithm>
#include <limits>
#include <glm/glm.hpp>

static float get_bounding_radius(const std::vector<vec2>& vertices,
    const vec2& scale)
{
    float maxDistanceSquared = 0.f;

    for (const vec2& vertex : vertices) {
        const vec2 scaledVertex = vertex * scale;

        maxDistanceSquared = std::max(
            maxDistanceSquared,
            dot(scaledVertex, scaledVertex)
        );
    }

    return std::sqrt(maxDistanceSquared);
}

float get_collider_radius(Collider& collider, const vec2& scale)
{
    // Circle colliders store their radius. Mesh colliders compute it once and cache it.
    if (collider.type != ColliderType::Circle && !collider.radius)
        collider.radius = get_bounding_radius(collider.vertices, scale);
    return collider.radius;
}

CollisionResult mesh_mesh_collision(const Motion& first_motion, Collider& first_collider,
                                    const Motion& second_motion, Collider& second_collider)
{
    // Rough collision check using bounding circles
    const vec2 difference = first_motion.position - second_motion.position;
    const float distance_squared = difference.x * difference.x + difference.y * difference.y;
    const float radius_sum = get_collider_radius(first_collider, first_motion.scale) +
        get_collider_radius(second_collider, second_motion.scale);

    if (distance_squared >= radius_sum * radius_sum)
        return {}; // No collision if bounding circles don't overlap

    Transform transformA;
    Transform transformB;

    transformA.translate(first_motion.position);
    if (first_collider.is_rotated) transformA.rotate(first_motion.angle);
    transformA.scale(first_motion.scale);

    transformB.translate(second_motion.position);
    if (second_collider.is_rotated) transformB.rotate(second_motion.angle);
    transformB.scale(second_motion.scale);

    // Reuse world-space vertex buffers between collision checks.
    static thread_local std::vector<vec2> worldVerticesA, worldVerticesB;

    worldVerticesA.clear();
    worldVerticesB.clear();

    worldVerticesA.reserve(first_collider.vertices.size());
    worldVerticesB.reserve(second_collider.vertices.size());
    for (const vec2& vertex : first_collider.vertices)
        worldVerticesA.push_back(
            vec2(transformA.mat * vec3(vertex, 1.0f))
        );

    for (const vec2& vertex : second_collider.vertices)
        worldVerticesB.push_back(
            vec2(transformB.mat * vec3(vertex, 1.0f))
        );

    // Perform full mesh-mesh collision using SAT
    CollisionResult result;
    if (!check_collision_SAT(worldVerticesA, worldVerticesB, result))
        return {}; // No collision

    result.collided = true;
    return result;
}

CollisionResult mesh_circle_collision(const Motion& mesh_motion, Collider& mesh_collider,
    const Motion& circle_motion, const Collider& circle_collider)
{
    // Rough collision check using bounding circles
    const vec2 difference = mesh_motion.position - circle_motion.position;
    const float distance_squared = difference.x * difference.x + difference.y * difference.y;
    const float radius_sum = get_collider_radius(mesh_collider, mesh_motion.scale) + circle_collider.radius;

    if (distance_squared >= radius_sum * radius_sum)
        return {}; // No collision if bounding circles don't overlap
    
    Transform transform;
    transform.translate(mesh_motion.position);
    if (mesh_collider.is_rotated) transform.rotate(mesh_motion.angle);
    transform.scale(mesh_motion.scale);

    // Reuse the transformed mesh vertex buffer.
    static thread_local std::vector<vec2> world_vertices;
    world_vertices.clear();
    world_vertices.reserve(mesh_collider.vertices.size());

    for (const vec2& vertex : mesh_collider.vertices) {
        world_vertices.push_back(
            vec2(transform.mat * vec3(vertex, 1.f))
        );
    }

    // Perform full mesh-mesh collision using SAT
    CollisionResult result;
    if (!check_circle_collision_SAT(world_vertices, circle_motion.position, circle_collider.radius, result))
        return {}; // No collision

    result.collided = true;
    return result;

}

bool check_circle_collision_SAT(const std::vector<vec2>& mesh_vertices, const vec2& circle_center, float radius, CollisionResult& result)
{
    // Reuse separating axes and reserve space for the circle axis.
    static thread_local std::vector<vec2> axes;
    axes.clear();
    axes.reserve(mesh_vertices.size() + 1);

    append_axes(mesh_vertices, axes);

    // Find the closest vertex to the circle centre
    vec2 closestVertex = mesh_vertices[0];
    vec2 offset = closestVertex - circle_center;
    float closest_dist_squared = dot(offset, offset);

    for (const vec2& vertex : mesh_vertices) {
        offset = vertex - circle_center;
        float dist_squared = dot(offset, offset);

        if (dist_squared < closest_dist_squared) {
            closest_dist_squared = dist_squared;
            closestVertex = vertex;
        }
    }

    offset = closestVertex - circle_center;

    if (dot(offset, offset) > 0.f)
        axes.push_back(glm::normalize(offset));

    float minOverlap = std::numeric_limits<float>::max();
    vec2 smallestAxis{};

    for (const vec2& axis : axes)
    {
        // Project polygon
        float mesh_max, mesh_min;
        project_vertices(mesh_vertices, axis, mesh_min, mesh_max);

        // Project circle
        float center_projected = dot(circle_center, axis);
        float circle_min = center_projected - radius;
        float circle_max = center_projected + radius;

        if (mesh_max < circle_min || circle_max < mesh_min)
            return false;

        // Distance required to move the mesh out of the circle.
        float move_negative = mesh_max - circle_min;
        float move_positive = circle_max - mesh_min;

        bool use_negative = move_negative < move_positive;
        float overlap = use_negative ? move_negative : move_positive;

        if (overlap < minOverlap)
        {
            minOverlap = overlap;
            smallestAxis = use_negative ? -axis : axis;
        }
    }

    // Store the MTV (Minimum Translation Vector)
    result.normal = smallestAxis;
    result.depth = minOverlap;
    return true;
}

bool check_collision_SAT(const std::vector<vec2>& verticesA, const std::vector<vec2>& verticesB, CollisionResult& result)
{
    float minOverlap = std::numeric_limits<float>::max();
    vec2 smallestAxis{};

    // Reuse a single buffer for both polygons' separating axes.
    static thread_local std::vector<vec2> axes;
    axes.clear();
    axes.reserve(verticesA.size() + verticesB.size());

    append_axes(verticesA, axes);
    append_axes(verticesB, axes);

    for (const vec2& axis : axes)
    {
        float minA, maxA, minB, maxB;
        project_vertices(verticesA, axis, minA, maxA);
        project_vertices(verticesB, axis, minB, maxB);

        // Check for overlap
        if (maxA < minB || maxB < minA)
            return false; // Separating axis found, no collision

        // Distance needed to move A out of B in either direction.
        float move_negative = maxA - minB;
        float move_positive = maxB - minA;

        bool use_negative = move_negative < move_positive;
        float overlap = use_negative ? move_negative : move_positive;

        if (overlap < minOverlap)
        {
            minOverlap = overlap;
            smallestAxis = use_negative ? -axis : axis;
        }
    }

    // Store the MTV (Minimum Translation Vector)
    result.normal = smallestAxis;
    result.depth = minOverlap;
    return true;
}

void project_vertices(const std::vector<vec2>& vertices, const vec2& axis, float& min, float& max)
{
    min = std::numeric_limits<float>::max();
    max = std::numeric_limits<float>::lowest();

    for (const vec2& vertex : vertices)
    {
        float projection = glm::dot(vertex, axis);
        min = std::min(min, projection);
        max = std::max(max, projection);
    }
}

// Append polygon edge normals without allocating a new vector.
void append_axes(const std::vector<vec2>& vertices,
    std::vector<vec2>& axes)
{

    for (size_t i = 0; i < vertices.size(); ++i)
    {
        vec2 edge = vertices[(i + 1) % vertices.size()] - vertices[i];
        axes.push_back(glm::normalize(vec2(-edge.y, edge.x))); // Perpendicular axis
    }
}