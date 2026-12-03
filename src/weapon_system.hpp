#pragma once

#include <array>
#include <optional>

#include "common.hpp"
#include "tiny_ecs.hpp"
#include "components.hpp"

// Where a weapon's projectiles spawn and which way they fly.
enum class MuzzleType
{
    PlayerBlaster, // Spawn at the visible blaster's barrel, fire along its angle.
    ForwardOffset, // Spawn a fixed distance ahead along the shooter's facing angle.
    RotatingSprite, // Spawn at a sprite tip using its signed scale and rotation.
    BodyEdge       // Spawn at the edge of the shooter's body, fire toward the target.
};

// Shared stats for one weapon type. Any shooter can use any weapon.
// Stat values are multipliers on the shooter's Stats component.
struct WeaponInfo
{
    float fire_rate = 1.f;
    float player_fire_rate_bonus = 0.f; // added to the weapon multiplier for the player
    float bullet_speed = 1.f;
    float bullet_damage = 1.f;
    float bullet_size = 1.f;
    float max_bullet_hits = 1.f;

    // Projectiles per shot, spread evenly across spread_angle (radians).
    int projectile_count = 1;
    float spread_angle = 0.f;

    // Random deviation added to each projectile's angle, up to this many
    // radians either way (for example 0.08 is about 4.5 degrees).
    float inaccuracy = 0.f;

    // Random change to each projectile's speed, as a fraction either way
    // (0.1 = from 90% to 110%). Spreads a cluster of projectiles out as it flies.
    float speed_jitter = 0.f;

    // Speed (units per second) the shooter is pushed back, opposite the aim,
    // each shot. Needs the shooter to have a Knockback. The distance slid is
    // about recoil / the Knockback's drag.
    float recoil = 0.f;

    // How the weapon is shown: its name (menu font letters only, for the
    // floor label and HUD) and the colour of its pickup on the ground.
    const char* name = "WEAPON";
    std::array<float, 3> color = { 1.f, 1.f, 1.f };
};

// How a shooter's sprite fires: where the muzzle is and what animation plays.
// Chosen per shooter, independent of which weapon it holds.
struct WeaponAnimationInfo
{
    MuzzleType muzzle = MuzzleType::BodyEdge;
    // ForwardOffset only: distance ahead of the centre, as a fraction of motion.scale.x.
    float muzzle_forward_offset = 0.f;

    // RotatingSprite only: source-art offset as fractions of the drawing size.
    // Apply the same signed scale and rotation as the shooter's artwork.
    std::array<float, 2> muzzle_sprite_offset = { 0.f, 0.f };

    // Length of the shooter's fire animation in ms (0 = none).
    float fire_anim_ms = 0.f;
    // Enemy texture to show when firing (TEXTURE_COUNT = leave unchanged).
    TEXTURE_ASSET_ID fire_texture = TEXTURE_ASSET_ID::TEXTURE_COUNT;
};

// The position and rotation needed to draw the blaster.
// The muzzle position is also used when creating bullets.
struct PlayerBlasterPose {
    vec2 center;
    vec2 muzzle;
    vec2 scale;
    float angle;
    int layer;
};

// Owns weapon stats, firing and cooldowns.
// Use the global instance weapon_system, similar to registry.
class WeaponSystem
{
public:
    // Count down firing and inventory swap cooldowns.
    void step(float elapsed_ms);

    // Return true if the shot succeeds,
    //        false if it fails e.g. during cooldown
    bool fire(Entity shooter, vec2 direction);

    // The weapon a shooter is currently using: the active weapon in its
    // WeaponInventory, or the Weapon on the shooter itself (enemies).
    // Returns nullptr if it has none.
    Weapon* getActiveWeapon(Entity shooter) const;

    // Create a weapon entity and put it in the owner's inventory (created if
    // missing). Returns false if the inventory is full.
    bool addWeapon(Entity owner, WeaponType type,
        WeaponAnimationProfile animation = WeaponAnimationProfile::Default) const;

    // Make the next weapon in the inventory active, wrapping around.
    // Does nothing if the owner carries fewer than two weapons or is on swap cooldown.
    void cycleWeapon(Entity owner) const;

    // Shared stats for a weapon type.
    static const WeaponInfo& getInfo(WeaponType type);

    // How close (in world units) the player must be to swap with a pickup.
    static constexpr float PICKUP_RANGE = 90.f;

    // The nearest weapon on the ground within PICKUP_RANGE of the position.
    std::optional<Entity> findPickupNear(vec2 position) const;

    // Use the nearest pickup in range. If the inventory has a free slot the
    // weapon is added (and becomes active) and the pickup is removed.
    // Otherwise the active weapon is swapped with the pickup, which takes the
    // old weapon.
    // Returns false if no swap happens.
    bool trySwapPickup(Entity player) const;

    // Muzzle and fire animation for a shooter's sprite.
    static const WeaponAnimationInfo& getAnimationInfo(
        WeaponAnimationProfile profile);

    // Store the soda's drawing angle and facing in Motion, so its sprite,
    // body collider and muzzle all use the same transform.
    static void aimSodaSprite(Motion& motion, vec2 target_world);

    static PlayerBlasterPose getPlayerBlasterPose(
        const Motion& player_motion,
        vec2 mouse_world,
        TEXTURE_ASSET_ID frame = TEXTURE_ASSET_ID::BLASTER_IDLE);

private:
    // Calculate the muzzle using the equipped weapon and shooter profile.
    static vec2 getMuzzlePosition(
        const Motion& motion,
        const WeaponAnimationInfo& animation,
        vec2 target_offset,
        vec2& direction,
        WeaponType type
    );

    // Start the shooter's fire animation after a successful shot.
    static void playFireAnimation(Entity shooter,
        const WeaponAnimationInfo& animation);
};

extern WeaponSystem weapon_system;
