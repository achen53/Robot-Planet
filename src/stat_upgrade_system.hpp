#pragma once

#include <array>

#include "common.hpp"
#include "components.hpp"

// Data for one stat the player can level up.
// The table of these lives in stat_upgrade_system.cpp.
struct StatUpgradeInfo
{
    // Labels used by the illustrated menu and the tutorial result.
    const char* name;         // Card title, e.g. "HEALTH"
    const char* effect_text;  // Unit label below the numeric gain, e.g. "MAX HP"
    const char* stat_label;   // Result line prefix, e.g. "MAX HP "
    const char* result_note;  // Extra line on the Stage 5 result screen
    vec3 color;              // Accent colour for cards awaiting artwork

    // The stat that goes up. How much it goes up by and how many times is
    // set in the player's StatUpgrades (Player::upgrades).
    float Stats::* stat;
};

// What a level-up changed, for the Stage 5 tutorial result screen.
struct StatUpgradeResult
{
    float before;
    float after;
};

// Owns the level-up stat upgrades: their data, applying them, and the
// layout of the level-up menu cards.
// Use the global instance stat_upgrade_system, similar to registry.
class StatUpgradeSystem
{
public:
    // Data for a stat upgrade type.
    static const StatUpgradeInfo& getInfo(StatUpgradeType type);

    // The player argument of these functions must be the player entity.
    // Anything without a Player component counts as having nothing to upgrade.

    // Raise the player's stat by one level-up and count it. Health upgrades
    // also heal by the amount gained. Does nothing if the stat is maxed.
    StatUpgradeResult apply(Entity player, StatUpgradeType type) const;

    // True if the stat has used all its level-ups.
    bool isMaxed(Entity player, StatUpgradeType type) const;

    // True if every stat is maxed. The level-up menu never opens and XP stops
    // increasing while this is true.
    bool allMaxed(Entity player) const;

    // Pick the upgrades to offer: up to 3 random stats that aren't maxed.
    // Unused cards are StatUpgradeType::COUNT (empty).
    // Offer all available stats in the tutorial,
    // up to three random stats in normal gameplay.
    StatUpgradeChoices rollChoices(Entity player,
        bool tutorial) const;

    // Roll the level-up choices once when the level-up menu opens.
    // Call every frame, after the systems that can open the menu.
    void step();

    // Level-up menu cards, numbered left to right, in screen coordinates.
    static vec2 getCardCenter(size_t index, size_t card_count);
    static vec2 getCardSize();

    // Index of the card under the point, or -1 if none.
    static int getCardAt(float x, float y, size_t card_count);
};

extern StatUpgradeSystem stat_upgrade_system;
