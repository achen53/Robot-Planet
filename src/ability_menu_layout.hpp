#pragma once

#include "components.hpp"
#include <array>
#include <cstddef>

// Shared positions for the tutorial ability browser and reward menus.
namespace ability_ui {

	inline vec2 center()
	{
		return { window_width_px / 2.f, window_height_px / 2.f };
	}

	// Reserve five tutorial slots for the upcoming Fire Zone ability.
	inline constexpr std::size_t tutorial_slot_count = 5;

	// All five base abilities are available for tutorial practice.
	inline constexpr std::array<AbilityChoice, 5> base_choices = {
		AbilityChoice::Shield,
		AbilityChoice::Rage,
		AbilityChoice::BigBullet,
		AbilityChoice::Shockwave,
		AbilityChoice::FireZone
	};

	// Shared Classic ability icons for reward cards, tutorial previews and HUD.
	inline TEXTURE_ASSET_ID classicBaseIcon(AbilityChoice choice)
	{
		switch (choice) {
		case AbilityChoice::Shield:
			return TEXTURE_ASSET_ID::CLASSIC_ABILITY_SHIELD;

		case AbilityChoice::Rage:
			return TEXTURE_ASSET_ID::CLASSIC_ABILITY_RAGE;

		case AbilityChoice::BigBullet:
			return TEXTURE_ASSET_ID::CLASSIC_ABILITY_BIG_BULLET;

		case AbilityChoice::Shockwave:
			return TEXTURE_ASSET_ID::CLASSIC_ABILITY_SHOCKWAVE;

		case AbilityChoice::FireZone:
			return TEXTURE_ASSET_ID::CLASSIC_ABILITY_FIRE_ZONE;

		default:
			return TEXTURE_ASSET_ID::TEXTURE_COUNT;
		}
	}

	// Map each ability upgrade to its Classic artwork.
	// Shared by the reward menu and the equipped ability HUD.
	inline TEXTURE_ASSET_ID classicUpgradeIcon(AbilityUpgrade upgrade)
	{
		switch (upgrade) {

			// Shield upgrades.
		case AbilityUpgrade::ShieldPower:
			return TEXTURE_ASSET_ID::CLASSIC_SHIELD_POWER;

		case AbilityUpgrade::ShieldReflection:
			return TEXTURE_ASSET_ID::CLASSIC_SHIELD_REFLECTION;

		case AbilityUpgrade::ShieldRecovery:
			return TEXTURE_ASSET_ID::CLASSIC_SHIELD_RECOVERY;

			// Rage upgrades.
		case AbilityUpgrade::RageEndless:
			return TEXTURE_ASSET_ID::CLASSIC_RAGE_ENDLESS;

		case AbilityUpgrade::RageFrenzy:
			return TEXTURE_ASSET_ID::CLASSIC_RAGE_FRENZY;

		case AbilityUpgrade::RageLastStand:
			return TEXTURE_ASSET_ID::CLASSIC_RAGE_LAST_STAND;

			// Big Bullet upgrades.
		case AbilityUpgrade::BigBulletHeavy:
			return TEXTURE_ASSET_ID::CLASSIC_BIG_BULLET_HEAVY;

		case AbilityUpgrade::BigBulletMagazine:
			return TEXTURE_ASSET_ID::CLASSIC_BIG_BULLET_MAGAZINE;

		case AbilityUpgrade::BigBulletDoubleShot:
			return TEXTURE_ASSET_ID::CLASSIC_BIG_BULLET_DOUBLE_SHOT;

			// Shockwave upgrades.
		case AbilityUpgrade::ShockwaveBulletClear:
			return TEXTURE_ASSET_ID::CLASSIC_SHOCKWAVE_BULLET_CLEAR;

		case AbilityUpgrade::ShockwaveEpicenter:
			return TEXTURE_ASSET_ID::CLASSIC_SHOCKWAVE_EPICENTER;

		case AbilityUpgrade::ShockwaveAftershock:
			return TEXTURE_ASSET_ID::CLASSIC_SHOCKWAVE_AFTERSHOCK;

			// Fire Zone upgrades.
		case AbilityUpgrade::FireZoneSlowBurn:
			return TEXTURE_ASSET_ID::CLASSIC_FIRE_ZONE_SLOW_BURN;

		case AbilityUpgrade::FireZoneRekindle:
			return TEXTURE_ASSET_ID::CLASSIC_FIRE_ZONE_REKINDLE;

		case AbilityUpgrade::FireZoneWildfire:
			return TEXTURE_ASSET_ID::CLASSIC_FIRE_ZONE_WILDFIRE;

		default:
			return TEXTURE_ASSET_ID::TEXTURE_COUNT;
		}
	}

	// Prefer the equipped upgrade icon, otherwise use the base ability icon.
	inline TEXTURE_ASSET_ID classicEquippedIcon(
		AbilityChoice choice, AbilityUpgrade upgrade)
	{
		const TEXTURE_ASSET_ID upgrade_icon =
			classicUpgradeIcon(upgrade);

		if (upgrade_icon != TEXTURE_ASSET_ID::TEXTURE_COUNT)
			return upgrade_icon;

		return classicBaseIcon(choice);
	}

	// Select the base ability artwork for the active theme.
	inline TEXTURE_ASSET_ID baseIcon(
		AbilityChoice choice, bool food_theme)
	{
		if (!food_theme)
			return classicBaseIcon(choice);

		static constexpr std::array<TEXTURE_ASSET_ID, 6> icons = {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			TEXTURE_ASSET_ID::FOOD_ABILITY_SHIELD,
			TEXTURE_ASSET_ID::FOOD_ABILITY_RAGE,
			TEXTURE_ASSET_ID::FOOD_ABILITY_BIG_BULLET,
			TEXTURE_ASSET_ID::FOOD_ABILITY_SHOCKWAVE,
			TEXTURE_ASSET_ID::FOOD_ABILITY_FIRE_ZONE
		};

		const auto index = static_cast<std::size_t>(choice);

		return index < icons.size()
			? icons[index]
			: TEXTURE_ASSET_ID::TEXTURE_COUNT;
	}

	// Select the upgraded ability artwork for the active theme.
	inline TEXTURE_ASSET_ID upgradeIcon(
		AbilityUpgrade upgrade, bool food_theme)
	{
		if (!food_theme)
			return classicUpgradeIcon(upgrade);

		static constexpr std::array<TEXTURE_ASSET_ID, 16> icons = {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,

			TEXTURE_ASSET_ID::FOOD_SHIELD_POWER,
			TEXTURE_ASSET_ID::FOOD_SHIELD_REFLECTION,
			TEXTURE_ASSET_ID::FOOD_SHIELD_RECOVERY,

			TEXTURE_ASSET_ID::FOOD_RAGE_ENDLESS,
			TEXTURE_ASSET_ID::FOOD_RAGE_FRENZY,
			TEXTURE_ASSET_ID::FOOD_RAGE_LAST_STAND,

			TEXTURE_ASSET_ID::FOOD_BIG_BULLET_HEAVY,
			TEXTURE_ASSET_ID::FOOD_BIG_BULLET_MAGAZINE,
			TEXTURE_ASSET_ID::FOOD_BIG_BULLET_DOUBLE_SHOT,

			TEXTURE_ASSET_ID::FOOD_SHOCKWAVE_BULLET_CLEAR,
			TEXTURE_ASSET_ID::FOOD_SHOCKWAVE_EPICENTER,
			TEXTURE_ASSET_ID::FOOD_SHOCKWAVE_AFTERSHOCK,

			TEXTURE_ASSET_ID::FOOD_FIRE_ZONE_SLOW_BURN,
			TEXTURE_ASSET_ID::FOOD_FIRE_ZONE_REKINDLE,
			TEXTURE_ASSET_ID::FOOD_FIRE_ZONE_WILDFIRE
		};

		const auto index = static_cast<std::size_t>(upgrade);

		return index < icons.size()
			? icons[index]
			: TEXTURE_ASSET_ID::TEXTURE_COUNT;
	}

	// Prefer the equipped upgrade icon over the base ability icon.
	inline TEXTURE_ASSET_ID equippedIcon(
		AbilityChoice choice,
		AbilityUpgrade upgrade,
		bool food_theme)
	{
		const TEXTURE_ASSET_ID icon =
			upgradeIcon(upgrade, food_theme);

		if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT)
			return icon;

		return baseIcon(choice, food_theme);
	}

	// Preserve the illustrated blue button's aspect ratio.
	inline vec2 buttonSize(float width)
	{
		return { width, width * 149.f / 512.f };
	}

	// Account for the transparent edges of the button PNG.
	inline vec2 buttonSpriteSize(vec2 visible_size)
	{
		return visible_size * vec2(516.f / 512.f, 153.f / 149.f);
	}

	inline bool contains(vec2 position, vec2 size, double x, double y)
	{
		const vec2 half = size * 0.5f;

		return x >= position.x - half.x &&
			x <= position.x + half.x &&
			y >= position.y - half.y &&
			y <= position.y + half.y;
	}

	// Shared tutorial reward layout for rendering and mouse input.
	inline vec2 tutorialOfferCenter(
		const ScreenState& screen,
		std::size_t index,
		bool food_theme)
	{
		if (!food_theme) {
			return {
				screen.ability_offer_card_x(index),
				window_height_px / 2.f + 5.f
			};
		}

		const vec2 c = center();

		// Three cards in the upper row.
		if (index < 3) {
			return c + vec2(
				(static_cast<float>(index) - 1.f) * 420.f,
				-135.f
			);
		}

		// Two centered cards in the lower row.
		return c + vec2(
			(static_cast<float>(index - 3) - 0.5f) * 420.f,
			185.f
		);
	}

	inline vec2 tutorialOfferSize(
		const ScreenState& screen,
		bool food_theme)
	{
		return food_theme
			? vec2(400.f, 300.f)
			: vec2(screen.ability_offer_card_width(), 340.f);
	}

	// Tutorial: five equally spaced slots, including upcoming abilities.
	inline vec2 tutorialChoiceCenter(std::size_t index)
	{
		const float middle =
			(float(tutorial_slot_count) - 1.f) / 2.f;

		return center() +
			vec2((float(index) - middle) * 180.f, -75.f);
	}

	inline vec2 tutorialChoiceSize()
	{
		return buttonSize(168.f);
	}

	inline vec2 tutorialEquipCenter()
	{
		return center() + vec2(0.f, 150.f);
	}

	inline vec2 tutorialEquipSize()
	{
		return buttonSize(240.f);
	}

	// Reward cards remain centered even if the offer count changes.
	inline vec2 rewardCenter(std::size_t index, std::size_t count)
	{
		const float middle = (float(count) - 1.f) / 2.f;

		return center() +
			vec2((float(index) - middle) * 370.f, -15.f);
	}

	inline vec2 rewardCardSize()
	{
		// Visible dimensions of the existing wooden robot card.
		return { 350.f, 350.f * 1168.f / 1378.f };
	}

	inline vec2 rewardButtonCenter(std::size_t index, std::size_t count)
	{
		return rewardCenter(index, count) + vec2(0.f, 186.f);
	}

	inline vec2 rewardButtonSize()
	{
		return buttonSize(230.f);
	}

	// Clicking either the card or its Choose button selects the reward.
	inline bool rewardClick(std::size_t index, std::size_t count,
		double x, double y)
	{
		return contains(
			rewardCenter(index, count),
			rewardCardSize(), x, y
		) || contains(
			rewardButtonCenter(index, count),
			rewardButtonSize(), x, y
		);
	}
}