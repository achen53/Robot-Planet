#pragma once

#include "tiny_ecs.hpp"
#include <optional>

bool is_damage_invulnerable(Entity target);

// Apply damage to an entity that has Health.
// Collision systems can call this after detecting a valid hit.
void apply_damage(Entity target, float amount,
    std::optional<Entity> attacker = std::nullopt);

// Update and remove expired hit-flash effects.
void update_hit_flashes(float elapsed_ms);
