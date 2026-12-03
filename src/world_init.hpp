#pragma once

#include "common.hpp"
#include "components.hpp"
#include "tiny_ecs.hpp"

// Robot Planet player with its starting stats and full health: rectangle placeholder for M1 TODO.
Entity createPlayer(vec2 pos);

// Create a wall with optional artwork.
// Use the regular wall block when no specific texture is given.
Entity createWall(
    vec2 position,
    vec2 size,
    TEXTURE_ASSET_ID wall_texture = TEXTURE_ASSET_ID::WALL_BLOCK
);

// Create a visual floor using a repeating texture.
// Floors have no collision, so the player can walk over them.
Entity createTiledFloor(vec2 position, vec2 size, TEXTURE_ASSET_ID texture);

// Draw boundary artwork separately from the existing wall collisions.
Entity createBoundaryVisual(vec2 position, vec2 size, TEXTURE_ASSET_ID texture);

// A one-use reward pickup. Ordinary map pickups default to stat upgrades.
Entity createUpgradeDrop(vec2 position,
    UpgradeDropType type = UpgradeDropType::Stat);

// A weapon on the ground that the player can swap for their own with E.
// It has no collider: the swap is a distance check, not a collision.
Entity createWeaponPickup(vec2 position, WeaponType type);

// Draw a structure using its assigned sprite.
Entity createStructure1Sprite(vec2 position, vec2 size, TEXTURE_ASSET_ID texture);

// a non-solid block that teleports the player when interacted with
Entity createTeleportBlock(vec2 position, vec2 size, vec2 destination, AreaType destination_area, bool enabled = true);

// projectile
Entity createProjectile(ProjectileOwner owner, vec2 pos, vec2 velocity, float damage, float size);

Entity createShockwave(vec2 origin, const ShockwaveEffect& effect = {},
    std::optional<Entity> caster = std::nullopt);

Entity createFireZone(vec2 origin, float radius);

Entity createGuidedMissile(vec2 position, Entity target, float speed, float damage, float size, float lifetime_ms);
