#include "weapon_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "world_init.hpp"
#include "player_weapon_art.hpp"
#include "classic_enemy_art.hpp"
#include "food_enemy_art.hpp"
#include "visual_theme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

WeaponSystem weapon_system;

namespace {
    constexpr float weapon_swap_cooldown_ms = 1000.f;
    // ---- Weapon stats: shared by any shooter ----

    constexpr WeaponInfo makeGun()
    {
        WeaponInfo info;
        info.name = "GUN";
        info.color = { 0.85f, 0.85f, 0.85f };
        return info;
    }

    // Fast fire, weak bullets that wander a little.
    constexpr WeaponInfo makeMachineGun()
    {
        WeaponInfo info;
        info.fire_rate = 2.f;
        info.bullet_speed = 1.1f;
        info.bullet_damage = 0.6f;
        info.bullet_size = 0.9f;
        info.inaccuracy = 0.2f;
        info.name = "MACHINE GUN";
        info.color = { 1.f, 0.8f, 0.2f };
        return info;
    }

    // A fan of weak pellets that spread out as they fly.
    constexpr WeaponInfo makeShotgun()
    {
        WeaponInfo info;
        info.fire_rate = 0.55f;
        info.bullet_speed = 0.9f;
        info.bullet_damage = 0.4f; // Per pellet
        info.bullet_size = 0.8f;
        info.projectile_count = 6;
        info.spread_angle = 0.3f;
        info.speed_jitter = 0.2f;
        info.max_bullet_hits = 0.9f; // Less pierce
        info.recoil = 100.f; // One kick per shot, not per pellet
        info.name = "SHOTGUN";
        info.color = { 1.f, 0.45f, 0.2f };
        return info;
    }

    // Slow fire, one fast piercing bullet.
    constexpr WeaponInfo makeSniper()
    {
        WeaponInfo info;
        info.fire_rate = 0.6f;
        info.bullet_speed = 2.f;
        info.bullet_damage = 2.f;
        info.bullet_size = 1.f;
        info.max_bullet_hits = 2.f;
        info.recoil = 100.f;
        info.name = "SNIPER";
        info.color = { 0.3f, 0.8f, 1.f };
        return info;
    }

    // Slow fire, one slow, large piercing bullet.
    constexpr WeaponInfo makeCannon()
    {
        WeaponInfo info;
        info.fire_rate = 0.35f;
        info.player_fire_rate_bonus = 0.025f;
        info.bullet_speed = 0.8f;
        info.bullet_damage = 3.5f;
        info.bullet_size = 3.f;
        info.max_bullet_hits = 1.5f;
        info.recoil = 190.f;
        info.name = "CANNON";
        info.color = { 0.8f, 0.3f, 0.9f };
        return info;
    }

    // Seven weak bullets in a wide, even fan with no random scatter.
    constexpr WeaponInfo makeSprayer()
    {
        WeaponInfo info;
        info.fire_rate = 0.5f;
        info.player_fire_rate_bonus = 0.02f;
        info.bullet_speed = 0.7f;
        info.bullet_damage = 0.4f;
        info.bullet_size = 1.f;
        info.projectile_count = 7;
        info.spread_angle = 1.3f;
        info.recoil = 100.f;
        info.name = "SPRAYER";
        info.color = { 0.3f, 0.9f, 0.5f };
        return info;
    }

    // Indexed by WeaponType. Keep in the same order as the enum.
    constexpr std::array<WeaponInfo, (size_t)WeaponType::COUNT> WEAPON_INFO = {{
        makeGun(),        // WeaponType::Gun
        makeMachineGun(), // WeaponType::MachineGun
        makeShotgun(),    // WeaponType::Shotgun
        makeSniper(),     // WeaponType::Sniper
        makeCannon(),     // WeaponType::Cannon
        makeSprayer(),    // WeaponType::Sprayer
    }};

    // ---- Weapon animation: depends on the shooter's sprite ----

    constexpr WeaponAnimationInfo makeDefaultAnimation()
    {
        // Spawn at the edge of the body with no fire animation.
        WeaponAnimationInfo info;
        return info;
    }

    constexpr WeaponAnimationInfo makePlayerBlasterAnimation()
    {
        WeaponAnimationInfo info;
        info.muzzle = MuzzleType::PlayerBlaster;
        // 35 ms flash + 45 ms recoil + 40 ms burst + 75 ms recovery.
        info.fire_anim_ms = 195.f;
        return info;
    }

    // Original M4 ranged robot cannon animation.
    constexpr WeaponAnimationInfo makeRangedEnemyCannonAnimation()
    {
        WeaponAnimationInfo info;
        info.muzzle = MuzzleType::ForwardOffset;

        // The original cannon points right before rotation.
        // Its muzzle sits at x = 223.36 on the 256-pixel sprite canvas.
        info.muzzle_forward_offset =
            (223.3555556f / 256.f - 0.5f) *
            CLASSIC_RANGED_DRAW_SCALE;

        // Restore the original 160 ms recoil and recovery sequence.
        info.fire_anim_ms = 160.f;
        info.fire_texture = TEXTURE_ASSET_ID::CLASSIC_RANGED_RECOIL;

        return info;
    }

    constexpr WeaponAnimationInfo makeSodaEnemyAnimation()
    {
        WeaponAnimationInfo info;
        info.muzzle = MuzzleType::RotatingSprite;

        info.muzzle_sprite_offset = {
            1050.f / 2600.f,
            -584.f / 2600.f
        };

        // Use the shorter-straw pose immediately after a successful shot.
        info.fire_anim_ms = 160.f;
        info.fire_texture = TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_02;

        return info;
    }

    // Keep animation profiles in exactly the same order as the enum.
    constexpr std::array<WeaponAnimationInfo,
        (size_t)WeaponAnimationProfile::COUNT> WEAPON_ANIMATION_INFO = { {
        makeDefaultAnimation(),            // Default
        makePlayerBlasterAnimation(),      // PlayerBlaster
        makeSodaEnemyAnimation(),          // RangedEnemySoda
        makeRangedEnemyCannonAnimation(),  // RangedEnemyCannon
    } };
}

const WeaponInfo& WeaponSystem::getInfo(WeaponType type)
{
    return WEAPON_INFO[(size_t)type];
}

const WeaponAnimationInfo& WeaponSystem::getAnimationInfo(
    WeaponAnimationProfile profile)
{
    return WEAPON_ANIMATION_INFO[(size_t)profile];
}

std::optional<Entity> WeaponSystem::findPickupNear(vec2 position) const
{
    std::optional<Entity> nearest;
    float nearest_distance = PICKUP_RANGE;

    for (Entity pickup : registry.weaponPickups.entities) {
        if (!registry.motions.has(pickup))
            continue;

        const float distance =
            glm::length(registry.motions.get(pickup).position - position);
        if (distance <= nearest_distance) {
            nearest_distance = distance;
            nearest = pickup;
        }
    }

    return nearest;
}

Weapon* WeaponSystem::getActiveWeapon(Entity shooter) const
{
    if (registry.weaponInventories.has(shooter)) {
        const WeaponInventory& inventory = registry.weaponInventories.get(shooter);
        if (inventory.active < inventory.slots.size())
            return &registry.weapons.get(inventory.slots[inventory.active]);
        return nullptr;
    }
    return registry.weapons.has(shooter) ? &registry.weapons.get(shooter) : nullptr;
}

bool WeaponSystem::addWeapon(Entity owner, WeaponType type,
    WeaponAnimationProfile animation) const
{
    if (!registry.weaponInventories.has(owner))
        registry.weaponInventories.emplace(owner);
    WeaponInventory& inventory = registry.weaponInventories.get(owner);
    if (inventory.slots.size() >= WeaponInventory::MAX_WEAPONS)
        return false;

    Entity weapon_entity;
    Weapon& weapon = registry.weapons.emplace(weapon_entity);
    weapon.type = type;
    weapon.animation = animation;

    inventory.slots.push_back(weapon_entity);
    return true;
}

void WeaponSystem::cycleWeapon(Entity owner) const
{
    if (!registry.weaponInventories.has(owner))
        return;

    WeaponInventory& inventory =
        registry.weaponInventories.get(owner);

    if (inventory.slots.size() < 2 || inventory.swap_cooldown_ms > 0.f)
        return;

    // Switch to the next carried weapon.
    inventory.active =
        (inventory.active + 1) % inventory.slots.size();
    inventory.swap_cooldown_ms = weapon_swap_cooldown_ms;

    // Prevent the new weapon from inheriting the previous
    // weapon's visual firing and recoil animation.
    if (registry.players.has(owner)) {
        registry.players.get(owner).blaster_fire_timer_ms = 0.f;
    }
}
bool WeaponSystem::trySwapPickup(Entity player) const
{
    if (!registry.motions.has(player) || !registry.weaponInventories.has(player))
        return false;

    WeaponInventory& inventory = registry.weaponInventories.get(player);

    const std::optional<Entity> pickup =
        findPickupNear(registry.motions.get(player).position);
    if (!pickup.has_value())
        return false;

    WeaponPickup& ground = registry.weaponPickups.get(*pickup);

    // Free slot: pick the weapon up and make it active.
    if (inventory.slots.size() < WeaponInventory::MAX_WEAPONS) {
        // Weapons the player picks up use the player's blaster sprite.
        addWeapon(player, ground.type, WeaponAnimationProfile::PlayerBlaster);
        inventory.active = inventory.slots.size() - 1;

        // Clear the previous weapon's firing animation.
        if (registry.players.has(player)) {
            registry.players.get(player).blaster_fire_timer_ms = 0.f;
        }

        registry.remove_all_components_of(*pickup);
        return true;
    }

    // Inventory full: exchange the active weapon with the pickup.
    Weapon* active = getActiveWeapon(player);
    if (active == nullptr)
        return false;
    std::swap(active->type, ground.type);

    // Prevent the newly equipped weapon from inheriting the previous weapon's unfinished firing animation.
    if (registry.players.has(player)) {
        registry.players.get(player).blaster_fire_timer_ms = 0.f;
    }

    // The pickup now shows the weapon the player put down.
    const std::array<float, 3>& color = getInfo(ground.type).color;
    registry.colors.get(*pickup) = vec3(color[0], color[1], color[2]);

    return true;
}

void WeaponSystem::step(float elapsed_ms)
{
    for (WeaponInventory& inventory : registry.weaponInventories.components) {
        inventory.swap_cooldown_ms = std::max(0.f, inventory.swap_cooldown_ms - elapsed_ms);
    }

    // No bullet during cooldown. The cooldown can go negative by up to one
    // frame: the time past the end of the cooldown is carried into the next
    // shot (see fire), so fast weapons keep their real fire rate instead of
    // being rounded up to whole frames. It can't go further negative, so
    // idle time never stores up extra shots.
    for (Weapon& weapon : registry.weapons.components) {
        weapon.cooldown_ms = std::max(weapon.cooldown_ms - elapsed_ms,
            -elapsed_ms);
    }
}

void WeaponSystem::aimSodaSprite(Motion& motion, vec2 target_world)
{
    const vec2 to_target = target_world - motion.position;
    const float distance = std::sqrt(
        to_target.x * to_target.x + to_target.y * to_target.y);

    if (distance <= 0.0001f)
        return;

    // Mirror the whole soda for left-facing aim.
    // Always start from absolute sizes so the sign cannot accumulate.
    motion.scale.x = std::abs(motion.scale.x) *
        (to_target.x < 0.f ? -1.f : 1.f);
    motion.scale.y = std::abs(motion.scale.y);

    const WeaponAnimationInfo& animation =
        getAnimationInfo(WeaponAnimationProfile::RangedEnemySoda);

    const vec2 local_muzzle = {
        animation.muzzle_sprite_offset[0] * motion.scale.x,
        animation.muzzle_sprite_offset[1] * motion.scale.y
    };

    // The straw points about 35.5 degrees upward in the supplied artwork.
    // Include the signed scale to handle left-facing and non-square sizes.
    const float source_angle = std::atan2(
        -0.712f * motion.scale.y, motion.scale.x);

    const vec2 source_direction = {
        std::cos(source_angle), std::sin(source_angle)
    };

    // The straw axis is offset from the sprite centre. Correct that offset
    // so a shot from its rotated tip travels along the straw toward the target.
    const float side_offset =
        source_direction.x * local_muzzle.y -
        source_direction.y * local_muzzle.x;

    const float muzzle_distance = std::sqrt(
        local_muzzle.x * local_muzzle.x +
        local_muzzle.y * local_muzzle.y);

    // An overlapping target may sit behind the tip. Avoid a sudden sideways turn.
    const float correction = distance > muzzle_distance
        ? std::asin(std::clamp(side_offset / distance, -1.f, 1.f))
        : 0.f;

    const float rotation =
        std::atan2(to_target.y, to_target.x) - correction - source_angle;

    motion.angle = std::atan2(std::sin(rotation), std::cos(rotation));
}

PlayerBlasterPose WeaponSystem::getPlayerBlasterPose(
    const Motion& player, vec2 mouse_world, TEXTURE_ASSET_ID frame)
{
    const float facing = std::cos(player.angle) < 0.f ? -1.f : 1.f;
    const vec2 body_center = player.position;

    const vec2 mount = body_center + vec2(
        facing * (165.f - 128.f) * 96.f / 256.f,
        (179.f - 128.f) * 96.f / 256.f
    );

    const vec2 aim = mouse_world - mount;
    const float angle = (aim.x * aim.x + aim.y * aim.y > 0.0001f)
        ? std::atan2(aim.y, aim.x) : player.angle;

    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const float vertical_flip = c < 0.f ? -1.f : 1.f;

    const float pixel_scale = 55.f / 320.f;

    // Recale the weapon.
    auto rotate_offset = [c, s](vec2 v) {
        return vec2(c * v.x - s * v.y,
            s * v.x + c * v.y);
        };

    // Use weapon-specific artwork dimensions and mounting coordinates.
    vec2 art_mount;
    vec2 art_muzzle;
    float art_width = 0.f;

    if (player_weapon_art::getLayout(
        frame, art_mount, art_muzzle, art_width)) {

        const float art_scale = art_width / 512.f;

        // Position the texture relative to the robot's existing hand mount.
        const vec2 art_center_offset = {
            (256.f - art_mount.x) * art_scale,
            (128.f - art_mount.y) * art_scale * vertical_flip
        };

        // Match the actual barrel position, including visual recoil.
        const vec2 art_muzzle_offset = {
            (art_muzzle.x - art_mount.x) * art_scale,
            (art_muzzle.y - art_mount.y) * art_scale * vertical_flip
        };

        return {
            mount + rotate_offset(art_center_offset),
            mount + rotate_offset(art_muzzle_offset),
            { art_width, art_width * 0.5f * vertical_flip },
            angle,
            2
        };
    }

    // The original Gun continues using its existing layout.
    const vec2 center_offset = {
        (160.f - 40.f) * pixel_scale,
        (80.f - 100.f) * pixel_scale * vertical_flip
    };

    // Estimated barrel positions from the pack's asset_metadata.json.
    vec2 muzzle_px = { 246.f, 100.f };

    switch (frame) {
    case TEXTURE_ASSET_ID::BLASTER_HOLD:
        muzzle_px = { 240.f, 102.5f };
        break;

    case TEXTURE_ASSET_ID::BLASTER_FIRE_01:
        muzzle_px = { 246.5f, 102.f };
        break;

    case TEXTURE_ASSET_ID::BLASTER_FIRE_02:
        muzzle_px = { 256.5f, 100.f };
        break;

    case TEXTURE_ASSET_ID::BLASTER_FIRE_03:
        muzzle_px = { 241.5f, 95.5f };
        break;

    case TEXTURE_ASSET_ID::BLASTER_RECOVER:
        muzzle_px = { 243.5f, 104.f };
        break;

    default:
        break;
    }

    const vec2 muzzle_offset = {
        (muzzle_px.x - 40.f) * pixel_scale,
        (muzzle_px.y - 100.f) * pixel_scale * vertical_flip
    };

    return {
        mount + rotate_offset(center_offset),
        mount + rotate_offset(muzzle_offset),
        { 55.f, 27.5f * vertical_flip },
        angle,
        2 // Keep the weapon in front of the robot.
    };
}

vec2 WeaponSystem::getMuzzlePosition(
    const Motion& motion,
    const WeaponAnimationInfo& animation,
    vec2 target_offset,
    vec2& direction,
    WeaponType type)
{
    switch (animation.muzzle) {
    case MuzzleType::PlayerBlaster: {

        // Spawn from the equipped weapon's first firing frame.
        const TEXTURE_ASSET_ID firing_frame =
            player_weapon_art::frame(type, 195.f);

        const PlayerBlasterPose pose = getPlayerBlasterPose(
            motion,
            motion.position + target_offset,
            firing_frame
        );

        // Fire in the same direction the visible blaster points.
        direction = { std::cos(pose.angle), std::sin(pose.angle) };
        return pose.muzzle;
    }
    case MuzzleType::RotatingSprite: {
        // Match the exact transform used by the sprite and its body collider.
        const vec2 local_muzzle = {
            animation.muzzle_sprite_offset[0] * motion.scale.x,
            animation.muzzle_sprite_offset[1] * motion.scale.y
        };

        const float c = std::cos(motion.angle);
        const float s = std::sin(motion.angle);

        const vec2 muzzle = motion.position + vec2(
            c * local_muzzle.x - s * local_muzzle.y,
            s * local_muzzle.x + c * local_muzzle.y
        );

        // Aim from the rotated straw opening toward the actual target.
        const vec2 to_target = motion.position + target_offset - muzzle;
        const float distance = std::sqrt(
            to_target.x * to_target.x + to_target.y * to_target.y);

        if (distance > 0.0001f)
            direction = to_target / distance;

        return muzzle;
    }
    case MuzzleType::ForwardOffset:
        // Fire along the way the shooter faces.
        direction = { std::cos(motion.angle), std::sin(motion.angle) };
        return motion.position +
            direction * animation.muzzle_forward_offset * motion.scale.x;

    case MuzzleType::BodyEdge:
    default: {
        const float shooter_radius = 0.5f * std::sqrt(
            motion.scale.x * motion.scale.x +
            motion.scale.y * motion.scale.y
        );
        return motion.position + direction * shooter_radius;
    }
    }
}

void WeaponSystem::playFireAnimation(Entity shooter,
    const WeaponAnimationInfo& animation)
{
    if (registry.players.has(shooter)) {

        if (animation.fire_anim_ms > 0.f)
            registry.players.get(shooter).blaster_fire_timer_ms =
            animation.fire_anim_ms;
    }
    else if (registry.enemies.has(shooter)) {

        Enemy& enemy = registry.enemies.get(shooter);

        // The Donut uses its own six-frame fork recoil animation.
        if (visual_theme::isFoodPlanet() &&
            enemy.type == EnemyType::Sprayer) {

            enemy.fire_timer_ms =
                food_enemy_art::sprayer_fire_duration_ms;

            // Do not replace its body with the Soda firing texture.
            return;
        }

        // The Fry Cannoneer starts its own dual-end recoil animation when its projectile muzzle is calculated.
        if (visual_theme::isFoodPlanet() &&
            enemy.type == EnemyType::Cannoneer) {
            return;
        }

        if (animation.fire_anim_ms > 0.f)
            enemy.fire_timer_ms = animation.fire_anim_ms;

        // Sushi Sniper animates its forearm independently.
        const bool food_sniper =
            visual_theme::isFoodPlanet() &&
            enemy.type == EnemyType::Sniper;

        if (!food_sniper &&
            animation.fire_texture != TEXTURE_ASSET_ID::TEXTURE_COUNT &&
            registry.renderRequests.has(shooter)) {

            registry.renderRequests.get(shooter).used_texture =
                animation.fire_texture;
        }
    }
}

bool WeaponSystem::fire(Entity shooter, vec2 direction)
{
    // check if shooter has weapon and motion
    Weapon* active_weapon = getActiveWeapon(shooter);
    if (active_weapon == nullptr || !registry.motions.has(shooter) ||
        !registry.stats.has(shooter))
        return false;

    Weapon& weapon = *active_weapon;
    const WeaponInfo& info = getInfo(weapon.type);
    const WeaponAnimationInfo& animation = getAnimationInfo(weapon.animation);
    const Stats& stats = registry.stats.get(shooter);

    const bool is_player = registry.players.has(shooter);
    const float fire_rate = stats.fire_rate * (info.fire_rate + (is_player ? info.player_fire_rate_bonus : 0.f));

    const float bullet_speed = stats.bullet_speed * info.bullet_speed;

    // Calculate the shield bonus when firing, so losing shield reduces
    // the damage of later shots without changing the player's base stats.
    float attack_damage = stats.damage;
    if (is_player && registry.shieldAbilities.has(shooter)) {
        const ShieldAbility& shield = registry.shieldAbilities.get(shooter);
        const Player& player = registry.players.get(shooter);
        const float half_shield_cap = shield.capacity(player, stats.max_health) * 0.5f;
        const float bonus_multiplier = shield.shield_hp > half_shield_cap ? 2.f : 1.f;
        attack_damage += shield.shield_hp * shield.attack_damage_per_shield * bonus_multiplier;
    }

    const float bullet_damage = attack_damage * info.bullet_damage;

    const float bullet_size = stats.bullet_size * info.bullet_size;

    // Enemies each projectile hits before disappearing, rounded down and at
    // least 1. A negative max_bullet_hits (stat or weapon) means it hits every enemy.
    int hits_remaining = -1;
    if (stats.max_bullet_hits >= 0.f && info.max_bullet_hits >= 0.f) {
        hits_remaining = std::max(1, static_cast<int>(
            std::floor(stats.max_bullet_hits * info.max_bullet_hits)));
    }

    // No shooting during cooldown
    if (weapon.cooldown_ms > 0.f || fire_rate <= 0.f ||
        bullet_speed <= 0.f || bullet_size <= 0.f ||
        info.projectile_count <= 0)
        return false;

    // shooting direction
    const float length = std::sqrt(direction.x * direction.x +
                                   direction.y * direction.y);

    if (length < 0.0001f)
        return false;

    const Motion& motion = registry.motions.get(shooter);
    const vec2 target_offset = direction;
    direction /= length;

    vec2 spawn_pos = getMuzzlePosition(
        motion,
        animation,
        target_offset,
        direction,
        weapon.type
    );

    // Match projectile spawning to each enemy's visible muzzle.
    if (registry.enemies.has(shooter)) {

        Enemy& enemy = registry.enemies.get(shooter);
        const vec2 target = motion.position + target_offset;

        if (!visual_theme::isFoodPlanet()) {

            if (classic_enemy_art::isRangedVariant(enemy.type)) {

                // Use the first firing frame for projectile creation.
                const auto pose = classic_enemy_art::weaponPose(
                    enemy,
                    motion,
                    target,
                    animation.fire_anim_ms
                );

                spawn_pos = pose.muzzle;
                direction = pose.direction;
            }
        }
        else if (enemy.type == EnemyType::Cannoneer) {

            Motion& cannoneer_motion =
                registry.motions.get(shooter);

            // Select and lock the firing end for this shot.
            spawn_pos = food_enemy_art::startCannoneerFire(
                enemy,
                cannoneer_motion,
                target
            );

            // Fire along the same direction as the rotated barrel.
            direction = target_offset / length;

            // Display the first recoil frame immediately.
            if (registry.renderRequests.has(shooter)) {

                registry.renderRequests.get(shooter).used_texture =
                    food_enemy_art::cannoneerFrame(
                        enemy,
                        cannoneer_motion
                    );
            }
        }
        else if (food_enemy_art::isRangedVariant(enemy.type)) {

            const auto pose = food_enemy_art::weaponPose(
                enemy,
                motion,
                target,
                animation.fire_anim_ms
            );

            spawn_pos = pose.muzzle;
            direction = pose.direction;
        }
    }

    // Use the three visible fork prongs for Food Planet's Donut Sprayer.
    std::array<vec2, 3> fork_muzzles{};
    bool use_fork_muzzles = false;

    if (visual_theme::isFoodPlanet() &&
        registry.enemies.has(shooter) &&
        registry.enemies.get(shooter).type == EnemyType::Sprayer) {

        const Enemy& enemy = registry.enemies.get(shooter);

        const vec2 target = motion.position + target_offset;

        // Match the first firing frame displayed after a successful shot.
        const auto pose = food_enemy_art::sprayerForkPose(
            enemy,
            motion,
            target,
            food_enemy_art::sprayer_fire_duration_ms
        );

        fork_muzzles = pose.muzzles;
        use_fork_muzzles = true;

        // Center the existing spread around the fork's aiming direction.
        spawn_pos = fork_muzzles[1];
        direction = pose.direction;
    }

    const ProjectileOwner owner = is_player
        ? ProjectileOwner::Player : ProjectileOwner::Enemy;

    // Spread projectiles evenly across spread_angle, centred on the aim.
    const float base_angle = std::atan2(direction.y, direction.x);
    const int count = info.projectile_count;

    static std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> random_unit(-1.f, 1.f);

    for (int i = 0; i < count; ++i) {
        const float offset = count > 1
            ? -0.5f * info.spread_angle + info.spread_angle * i / (count - 1)
            : 0.f;

        // Each projectile gets its own random angle and speed.
        const float angle = base_angle + offset +
            random_unit(rng) * info.inaccuracy;
        const float speed = bullet_speed *
            (1.f + random_unit(rng) * info.speed_jitter);
        const vec2 shot_dir = { std::cos(angle), std::sin(angle) };

        // Preserve the existing projectile count and spread.
        vec2 projectile_spawn = spawn_pos;

        if (use_fork_muzzles) {

            const int prong = count > 1
                ? static_cast<int>(
                    std::round(2.f * i / (count - 1))
                    )
                : 1;

            projectile_spawn = fork_muzzles[prong];
        }

        Entity bullet = createProjectile(
            owner,
            projectile_spawn,
            shot_dir * speed,
            bullet_damage,
            bullet_size
        );

        // Reflection needs the enemy that fired the shot, not just the enemy team.
        Projectile& projectile = registry.projectiles.get(bullet);
        projectile.shooter = shooter;
        projectile.hits_remaining = hits_remaining;
    }

    // Push the shooter back, opposite the aim. Once per shot, not per pellet.
    if (info.recoil > 0.f && registry.knockbacks.has(shooter))
        registry.knockbacks.get(shooter).velocity -= direction * info.recoil;

    // Start the animation only after a real projectile has been created.
    playFireAnimation(shooter, animation);

    // Start the cooldown for the next shot. Adding to the current value keeps
    // the time already past the last cooldown (up to one frame, see step).
    weapon.cooldown_ms += 1000.f / fire_rate;

    return true;
}
