#pragma once

#include "components.hpp"
#include <algorithm>
#include <cmath>

// Shared Food Planet cannon positioning for rendering and projectile spawning.
namespace food_boss_layout {

    constexpr float pi = 3.14159265359f;

    struct TubePose {
        TEXTURE_ASSET_ID texture;
        vec2 center;
        float size;
        float angle;
        vec2 muzzle;
    };

    inline float ease(float progress) {
        progress = std::clamp(progress, 0.f, 1.f);
        return progress * progress * (3.f - 2.f * progress);
    }

    inline vec2 directionAt(float angle) {
        return { std::cos(angle), std::sin(angle) };
    }

    inline vec2 rotate(vec2 offset, float angle) {
        const float c = std::cos(angle);
        const float s = std::sin(angle);

        return {
            offset.x * c - offset.y * s,
            offset.x * s + offset.y * c
        };
    }

    inline float bodySize(const Motion& motion) {
        return std::abs(motion.scale.x) * ENEMY_SPRITE_SCALE;
    }

    // Preserve the existing guided missile launcher's appearance.
    inline TubePose launcher(const Motion& motion,
        float aim, float extension, float firing_ms)
    {
        const float body = bodySize(motion);
        const float length = body * 0.28f * ease(extension);

        const float recoil = body * 0.025f *
            std::clamp(firing_ms / 180.f, 0.f, 1.f);

        const vec2 center = motion.position +
            directionAt(aim) *
            (body * 0.15f + length / 2.f - recoil);

        const float rotation = aim - pi / 2.f;

        // Position of the opening in the original Tube 1 artwork.
        const vec2 muzzle = center +
            rotate(vec2(-0.04f, 0.20f) * length, rotation);

        return {
            TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_01,
            center, length, rotation, muzzle
        };
    }

    // Calculate either the straight burst tube or angled orbit tube.
    // side = -1 for left, +1 for right.
    inline TubePose pair(const Motion& motion,
        float aim, float extension, float firing_ms,
        bool angled, int side)
    {
        const float body = bodySize(motion);
        const float progress = ease(extension);

        // Orbit tubes are slightly shorter than burst tubes.
        const float size = body * (angled ? 0.36f : 0.40f);

        const float recoil = body * 0.035f *
            std::clamp(firing_ms / 150.f, 0.f, 1.f);

        // Keep the fully extended tubes closer to the boss's center.
        const float extended_root = angled ? 0.15f : 0.13f;

        const float root_distance =
            body * (-0.18f +
                (extended_root + 0.18f) * progress) - recoil;

        const vec2 direction = directionAt(aim);
        const vec2 perpendicular = { -direction.y, direction.x };

        const vec2 root = motion.position +
            direction * root_distance +
            perpendicular * (body * 0.11f * side);

        TEXTURE_ASSET_ID texture;
        vec2 original_root;
        vec2 original_muzzle;
        float original_angle;

        if (angled) {
            texture = side < 0
                ? TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_05
                : TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_04;

            original_angle = side < 0
                ? -5.f * pi / 6.f
                : -pi / 6.f;

            original_root = { -side * 0.46f, 0.14f };
            original_muzzle = { side * 0.40f, -0.19f };
        }
        else {
            texture = side < 0
                ? TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_02
                : TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_03;

            original_angle = side < 0 ? pi : 0.f;

            original_root = { -side * 0.48f, 0.f };
            original_muzzle = { side * 0.42f, -0.02f };
        }

        const float rotation = aim - original_angle;

        const vec2 center = root -
            rotate(original_root * size, rotation);

        const vec2 muzzle = center +
            rotate(original_muzzle * size, rotation);

        return {
            texture, center, size, rotation, muzzle
        };
    }

    // Visual-only folding-fan pipes for the Burst attack.
// index = 0..4 from left to right.
    inline TubePose burstFan(const Motion& motion,
        float aim, float extension, float firing_ms, int index)
    {
        const float body = bodySize(motion);
        const float progress = ease(extension);

        const float recoil = body * 0.035f *
            std::clamp(firing_ms / 150.f, 0.f, 1.f);

        index = std::clamp(index, 0, 4);

        float spread_multiplier = 0.f;
        float lateral_multiplier = 0.f;
        float forward_adjust = 0.f;
        float size_multiplier = 0.39f;

        TEXTURE_ASSET_ID texture =
            TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_03;

        vec2 original_root = { -0.48f, 0.f };
        vec2 original_muzzle = { 0.42f, -0.02f };
        float original_angle = 0.f;

        switch (index) {

        case 0:
            // Outer left
            spread_multiplier = -2.f;
            lateral_multiplier = -0.12f;
            forward_adjust = -0.01f;
            size_multiplier = 0.30f;

            texture = TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_05;
            original_angle = -5.f * pi / 6.f;
            original_root = { 0.46f, 0.14f };
            original_muzzle = { -0.40f, -0.19f };
            break;

        case 1:
            // Inner left
            spread_multiplier = -1.f;
            lateral_multiplier = -0.06f;
            forward_adjust = 0.f;
            size_multiplier = 0.35f;

            texture = TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_02;
            original_angle = pi;
            original_root = { 0.48f, 0.f };
            original_muzzle = { -0.42f, -0.02f };
            break;

        case 2:
            // Center
            spread_multiplier = 0.f;
            lateral_multiplier = 0.f;
            forward_adjust = 0.015f;
            size_multiplier = 0.39f;

            texture = TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_03;
            original_angle = 0.f;
            original_root = { -0.48f, 0.f };
            original_muzzle = { 0.42f, -0.02f };
            break;

        case 3:
            // Inner right
            spread_multiplier = 1.f;
            lateral_multiplier = 0.06f;
            forward_adjust = 0.f;
            size_multiplier = 0.35f;

            texture = TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_03;
            original_angle = 0.f;
            original_root = { -0.48f, 0.f };
            original_muzzle = { 0.42f, -0.02f };
            break;

        case 4:
            // Outer right
            spread_multiplier = 2.f;
            lateral_multiplier = 0.12f;
            forward_adjust = -0.01f;
            size_multiplier = 0.30f;

            texture = TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_04;
            original_angle = -pi / 6.f;
            original_root = { -0.46f, 0.14f };
            original_muzzle = { 0.40f, -0.19f };
            break;
        }

        // Gradually unfold the pipes as they extend from the boss.
        const float spacing = 18.f * pi / 180.f;

        // Keep the pipes together when retracted and spread them
        // outward as the deployment animation progresses.
        const float angle =
            aim + spread_multiplier * spacing * progress;

        const float size = body * size_multiplier;

        const vec2 base_direction = directionAt(aim);
        const vec2 base_perpendicular = {
            -base_direction.y,
            base_direction.x
        };

        // Slide the pipes outward from behind the boss.
        const float root_distance =
            body * (
                -0.18f +
                (0.31f + forward_adjust) * progress
                ) - recoil;

        // Gradually separate the pipes to create a folding-fan motion.
        const vec2 root =
            motion.position +
            base_direction * root_distance +
            base_perpendicular *
            (body * lateral_multiplier * progress);

        const float rotation = angle - original_angle;

        const vec2 center =
            root - rotate(original_root * size, rotation);

        const vec2 muzzle =
            center + rotate(original_muzzle * size, rotation);

        return {
            texture,
            center,
            size,
            rotation,
            muzzle
        };
    }

    // Shared pose for the four rotating bullet-wall cannons.
    inline TubePose cross(const Motion& motion,
        float base_angle, int index, float extension)
    {
        const float body = bodySize(motion);
        const float progress = ease(extension);

        // Preserve the original straight tube size.
        const float size = body * 0.40f;

        // Keep the cannons mostly hidden behind the burger body.
        const float root_distance =
            body * (-0.18f + 0.22f * progress);

        const float angle =
            base_angle + index * (pi / 2.f);

        const vec2 direction = directionAt(angle);

        const vec2 root =
            motion.position + direction * root_distance;

        const vec2 center =
            root - rotate(vec2(-0.48f, 0.f) * size, angle);

        // Opening of the original right-facing Tube 3 artwork.
        const vec2 muzzle =
            center + rotate(vec2(0.42f, -0.02f) * size, angle);

        return {
            TEXTURE_ASSET_ID::FOOD_BOSS_TUBE_03,
            center,
            size,
            angle,
            muzzle
        };
    }
}