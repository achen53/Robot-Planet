#include "stat_upgrade_system.hpp"

#include "tiny_ecs_registry.hpp"

#include <algorithm>
#include <array>
#include <random>
#include <vector>

StatUpgradeSystem stat_upgrade_system;

namespace {
	// Indexed by StatUpgradeType. Keep in the same order as the enum.
	// Numeric gains and upgrade limits come from Player::upgrades.
	// effect_text supplies the unit label below the upgrade amount.
	// The tutorial result still uses stat_label and result_note.
	// Fields: name, effect_text, stat_label, result_note, color, stat
	const std::array<StatUpgradeInfo, (size_t)StatUpgradeType::COUNT> STAT_UPGRADE_INFO = {{
		// StatUpgradeType::Health
		{ "HEALTH", "MAX HP", "MAX HP ", "YOU CAN TAKE MORE HITS",
		  { 0.35f, 0.65f, 0.45f }, &Stats::max_health },

			  // StatUpgradeType::Damage
			  { "DAMAGE", "DAMAGE", "DAMAGE ", "YOUR SHOTS NOW DEAL MORE DAMAGE",
				{ 0.75f, 0.40f, 0.36f }, &Stats::damage },

				// StatUpgradeType::MoveSpeed
				{ "SPEED", "MOVE SPEED", "MOVE SPEED ", "MOVE AROUND TO TEST SPEED",
				  { 0.40f, 0.52f, 0.80f }, &Stats::move_speed },

				  // StatUpgradeType::BulletSpeed
				  { "BULLET SPEED", "BULLET SPEED", "BULLET SPEED ", "YOUR BULLETS FLY FASTER",
					{ 0.85f, 0.70f, 0.30f }, &Stats::bullet_speed },

					// StatUpgradeType::HealthRegen
					{ "HEALTH REGEN", "SECS IN COMBAT", "COMBAT TIMER ", "FULL REGEN RESUMES SOONER",
					  { 0.30f, 0.70f, 0.65f }, &Stats::regen_combat_duration },

					  // StatUpgradeType::FireRate
					  { "FIRE RATE", "SHOTS PER SECOND", "FIRE RATE ", "YOU SHOOT FASTER",
						{ 0.85f, 0.50f, 0.25f }, &Stats::fire_rate },

						// StatUpgradeType::BulletSize
						{ "BULLET SIZE", "BULLET SIZE", "BULLET SIZE ", "YOUR BULLETS ARE BIGGER",
						  { 0.65f, 0.45f, 0.80f }, &Stats::bullet_size },

						  // StatUpgradeType::MaxBulletHits
						  { "PIERCE", "EXTRA TARGET", "BULLET HITS ", "BULLETS HIT MORE ENEMIES",
							{ 0.80f, 0.45f, 0.60f }, &Stats::max_bullet_hits },
					  } };
	// Shared illustrated stat-upgrade card layout.
	// Keep drawing positions and mouse selection bounds synchronized.
	// These dimensions match the hand-drawn level-up artwork.
	constexpr float CARD_SPACING = 240.f;
	constexpr float CARD_CENTER_X = window_width_px / 2.f;
	constexpr float CARD_CENTER_Y = window_height_px / 2.f;
	constexpr float CARD_WIDTH = 210.f;
	constexpr float CARD_HEIGHT = 256.f;
}

const StatUpgradeInfo& StatUpgradeSystem::getInfo(StatUpgradeType type)
{
	return STAT_UPGRADE_INFO[(size_t)type];
}

StatUpgradeResult StatUpgradeSystem::apply(Entity player,
	StatUpgradeType type) const
{
	if (!registry.stats.has(player))
		return { 0.f, 0.f };

	const StatUpgradeInfo& info = getInfo(type);
	Stats& stats = registry.stats.get(player);
	const float before = stats.*info.stat;

	if (isMaxed(player, type))
		return { before, before };

	StatUpgrades& upgrades = registry.players.get(player).upgrades;
	const float amount = upgrades.increase_per_level[(size_t)type];

	stats.*info.stat += amount;
	++upgrades.level[(size_t)type];

	if (type == StatUpgradeType::HealthRegen && registry.healths.has(player)) {
		float& remaining_ms = registry.healths.get(player).regen_suppression_remaining_ms;
		remaining_ms = std::max(0.f, remaining_ms + amount * 1000.f);
	}

	// Health upgrades also heal by the amount gained.
	if (type == StatUpgradeType::Health && registry.healths.has(player)) {
		Health& health = registry.healths.get(player);
		health.current_hp = std::min(
			health.current_hp + amount, stats.max_health);
	}

	return { before, stats.*info.stat };
}

bool StatUpgradeSystem::isMaxed(Entity player, StatUpgradeType type) const
{
	// Only the player can level up stats.
	if (!registry.players.has(player))
		return true;

	const StatUpgrades& upgrades = registry.players.get(player).upgrades;
	return upgrades.level[(size_t)type] >= upgrades.max_level[(size_t)type];
}

bool StatUpgradeSystem::allMaxed(Entity player) const
{
	for (size_t i = 0; i < (size_t)StatUpgradeType::COUNT; ++i) {
		if (!isMaxed(player, (StatUpgradeType)i))
			return false;
	}

	return true;
}

StatUpgradeChoices StatUpgradeSystem::rollChoices(
	Entity player, bool tutorial) const
{
	// Every stat that can still be levelled up.
	std::vector<StatUpgradeType> available;
	for (size_t i = 0; i < (size_t)StatUpgradeType::COUNT; ++i) {
		const StatUpgradeType type = (StatUpgradeType)i;
		if (!isMaxed(player, type))
			available.push_back(type);
	}

	if (!tutorial) {
		static std::mt19937 rng(std::random_device{}());
		std::shuffle(available.begin(), available.end(), rng);
	}

	StatUpgradeChoices choices;
	choices.fill(StatUpgradeType::COUNT);

	const size_t offer_count = tutorial ? choices.size() : 3;

	std::copy_n(available.begin(),
		std::min(available.size(), offer_count), choices.begin());

	return choices;
}

void StatUpgradeSystem::step()
{
	if (registry.screenStates.components.empty() ||
		registry.players.entities.empty())
		return;

	ScreenState& screen = registry.screenStates.components[0];
	if (screen.active_menu != MenuState::LevelUp)
		return;

	// Keep the same offer while the menu stays open, including when the
	// restart confirmation is opened and cancelled.
	const bool rolled = std::any_of(
		screen.stat_choices.begin(), screen.stat_choices.end(),
		[](StatUpgradeType type) { return type != StatUpgradeType::COUNT; });
	if (rolled)
		return;

	const Entity player = registry.players.entities[0];

	// Nothing is left to offer. The menu should never open in this case, so
	// this only stops the player getting stuck on an empty menu.
	if (allMaxed(player)) {
		registry.players.get(player).pending_stat_upgrades = 0;
		screen.active_menu = MenuState::None;
		return;
	}

	screen.stat_choices = rollChoices(player,
		screen.tutorial_stage != TutorialStage::Inactive);
}

vec2 StatUpgradeSystem::getCardCenter(
    size_t index, size_t card_count)
{
    // Tutorial: two rows of four cards.
    if (card_count > 3) {
        return {
            CARD_CENTER_X +
                (float(index % 4) - 1.5f) * CARD_SPACING,
            CARD_CENTER_Y +
                (float(index / 4) - 0.5f) * 280.f
        };
    }

    // Normal gameplay: three cards in one row.
    return {
        CARD_CENTER_X + (float(index) - 1.f) * CARD_SPACING,
        CARD_CENTER_Y
    };
}

vec2 StatUpgradeSystem::getCardSize()
{
	return { CARD_WIDTH, CARD_HEIGHT };
}

int StatUpgradeSystem::getCardAt(float x, float y, size_t card_count)
{
	for (size_t i = 0; i < card_count; ++i) {
		const vec2 center = getCardCenter(i, card_count);

		if (std::abs(x - center.x) <= CARD_WIDTH * 0.5f &&
			std::abs(y - center.y) <= CARD_HEIGHT * 0.5f)
			return (int)i;
	}

	return -1;
}
