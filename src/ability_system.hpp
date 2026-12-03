#pragma once

#include "common.hpp"
#include "components.hpp"
#include <array>
#include <vector>

class RenderSystem;
vec2 cursor_world_position(GLFWwindow* window, const RenderSystem& renderer);

// Short descriptions shared by the three upgrade cards.
struct AbilityUpgradeInfo
{
    const char* title;
    std::array<const char*, 10> lines;
};

AbilityUpgradeInfo get_ability_upgrade_info(AbilityUpgrade upgrade);

// Keep the upgrade cards and their click targets centered for any offer size.
inline float ability_upgrade_card_x(size_t index, size_t count)
{
    const float middle = (static_cast<float>(count) - 1.f) / 2.f;
    return window_width_px / 2.f + (static_cast<float>(index) - middle) * 370.f;
}

// Shared health scaling for Last Stand's buffs and lifesteal.
// Returns zero at full HP and one at or below the configured threshold.
// Scale based on current health.
float get_rage_health_strength(const RageAbility& rage,
    const Health& health, const Stats& stats);

// Advance a cast cooldown or recharge stored casts sequentially.
void update_ability_recharge(Ability& ability, float elapsed_ms);

// Handles equipped ability activation and temporary ability effects.
class AbilitySystem
{
public:
    void step(float elapsed_ms, vec2 cursor_world);

    // Shared queries for the upgrade menu and ability upgrade effects.
    Ability* get_ability(Entity player);
    std::vector<AbilityUpgrade> get_available_upgrades(Entity player);

    bool attach_ability(Entity player, AbilityChoice choice,
        bool allow_replacement = false);

    // Apply a valid upgrade once. Return false if the choice cannot be used.
    bool apply_upgrade(Entity player, AbilityUpgrade upgrade);

    bool activate_ability(Entity player, GLFWwindow* window, RenderSystem* renderer,
        bool alternate_cast = false);
    void on_enemy_killed(Entity player);
    static void clear_fire_zones();

private:
    void deactivate_ability(Entity player);
    // Replace Rage's old temporary bonuses without changing its timers.
    void refresh_rage_bonuses(Entity player);
    // Handle Big Bullet aiming, shooting, and upgrade-specific casts.
    bool activate_big_bullet(Entity player, GLFWwindow* window, RenderSystem* renderer);
};
