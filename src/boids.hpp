#pragma once

#include "common.hpp"
#include "components.hpp"
#include "tiny_ecs.hpp"

// Boids steering, inspiration from https://www.youtube.com/watch?v=bqtqltqcQhw
//
// An enemy is a boid if it has a Boid component (components.hpp), which names its BoidType.
// Boids align and cohere only with boids of the same type, and use their type's params, defined
// in boids.cpp. This file knows nothing about the AI: the AI decides when a boid flocks.

// Updates the boid's velocity from alignment, cohesion, separation and wall avoidance (the weighted
// sum of the forces is capped at the type's max_steer_force). The speed is clamped to between
// min_speed_ratio * Stats::move_speed and Stats::move_speed, then ORCA adjusts the velocity to
// avoid colliding with nearby enemies (which may lower the speed).
// Does not change the boid's angle. The entity must have a Boid component.
void steerBoid(Entity boid, float elapsed_ms);
