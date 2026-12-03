#pragma once

#include "components.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/geometric.hpp>

namespace classic_enemy_art {

    inline bool isRangedVariant(EnemyType type)
    {
        return type == EnemyType::Sprayer ||
            type == EnemyType::Cannoneer ||
            type == EnemyType::Sniper;
    }

    inline bool isVariant(EnemyType type)
    {
        return type == EnemyType::Shielder ||
            isRangedVariant(type);
    }

    // Keep the existing drawing scales, except for the larger Sniper.
    inline vec2 drawSize(const Motion& motion, EnemyType type)
    {
        float scale = CLASSIC_RANGED_DRAW_SCALE;

        switch (type) {
        case EnemyType::Shielder:
            scale = (50.f * ENEMY_SPRITE_SCALE) /
                BASIC_ENEMY_SPRITE_SIZE * 1.10f;
            break;

        case EnemyType::Sprayer:
            scale *= 1.30f;
            break;

        case EnemyType::Cannoneer:
            scale *= 1.10f;
            break;

        case EnemyType::Sniper:
            // Enlarge the previous Sniper drawing scale by 25%.
            scale *= 1.15f * 1.25f;
            break;

        default:
            break;
        }

        return glm::abs(motion.scale) * scale;
    }

    // All Classic variant artwork originally faces right.
    inline float facing(const Motion& motion, vec2 target)
    {
        return target.x < motion.position.x ? -1.f : 1.f;
    }

    // The point an enemy faces and aims its weapon at: the player while the enemy is aware of them,
    // otherwise a point ahead along its heading (motion.angle, which boids steering keeps smoothed).
    inline vec2 lookTarget(const Enemy& enemy, const Motion& motion, vec2 player_position)
    {
        if (enemy.has_player_vision_ms > 0.f)
            return player_position;
        return motion.position + vec2(std::cos(motion.angle), std::sin(motion.angle)) * 100.f;
    }

    inline bool isMoving(const Motion& motion)
    {
        return glm::dot(motion.velocity, motion.velocity) > 0.01f;
    }

    // Each enemy has a walking speed appropriate to its weight.
    inline float walkFrameDuration(const Enemy& enemy)
    {
        switch (enemy.type) {
        case EnemyType::Shielder:
            return enemy.current_movement_state == 0
                ? 50.f : 85.f;

        case EnemyType::Sprayer:
            return 80.f;

        case EnemyType::Cannoneer:
            return 100.f;

        case EnemyType::Sniper:
            return 75.f;

        default:
            return 100.f;
        }
    }

    // Reuse the existing per-enemy animation timer.
    // Do not reset the walk cycle when changing movement FSM states.
    inline void advanceWalk(
        Enemy& enemy, const Motion& motion, float elapsed_ms)
    {
        if (!isMoving(motion)) {
            enemy.run_timer_ms = 0.f;
            enemy.run_frame = 0;
            return;
        }

        enemy.run_timer_ms += std::max(0.f, elapsed_ms);

        const float frame_ms = walkFrameDuration(enemy);

        while (enemy.run_timer_ms >= frame_ms) {
            enemy.run_timer_ms -= frame_ms;
            enemy.run_frame = (enemy.run_frame + 1) % 8;
        }
    }

    // Index zero is idle; indices one through eight are walking.
    inline int bodyIndex(const Enemy& enemy, const Motion& motion)
    {
        return isMoving(motion)
            ? std::clamp(enemy.run_frame, 0, 7) + 1
            : 0;
    }

    // Weapon coordinates are measured on the 256 x 128 canvas.
    // Hand attachments are measured on each 256 x 256 body frame.
    struct RangedArt {
        TEXTURE_ASSET_ID body_idle;
        TEXTURE_ASSET_ID weapon_idle;
        float weapon_width;
        std::array<vec2, 9> hand_mounts;
        std::array<vec2, 3> muzzle_points;
    };

    inline const RangedArt* rangedArt(EnemyType type)
    {
        static const RangedArt sprayer = {
            TEXTURE_ASSET_ID::CLASSIC_SPRAYER_BODY_IDLE,
            TEXTURE_ASSET_ID::CLASSIC_SPRAYER_WEAPON_IDLE,
            65.f,
            { {
                { 105.f, 146.f },
                { 105.f, 145.f },
                { 104.f, 144.f },
                { 104.f, 145.f },
                { 103.f, 145.f },
                { 104.f, 145.f },
                { 103.f, 144.f },
                { 104.f, 145.f },
                { 105.f, 146.f }
            } },
            { {
                { 169.24f, 61.92f },
                { 163.26f, 54.56f },
                { 166.02f, 60.08f }
            } }
        };

        static const RangedArt cannoneer = {
            TEXTURE_ASSET_ID::CLASSIC_CANNONEER_BODY_IDLE,
            TEXTURE_ASSET_ID::CLASSIC_CANNONEER_WEAPON_IDLE,
            83.f,
            { {
                { 70.f, 155.f },
                { 82.f, 155.f },
                { 82.f, 155.f },
                { 90.f, 156.f },
                { 90.f, 156.f },
                { 87.f, 154.f },
                { 95.f, 156.f },
                { 87.f, 156.f },
                { 91.f, 154.f }
            } },
            { {
                { 167.30f, 62.07f },
                { 163.f, 54.33f },
                { 169.88f, 59.49f }
            } }
        };

        static const RangedArt sniper = {
            TEXTURE_ASSET_ID::CLASSIC_SNIPER_BODY_IDLE,
            TEXTURE_ASSET_ID::CLASSIC_SNIPER_WEAPON_IDLE,
            88.f,
            { {
                { 99.f, 149.f },
                { 101.f, 148.f },
                { 110.f, 146.f },
                { 111.f, 148.f },
                { 107.f, 149.f },
                { 113.f, 147.f },
                { 108.f, 146.f },
                { 111.f, 147.f },
                { 108.f, 146.f }
            } },
            { {
                { 191.50f, 51.15f },
                { 181.15f, 47.10f },
                { 193.75f, 51.15f }
            } }
        };

        switch (type) {
        case EnemyType::Sprayer:
            return &sprayer;

        case EnemyType::Cannoneer:
            return &cannoneer;

        case EnemyType::Sniper:
            return &sniper;

        default:
            return nullptr;
        }
    }

    // Body animation is independent of weapon firing.
    inline TEXTURE_ASSET_ID frame(
        const Enemy& enemy, const Motion& motion)
    {
        if (enemy.type == EnemyType::Shielder) {

            if (!isMoving(motion))
                return TEXTURE_ASSET_ID::CLASSIC_SHIELDER_IDLE;

            return static_cast<TEXTURE_ASSET_ID>(
                static_cast<int>(
                    TEXTURE_ASSET_ID::CLASSIC_SHIELDER_WALK_01
                    ) + std::clamp(enemy.run_frame, 0, 7)
                );
        }

        if (const RangedArt* art = rangedArt(enemy.type)) {

            return static_cast<TEXTURE_ASSET_ID>(
                static_cast<int>(art->body_idle) +
                bodyIndex(enemy, motion)
                );
        }

        return TEXTURE_ASSET_ID::TEXTURE_COUNT;
    }

    struct WeaponPose {
        TEXTURE_ASSET_ID texture = TEXTURE_ASSET_ID::TEXTURE_COUNT;
        vec2 center = { 0.f, 0.f };
        vec2 size = { 0.f, 0.f };
        vec2 muzzle = { 0.f, 0.f };
        vec2 direction = { 1.f, 0.f };
        float angle = 0.f;
    };

    inline vec2 rotate(vec2 offset, float angle)
    {
        const float c = std::cos(angle);
        const float s = std::sin(angle);

        return {
            c * offset.x - s * offset.y,
            s * offset.x + c * offset.y
        };
    }

    // Shared by rendering and projectile creation.
    inline WeaponPose weaponPose(
        const Enemy& enemy,
        const Motion& motion,
        vec2 target,
        float firing_ms)
    {
        const RangedArt* art = rangedArt(enemy.type);

        if (!art)
            return {};

        // Idle, firing and recovery artwork.
        const int weapon_frame =
            firing_ms > 80.f ? 1 :
            firing_ms > 0.f ? 2 : 0;

        // Keep the weapon attached to the wrist of the current body frame.
        const vec2 body_size = drawSize(motion, enemy.type);

        vec2 hand_offset =
            (art->hand_mounts[bodyIndex(enemy, motion)] -
                vec2(128.f)) * body_size / 256.f;

        hand_offset.x *= facing(motion, target);

        const vec2 mount = motion.position + hand_offset;

        const vec2 aim = target - mount;
        const float distance = glm::length(aim);

        // Flip the weapon vertically when pointing left,
        // just like the player's blaster.
        const float flip = aim.x < 0.f ? -1.f : 1.f;
        const float scale = art->weapon_width / 256.f;

        const vec2 wrist_px = { 34.f, 84.f };

        vec2 muzzle_offset =
            (art->muzzle_points[weapon_frame] - wrist_px) * scale;

        muzzle_offset.y *= flip;

        float angle = distance > 0.0001f
            ? std::atan2(aim.y, aim.x)
            : motion.angle;

        // Correct the angle for the barrel's offset from the wrist.
        // This makes the projectile follow the visible barrel axis.
        if (distance > glm::length(muzzle_offset)) {
            angle -= std::asin(std::clamp(
                muzzle_offset.y / distance, -1.f, 1.f
            ));
        }

        const vec2 center_offset = {
            (128.f - wrist_px.x) * scale,
            (64.f - wrist_px.y) * scale * flip
        };

        WeaponPose pose;

        pose.texture = static_cast<TEXTURE_ASSET_ID>(
            static_cast<int>(art->weapon_idle) + weapon_frame
            );

        pose.center = mount + rotate(center_offset, angle);

        pose.size = {
            art->weapon_width,
            art->weapon_width * 0.5f * flip
        };

        pose.muzzle = mount + rotate(muzzle_offset, angle);
        pose.direction = { std::cos(angle), std::sin(angle) };
        pose.angle = angle;

        return pose;
    }
}