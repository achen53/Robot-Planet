#include "damage_system.hpp"
#include "ability_system.hpp"
#include "ai_system.hpp"
#include "tiny_ecs_registry.hpp"
#include <optional>

#include <algorithm>

bool is_damage_invulnerable(Entity target)
{
    if (registry.bossBehaviours.has(target)) {
        const auto attack = static_cast<AttackType>(registry.enemies.get(target).current_attack_state);
        return registry.bossBehaviours.get(target).is_invulnerable(attack);
    }

    if (!registry.enemies.has(target) || registry.enemies.get(target).type != EnemyType::BossPillar)
        return false;

    for (Entity boss : registry.bossBehaviours.entities) {
        if (static_cast<AttackType>(registry.enemies.get(boss).current_attack_state) != AttackType::Overload)
            continue;

        for (const auto& pillar : registry.bossBehaviours.get(boss).pillars)
            if (pillar && *pillar == target)
                return true;
    }
    return false;
}

// Apply damage only to entities that have HP.
// Ignore invalid damage that are already at 0 HP.
// NOTE: collision detection, invincibility, and death behaviour are handled separately.IMPORTANT!
void apply_damage(Entity target, float amount, std::optional<Entity> attacker)
{
    if (amount <= 0.f || !registry.healths.has(target))
        return;

    if (is_damage_invulnerable(target))
        return;

    Health& health = registry.healths.get(target);

    if (health.current_hp <= 0.f)
        return;

    if (registry.players.has(target) && registry.stats.has(target))
        health.regen_suppression_remaining_ms = registry.stats.get(target).regen_combat_duration * 1000.f;

    const float hp_before = health.current_hp;

    float reflected_damage = 0.f;

    // Shield absorbs incoming damage before the player's health.
    // Any damage that exceeds the remaining shield will affect HP.
    if (registry.players.has(target) && registry.shieldAbilities.has(target)) {
        ShieldAbility& ability = registry.shieldAbilities.get(target);

        if (ability.shield_hp > 0.f) {
            // Absorb only as much damage as the shield currently has.
            float absorbed = std::min(amount, ability.shield_hp);

            ability.shield_hp -= absorbed;
            amount -= absorbed;
            reflected_damage = absorbed * ability.reflection_ratio;
        }
    }

    // Apply any remaining damage to the target's actual health.
    // If the shield absorbed everything, health stays unchanged.
    if (amount > 0.f) {
        health.current_hp = std::max(0.f, health.current_hp - amount);
        if (health.current_hp <= 0.f && registry.bossBehaviours.has(target)) {
            health.current_hp = 1.f;
            registry.enemies.get(target).current_attack_state = static_cast<std::size_t>(AttackType::Overload);
        }
    }

    // Lifesteal uses actual enemy HP removed, so overkill gives no extra healing.
    // Only the living player can receive the healing.
    const float hp_damage = hp_before - health.current_hp;

    // Taking damage from any source makes the enemy aware of the player for a while, and alerts the
    // boids around it.
    // Only enemies within alert_max_distance_screens screens of the player do, as in the spawn system.
    constexpr float alert_max_distance_screens = 0.4f;
    if (hp_damage > 0.f && registry.enemies.has(target) && registry.motions.has(target) &&
        !registry.players.entities.empty() && registry.motions.has(registry.players.entities.front())) {
        const vec2 distance = glm::abs(registry.motions.get(target).position -
            registry.motions.get(registry.players.entities.front()).position);
        if (distance.x <= alert_max_distance_screens * window_width_px &&
            distance.y <= alert_max_distance_screens * window_height_px) {
            AISystem::notifyAwareOfPlayer(target);
        }
        else {
            // Hit from too far away: the enemy doesn't know where from, so it shows a '?' (unless it
            // is already aware of the player).
            Enemy& enemy = registry.enemies.get(target);
            if (enemy.has_player_vision_ms <= 0.f) {
                enemy.alert_icon = AlertIcon::Question;
                enemy.alert_icon_ms = Enemy::alert_icon_duration_ms;
            }
        }
    }

    if (hp_damage > 0.f &&
        registry.enemies.has(target) &&
        attacker.has_value() &&
        !(*attacker == target) &&
        registry.players.has(*attacker) &&
        registry.healths.has(*attacker) &&
        registry.stats.has(*attacker) &&
        registry.rageAbilities.has(*attacker) &&
        !registry.deathTimers.has(*attacker)) {

        Health& attacker_health = registry.healths.get(*attacker);
        const Stats& attacker_stats = registry.stats.get(*attacker);
        const RageAbility& rage = registry.rageAbilities.get(*attacker);

        if (attacker_health.current_hp > 0.f &&
            rage.effect_remaining_ms > 0.f &&
            rage.upgrade == AbilityUpgrade::RageLastStand) {

            attacker_health.current_hp = std::min(
                attacker_stats.max_health,
                attacker_health.current_hp + hp_damage * rage.lifesteal_ratio
            );
        }
    }

    // Start the hit flash, or restart the timer if the entity is hit again.
    // Use the same effect for players and enemies.
    if (registry.hitFlashes.has(target)) {
        registry.hitFlashes.get(target).counter_ms = 200.f;
    }
    else {
        registry.hitFlashes.emplace(target);
    }

    // Return only the damage absorbed by shield, to the enemy that caused it.
    if (reflected_damage > 0.f && attacker.has_value() &&
        !(*attacker == target) && registry.enemies.has(*attacker)) {
        apply_damage(*attacker, reflected_damage);
    }

    // Highlight enemy HP in Stage 4 after a successful hit.
    if (!registry.screenStates.components.empty()) {
        ScreenState& screen = registry.screenStates.components[0];

        if (screen.tutorial_stage == TutorialStage::Stage4 &&
            registry.enemies.has(target)) {
            registry.enemies.get(target).tutorial_hp_highlight_ms = 1500.f;
            screen.tutorial_enemy_health_highlight_ms = 1500.f;
        }
    }
}
// Count down all active hit flashes.
// Remove expired effects so the renderer uses the original colour again.
void update_hit_flashes(float elapsed_ms)
{
    for (int i = (int)registry.hitFlashes.entities.size() - 1; i >= 0; --i) { // Loop backwards since removing a component change the container's order.
        Entity entity = registry.hitFlashes.entities[i];
        HitFlash& flash = registry.hitFlashes.get(entity);

        flash.counter_ms -= elapsed_ms;

        if (flash.counter_ms <= 0.f) {
            registry.hitFlashes.remove(entity);
        }
    }
}
