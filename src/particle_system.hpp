#pragma once

#include <vector>
#include "components.hpp"

class ParticleSystem {
public:
    void emit(
        ParticleEmitter& emitter,
        glm::vec2 position,
        glm::vec2 direction,
        float dt
    );

    void step(float dt);
    void updateEmitters(float dt);

    void explode(glm::vec2 position, float scale);

    // Spawn theme-specific projectile impact effects.
    // Classic uses sparks and smoke; Food Planet uses coloured jam.
    void projectileImpact(Entity projectile);

private:
    // Reusable buffer for expired particle entities.
    std::vector<Entity> to_remove;

    void spawnParticle(
        const glm::vec2& position,
        const glm::vec2& direction
    );
};

extern ParticleSystem particle_system;