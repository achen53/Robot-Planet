#pragma once

#include "common.hpp"
#include "tiny_ecs.hpp"
#include "components.hpp"
#include "tiny_ecs_registry.hpp"
#include <vector>
#include <utility>

// A simple physics system that moves rigid bodies and checks for collision
class PhysicsSystem
{
private:
	// Reusable collision candidate buffer.
	std::vector<std::pair<Entity, Entity>> candidate_pairs;

public:
	void step(float elapsed_ms);

	PhysicsSystem()
	{
	}
};
