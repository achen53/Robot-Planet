#pragma once

#include "components.hpp"
#include <algorithm>
#include <cmath>

namespace classic_boss_layout {

    struct CannonPose {
        vec2 center;
        float size;
        float angle;
        vec2 muzzle;
    };

    // Smoothly unfold and retract the modular cannons.
    inline float deploymentProgress(float extension)
    {
        const float t = std::clamp(extension, 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }

    // Shared layout for Burst and Orbit fan cannons.
    inline CannonPose fanCannon(
        const Motion& motion,
        float aim,
        float extension,
        float firing_ms,
        float spacing_degrees,
        int index)
    {
        const float body =
            std::abs(motion.scale.x) * ENEMY_SPRITE_SCALE;

        // Extract the cannons first, then unfold the fan.
        const float slide =
            deploymentProgress(extension / 0.80f);

        const float unfold =
            deploymentProgress((extension - 0.18f) / 0.82f);

        index = std::clamp(index, 0, 4);

        const float side = static_cast<float>(index - 2);

        constexpr float pi = 3.14159265359f;

        // Gradually spread the cannons during deployment.
        const float angle =
            aim + side * spacing_degrees *
            pi / 180.f * unfold;

        // Preserve the enlarged fan cannon dimensions.
        const float size =
            body * (0.54f - 0.035f * std::abs(side));

        // Smooth recoil: quick backward kick and gradual recovery.
        constexpr float recoil_duration_ms = 150.f;
        constexpr float recoil_kick_ms = 40.f;

        const float elapsed =
            recoil_duration_ms -
            std::clamp(firing_ms, 0.f, recoil_duration_ms);

        float recoil_progress = 0.f;

        if (firing_ms > 0.f) {

            if (elapsed < recoil_kick_ms) {

                recoil_progress = deploymentProgress(
                    elapsed / recoil_kick_ms
                );
            }
            else {

                recoil_progress = 1.f - deploymentProgress(
                    (elapsed - recoil_kick_ms) /
                    (recoil_duration_ms - recoil_kick_ms)
                );
            }
        }

        // Keep recoil subtle to avoid sudden visual shaking.
        const float recoil =
            body * 0.018f * recoil_progress;

        const vec2 forward = {
            std::cos(aim),
            std::sin(aim)
        };

        const vec2 perpendicular = {
            -forward.y,
            forward.x
        };

        const vec2 direction = {
            std::cos(angle),
            std::sin(angle)
        };

        // Smoothly extract and separate the cannons.
        const vec2 root =
            motion.position +
            forward * (body * (-0.16f + 0.43f * slide)) +
            perpendicular * (body * 0.075f * side * unfold);

        // Recoil the entire fan along its central aiming axis.
        const vec2 center =
            root +
            direction * (size * 0.30f) -
            forward * recoil;

        // Use the same muzzle position for rendering and firing.
        const vec2 muzzle =
            center + direction * (size * 0.26f);

        return { center, size, angle, muzzle };
    }

    // Short, heavy launcher for tracking projectiles.
    inline CannonPose trackingCannon(
        const Motion& motion,
        float aim,
        float extension,
        float /*firing_ms*/)
    {
        const float body =
            std::abs(motion.scale.x) * ENEMY_SPRITE_SCALE;

        const float progress =
            deploymentProgress(extension);

        // Preserve the compact launcher dimensions.
        const float size = body * 0.46f;

        const vec2 direction = {
            std::cos(aim),
            std::sin(aim)
        };

        // Extract the launcher smoothly from inside the boss.
        const vec2 root =
            motion.position +
            direction * (body * (-0.14f + 0.36f * progress));

        // Prevent sudden movement when launching a missile.
        const vec2 center =
            root + direction * (size * 0.30f);

        // Keep projectile spawning aligned with the barrel.
        const vec2 muzzle =
            center + direction * (size * 0.26f);

        return { center, size, aim, muzzle };
    }

    // Calculate the same cannon position for rendering and firing.
    inline CannonPose wallCannon(
        const Motion& motion, float angle, float extension)
    {
        const float body =
            std::abs(motion.scale.x) * ENEMY_SPRITE_SCALE;

        // Smooth deployment and retraction.
        const float t = std::clamp(extension, 0.f, 1.f);
        const float progress = t * t * (3.f - 2.f * t);

        const float size = body * 0.50f;

        // Keep the root hidden behind the mechanical body.
        const float distance =
            body * (0.08f + 0.25f * progress);

        const vec2 direction = {
            std::cos(angle),
            std::sin(angle)
        };

        const vec2 center =
            motion.position + direction * distance;

        // Account for the cannon texture's transparent padding.
        const vec2 muzzle =
            center + direction * (size * 0.26f);

        return { center, size, angle, muzzle };
    }
}