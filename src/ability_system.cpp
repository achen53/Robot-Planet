#include "ability_system.hpp"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>

#include "damage_system.hpp"
#include "render_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "world_init.hpp"

static constexpr float aftershock_interval_ms = 2000.f;
static constexpr int aftershock_count = 5;

vec2 cursor_world_position(GLFWwindow* window, const RenderSystem& renderer)
{
	double x, y;
	get_game_cursor_pos(window, &x, &y);
	return renderer.getCameraPosition() +
		vec2(static_cast<float>(x) - window_width_px / 2.f,
			static_cast<float>(y) - window_height_px / 2.f);
}

AbilityUpgradeInfo get_ability_upgrade_info(AbilityUpgrade upgrade)
{
	switch (upgrade) {
	case AbilityUpgrade::ShieldPower:
		return { "SHIELD POWER",{
			"GAIN 25 SHIELD PER CAST",
			"PLUS 5% OF BONUS MAX HP",
			"CAP: 50 + 10% OF BONUS MAX HP",
			"+1 DAMAGE PER 10 SHIELD",
			"DOUBLE BONUS ABOVE HALF CAP",
			"10 SEC COOLDOWN"
		} };

	case AbilityUpgrade::ShieldReflection:
		return { "REFLECTION",{
			"GAIN 30 SHIELD PER CAST",
			"PLUS 5% OF BONUS MAX HP",
			"CAP: 60 + 10% OF BONUS MAX HP",
			"REFLECT ABSORBED DAMAGE 1:1",
			"10 SEC COOLDOWN"
		} };

	case AbilityUpgrade::ShieldRecovery:
		return { "RECOVERY",{
			"GAIN 20 TO 40 SHIELD PER CAST",
			"PLUS 10% TO 20% OF BONUS MAX HP",
			"MAX GAIN AT 40% HP OR LESS",
			"CAP: 40 + 20% OF BONUS MAX HP",
			"RIGHT CLICK: GAIN SHIELD",
			"SHIFT + RIGHT CLICK: HEAL",
			"2 SHIELD HEALS 1 HP",
			"KEEPS UNUSED SHIELD",
			"10 SEC SHIELD COOLDOWN",
			"HEAL HAS NO COOLDOWN"
		} };

	case AbilityUpgrade::RageEndless:
		return { "ENDLESS RAGE",{
			"1.5X MOVE AND FIRE RATE",
			"1.5X BULLET SPEED",
			"STARTS WITH 5 SEC",
			"EACH KILL ADDS 0.5 SEC",
			"NO TOTAL DURATION CAP",
			"20 SEC COOLDOWN"
		} };

	case AbilityUpgrade::RageFrenzy:
		return { "FRENZY",{
			"1.5X MOVE SPEED",
			"1.75X TO 3X FIRE RATE",
			"1.75X TO 3X BULLET SPEED",
			"MAX AT 35% HP OR LESS",
			"STARTS WITH 5 SEC",
			"EACH KILL ADDS 0.5 SEC",
			"10 SEC TOTAL DURATION CAP",
			"20 SEC COOLDOWN"
		} };

	case AbilityUpgrade::RageLastStand:
		return { "LAST STAND",{
			"1.5X MOVE SPEED",
			"1.5X FIRE RATE",
			"1.5X BULLET SPEED",
			"2% LIFESTEAL WHILE ACTIVE",
			"STARTS WITH 5 SEC",
			"EACH KILL ADDS 0.5 SEC",
			"10 SEC TOTAL DURATION CAP",
			"20 SEC COOLDOWN"
		} };

	case AbilityUpgrade::BigBulletHeavy:
		return { "HEAVY SHOT",{
			"6X BULLET SIZE / 3X DAMAGE",
			"3X PIERCE",
			"5 SEC COOLDOWN",
			"BIG BULLET KILLS REFUND",
			"0.5 SEC OF COOLDOWN"
		} };

	case AbilityUpgrade::BigBulletMagazine:
		return { "MAGAZINE",{
			"STORE UP TO 3 SHOTS",
			"START WITH 3 SHOTS",
			"3X BULLET SIZE / 2X DAMAGE",
			"2X PIERCE",
			"5 SEC COOLDOWN",
			"BIG BULLET KILLS REFUND",
			"0.5 SEC OF COOLDOWN"
		} };

	case AbilityUpgrade::BigBulletDoubleShot:
		return { "DOUBLE SHOT",{
			"TWO SHOTS / 0.35 SEC APART",
			"3X BULLET SIZE / 1.5X DAMAGE",
			"2X PIERCE",
			"ALL KILLS HEAL 2% MAX HP",
			"5 SEC COOLDOWN",
			"BIG BULLET KILLS REFUND",
			"0.5 SEC OF COOLDOWN"
		} };

	case AbilityUpgrade::ShockwaveBulletClear:
		return { "BULLET CLEAR",{
			"40% OF NORMAL RADIUS",
			"CLEARS ENEMY BULLETS",
			"12 MINIMUM DAMAGE",
			"10 SEC COOLDOWN"
		} };

	case AbilityUpgrade::ShockwaveEpicenter:
		return { "EPICENTER",{
			"CAST AT YOUR CURSOR",
			"75% MAX HP UP TO 75 DAMAGE",
			"DAMAGE FADES WITH DISTANCE",
			"25 MINIMUM DAMAGE",
			"10 SEC COOLDOWN"
		} };

	case AbilityUpgrade::ShockwaveAftershock:
		return { "AFTERSHOCK",{
			"WAVE ON CAST",
			"THEN EVERY 2 SEC FOR 10 SEC",
			"EACH WAVE STARTS AT YOU",
			"50% MAX HP UP TO 50 PER WAVE",
			"15 MINIMUM DAMAGE PER WAVE",
			"20 SEC COOLDOWN"
		} };

	case AbilityUpgrade::FireZoneSlowBurn:
		return { "SLOW BURN",{
			"LEAVES FIRE AT YOUR CURSOR",
			"1.5X BULLET DAMAGE PER TICK",
			"3 TICKS OVER 4.5 SEC",
			"160 BASE RADIUS",
			"+2% RADIUS PER LEVEL",
			"10 SEC COOLDOWN"
		} };

	case AbilityUpgrade::FireZoneRekindle:
		return { "REKINDLE",{
			"STORE UP TO 2 CASTS",
			"2X BULLET DAMAGE ON CAST",
			"240 BASE RADIUS",
			"+2% RADIUS PER LEVEL",
			"HEAL 10% MAX HP INSIDE ZONE",
			"ONE CHARGE EVERY 10 SEC"
		} };

	case AbilityUpgrade::FireZoneWildfire:
		return { "WILDFIRE",{
			"FOLLOWS YOUR CURSOR",
			"MOVES 100 UNITS PER SEC",
			"0.75X BULLET DAMAGE PER SEC",
			"4 SEC, +1 SEC PER ZONE KILL",
			"10 SEC MAX DURATION",
			"192 BASE RADIUS",
			"+2% RADIUS PER LEVEL",
			"10 SEC COOLDOWN"
		} };

	default:
		return { "UNAVAILABLE",{} };
	}
}

float get_rage_health_strength(const RageAbility& rage,
	const Health& health, const Stats& stats)
{
	const float health_ratio =
		health.current_hp / std::max(1.f, stats.max_health);

	return std::clamp(
		(1.f - health_ratio) /
		std::max(0.0001f, 1.f - rage.boost_peak_health_ratio),
		0.f,
		1.f
	);
}

// Both shots use the same spawn offset, piercing flag and shooter attribution.
static void fire_big_bullet_projectile(Entity player, vec2 direction,
	float bullet_speed, float bullet_damage, float bullet_size, int hits_remaining)
{
	const Motion& motion = registry.motions.get(player);
	const float shooter_radius = glm::length(motion.scale) * 0.5f;
	const vec2 spawn_pos = motion.position +
		direction * (shooter_radius + bullet_size * 0.5f);

	Entity bullet = createProjectile(
		ProjectileOwner::Player, spawn_pos, direction * bullet_speed,
		bullet_damage, bullet_size
	);
	Projectile& projectile = registry.projectiles.get(bullet);
	projectile.is_big_bullet = true;
	projectile.hits_remaining = hits_remaining;
	projectile.shooter = player;

	// Push the player back, opposite the aim, like weapon recoil.
	// Each shot of a Double Shot gets its own kick.
	if (registry.knockbacks.has(player) && registry.bigBulletAbilities.has(player)) {
		registry.knockbacks.get(player).velocity -=
			direction * registry.bigBulletAbilities.get(player).recoil;
	}
}

void update_ability_recharge(Ability& ability, float elapsed_ms)
{
	if (ability.max_charges <= 1) {
		ability.cooldown_remaining_ms = std::max(
			0.f, ability.cooldown_remaining_ms - elapsed_ms
		);
		return;
	}

	if (ability.charges >= ability.max_charges) {
		ability.charges = ability.max_charges;
		ability.cooldown_remaining_ms = 0.f;
		return;
	}

	ability.cooldown_remaining_ms -= elapsed_ms;

	// Restore charges one at a time. Carry unused frame time into the next
	// recharge so a long update can restore more than one missing charge.
	while (ability.charges < ability.max_charges &&
		ability.cooldown_remaining_ms <= 0.f) {
		++ability.charges;

		if (ability.charges < ability.max_charges)
			ability.cooldown_remaining_ms += ability.cooldown_ms;
		else
			ability.cooldown_remaining_ms = 0.f;
	}
}

void update_aftershocks(float elapsed_ms)
{
	for (size_t i = 0; i < registry.shockwaveAbilities.size(); ++i) {
		auto& ability = registry.shockwaveAbilities.components[i];
		if (ability.aftershocks_remaining == 0)
			continue;

		const Entity player = registry.shockwaveAbilities.entities[i];
		if (!registry.motions.has(player) || !registry.healths.has(player) ||
			registry.healths.get(player).current_hp <= 0.f || registry.deathTimers.has(player)) {
			ability.aftershocks_remaining = 0;
			continue;
		}

		ability.time_to_aftershock_ms -= elapsed_ms;
		while (ability.aftershocks_remaining > 0 && ability.time_to_aftershock_ms <= 0.f) {
			createShockwave(registry.motions.get(player).position, ability.effect, player);
			--ability.aftershocks_remaining;
			ability.time_to_aftershock_ms += aftershock_interval_ms;
		}
	}
}

static int damage_fire_zone_enemies(vec2 center, float radius, float damage, Entity caster)
{
	int kills = 0;
	for (Entity enemy : registry.enemies.entities) {
		if (!registry.motions.has(enemy) || !registry.healths.has(enemy) ||
			registry.healths.get(enemy).current_hp <= 0.f)
			continue;
		const vec2 offset = registry.motions.get(enemy).position - center;
		if (glm::dot(offset, offset) > radius * radius)
			continue;
		apply_damage(enemy, damage, caster);
		if (registry.healths.get(enemy).current_hp <= 0.f)
			++kills;
	}
	return kills;
}

static void update_fire_zones(float elapsed_ms, vec2 cursor_world)
{
	// Walk backwards because the registry replaces removed entries with the last one.
	for (size_t i = registry.fireZones.size(); i > 0; --i) {
		const Entity entity = registry.fireZones.entities[i - 1];
		FireZone& zone = registry.fireZones.components[i - 1];
		const float previous_age_ms = zone.age_ms;
		zone.age_ms += elapsed_ms;

		if (zone.burn && previous_age_ms < zone.burn->duration_ms()) {
			FireZoneBurn& burn = *zone.burn;
			vec2& center = registry.motions.get(entity).position;
			const vec2 start = center;
			const vec2 offset = cursor_world - start;
			const float distance = glm::length(offset);

			auto position_at = [&](float age_ms) -> vec2 {
				if (burn.follow_speed == 0.f || distance == 0.f)
					return start;
				const float travel = burn.follow_speed * (age_ms - previous_age_ms) / 1000.f;
				return start + offset * std::min(travel / distance, 1.f);
				};

			while (burn.ticks_applied < burn.tick_count &&
				zone.age_ms >= (burn.ticks_applied + 1) * burn.tick_interval_ms) {
				++burn.ticks_applied;
				const int kills = damage_fire_zone_enemies(position_at(burn.ticks_applied * burn.tick_interval_ms),
					burn.radius, burn.damage_per_tick, burn.caster);
				burn.tick_count = std::min(burn.max_tick_count, burn.tick_count + kills);
			}

			center = position_at(std::min(zone.age_ms, burn.duration_ms()));
		}

		if (zone.age_ms >= zone.lifetime_ms())
			registry.remove_all_components_of(entity);
	}
}

void AbilitySystem::clear_fire_zones()
{
	while (!registry.fireZones.entities.empty())
		registry.remove_all_components_of(registry.fireZones.entities.back());
}

void AbilitySystem::step(float elapsed_ms, vec2 cursor_world)
{
	auto update_cooldowns = [elapsed_ms](auto& abilities) {
		for (Ability& ability : abilities.components)
			update_ability_recharge(ability, elapsed_ms);
		};
	auto update_effects = [elapsed_ms, this](auto& abilities) {
		for (size_t i = 0; i < abilities.components.size(); ++i) {
			Ability& ability = abilities.components[i];
			if (ability.effect_remaining_ms <= 0.f)
				continue;

			ability.effect_remaining_ms = std::max(
				0.f, ability.effect_remaining_ms - elapsed_ms
			);
			ability.effect_elapsed_ms += elapsed_ms;

			// Endless Rage still counts down, but kills can extend it beyond the ordinary total duration limit.
			if (ability.effect_max_ms > 0.f) {
				ability.effect_elapsed_ms = std::min(
					ability.effect_max_ms,
					ability.effect_elapsed_ms
				);

				ability.effect_remaining_ms = std::min(
					ability.effect_remaining_ms,
					ability.effect_max_ms - ability.effect_elapsed_ms
				);
			}

			if (ability.effect_remaining_ms <= 0.f) {
				Entity player = abilities.entities[i];
				deactivate_ability(player);
			}
		}
		};
	update_cooldowns(registry.shieldAbilities);
	update_cooldowns(registry.rageAbilities);
	for (size_t i = 0; i < registry.bigBulletAbilities.components.size(); ++i) {
		BigBulletAbility& big_bullet = registry.bigBulletAbilities.components[i];
		update_ability_recharge(big_bullet, elapsed_ms);

		if (!big_bullet.second_shot_pending)
			continue;

		const Entity player = registry.bigBulletAbilities.entities[i];
		if (!registry.players.has(player) || !registry.healths.has(player) ||
			registry.healths.get(player).current_hp <= 0.f ||
			registry.deathTimers.has(player) || !registry.motions.has(player)) {
			big_bullet.second_shot_pending = false;
			big_bullet.second_shot_just_queued = false;
			big_bullet.second_shot_remaining_ms = 0.f;
			continue;
		}

		// Input can queue a cast before this frame's elapsed time is applied.
		// Start its delay next update so a slow first frame cannot emit both shots.
		if (big_bullet.second_shot_just_queued) {
			big_bullet.second_shot_just_queued = false;
			continue;
		}

		big_bullet.second_shot_remaining_ms = std::max(
			0.f, big_bullet.second_shot_remaining_ms - elapsed_ms
		);
		if (big_bullet.second_shot_remaining_ms > 0.f)
			continue;

		// Use the player's current position with the original aim and stats.
		// The second shot belongs to the first cast and never restarts its cooldown.
		big_bullet.second_shot_pending = false;
		fire_big_bullet_projectile(player, big_bullet.second_shot_direction,
			big_bullet.second_shot_speed, big_bullet.second_shot_damage,
			big_bullet.second_shot_size, big_bullet.second_shot_hits);
	}
	update_cooldowns(registry.shockwaveAbilities);
	update_cooldowns(registry.fireZoneAbilities);
	update_aftershocks(elapsed_ms);
	update_fire_zones(elapsed_ms, cursor_world);

	update_effects(registry.shieldAbilities);
	update_effects(registry.rageAbilities);
	update_effects(registry.bigBulletAbilities);
	update_effects(registry.shockwaveAbilities);
	// Permanent stat upgrades should also receive the active Rage multiplier.
	for (size_t i = 0; i < registry.rageAbilities.components.size(); ++i) {
		if (registry.rageAbilities.components[i].effect_remaining_ms > 0.f)
			refresh_rage_bonuses(registry.rageAbilities.entities[i]);
	}
}

// Return the equipped ability without creating or replacing any components.
Ability* AbilitySystem::get_ability(Entity player)
{
	if (registry.shieldAbilities.has(player))
		return &registry.shieldAbilities.get(player);

	if (registry.rageAbilities.has(player))
		return &registry.rageAbilities.get(player);

	if (registry.bigBulletAbilities.has(player))
		return &registry.bigBulletAbilities.get(player);

	if (registry.shockwaveAbilities.has(player))
		return &registry.shockwaveAbilities.get(player);

	if (registry.fireZoneAbilities.has(player))
		return &registry.fireZoneAbilities.get(player);

	return nullptr;
}

std::vector<AbilityUpgrade> AbilitySystem::get_available_upgrades(Entity player)
{
	// Only a living player can choose an ability upgrade.
	if (!registry.players.has(player) || !registry.healths.has(player) ||
		!registry.stats.has(player) ||
		registry.healths.get(player).current_hp <= 0.f ||
		registry.deathTimers.has(player))
		return {};

	const Ability* ability = get_ability(player);

	// Each run allows one upgrade for the equipped ability.
	if (ability == nullptr || ability->upgrade != AbilityUpgrade::None)
		return {};

	if (registry.shieldAbilities.has(player)) {
		return {
			AbilityUpgrade::ShieldPower,
			AbilityUpgrade::ShieldReflection,
			AbilityUpgrade::ShieldRecovery
		};
	}

	if (registry.rageAbilities.has(player)) {
		return {
			AbilityUpgrade::RageEndless,
			AbilityUpgrade::RageFrenzy,
			AbilityUpgrade::RageLastStand
		};
	}

	if (registry.bigBulletAbilities.has(player)) {
		return {
			AbilityUpgrade::BigBulletHeavy,
			AbilityUpgrade::BigBulletMagazine,
			AbilityUpgrade::BigBulletDoubleShot
		};
	}

	if (registry.shockwaveAbilities.has(player))
		return {
			AbilityUpgrade::ShockwaveBulletClear,
			AbilityUpgrade::ShockwaveEpicenter,
			AbilityUpgrade::ShockwaveAftershock
	};

	if (registry.fireZoneAbilities.has(player))
		return {
			AbilityUpgrade::FireZoneSlowBurn,
			AbilityUpgrade::FireZoneRekindle,
			AbilityUpgrade::FireZoneWildfire
	};

	return {};
}

bool AbilitySystem::attach_ability(Entity player, AbilityChoice choice,
	bool allow_replacement)
{
	if (!registry.players.has(player))
		return false;

	// Validate the choice before changing the player's current ability or stats.
	switch (choice) {
	case AbilityChoice::Shield:
	case AbilityChoice::Rage:
	case AbilityChoice::BigBullet:
	case AbilityChoice::Shockwave:
	case AbilityChoice::FireZone:
		break;
	default:
		return false;
	}

	// Normal rewards cannot replace an equipped ability. Tutorial retries opt in.
	if (get_ability(player) != nullptr && !allow_replacement)
		return false;

	// Remove any active Rage bonuses before replacing its component.
	deactivate_ability(player);
	registry.shieldAbilities.remove(player);
	registry.rageAbilities.remove(player);
	registry.bigBulletAbilities.remove(player);
	registry.shockwaveAbilities.remove(player);
	registry.fireZoneAbilities.remove(player);

	switch (choice) {
	case AbilityChoice::Shield:
		registry.shieldAbilities.emplace(player);
		return true;
	case AbilityChoice::Rage:
		registry.rageAbilities.emplace(player);
		return true;
	case AbilityChoice::BigBullet:
		registry.bigBulletAbilities.emplace(player);
		return true;
	case AbilityChoice::Shockwave:
		registry.shockwaveAbilities.emplace(player);
		return true;
	case AbilityChoice::FireZone:
		registry.fireZoneAbilities.emplace(player);
		return true;
	}

	return false;
}

bool AbilitySystem::apply_upgrade(Entity player, AbilityUpgrade upgrade)
{
	Ability* ability = get_ability(player);
	if (ability == nullptr || !registry.stats.has(player))
		return false;

	const std::vector<AbilityUpgrade> choices = get_available_upgrades(player);
	if (std::find(choices.begin(), choices.end(), upgrade) == choices.end())
		return false;

	switch (upgrade) {
	case AbilityUpgrade::ShieldPower:
	{
		ShieldAbility& shield = registry.shieldAbilities.get(player);
		shield.shield_gain = 25.f;
		shield.base_capacity = 50.f;
		shield.attack_damage_per_shield = 0.1f;
		break;
	}
	case AbilityUpgrade::ShieldReflection:
	{
		ShieldAbility& shield = registry.shieldAbilities.get(player);
		shield.shield_gain = 30.f;
		shield.base_capacity = 60.f;
		shield.reflection_ratio = 1.f;
		break;
	}
	case AbilityUpgrade::ShieldRecovery:
	{
		ShieldAbility& shield = registry.shieldAbilities.get(player);

		shield.shield_gain = 20.f;
		shield.low_health_gain = 40.f;
		shield.base_capacity = 40.f;
		shield.capacity_health_ratio = 0.20f;
		shield.shield_per_heal_hp = 2.f;

		break;
	}
	case AbilityUpgrade::RageEndless:
	{
		RageAbility& rage = registry.rageAbilities.get(player);

		rage.effect_max_ms = 0.f;

		break;
	}
	case AbilityUpgrade::RageFrenzy:
	{
		RageAbility& rage = registry.rageAbilities.get(player);

		rage.fire_rate_multiplier = 1.75f;
		rage.projectile_speed_multiplier = 1.75f;
		rage.low_health_boost_multiplier = 3.f;

		// Update an ongoing Rage without changing its timer or cooldown.
		if (rage.effect_remaining_ms > 0.f)
			refresh_rage_bonuses(player);

		break;
	}
	case AbilityUpgrade::RageLastStand:
	{
		RageAbility& rage = registry.rageAbilities.get(player);

		rage.lifesteal_ratio = 0.02f;

		break;
	}
	case AbilityUpgrade::BigBulletHeavy:
	{
		BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player);

		// Double the original Big Bullet's width and height.
		big_bullet.projectile_size_multiplier = 6.f;
		big_bullet.projectile_damage_multiplier = 3.f;
		big_bullet.projectile_pierce_multiplier = 3.f;
		break;
	}
	case AbilityUpgrade::BigBulletMagazine:
	{
		BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player);

		// Selecting Magazine grants a full set of three stored casts.
		big_bullet.max_charges = 3;
		big_bullet.charges = 3;
		big_bullet.cooldown_remaining_ms = 0.f;
		break;
	}
	case AbilityUpgrade::BigBulletDoubleShot:
	{
		BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player);
		big_bullet.projectile_damage_multiplier = 1.5f;
		big_bullet.kill_heal_ratio = 0.02f;
		big_bullet.max_charges = 1;
		big_bullet.charges = 1;
		break;
	}
	case AbilityUpgrade::ShockwaveBulletClear:
		registry.shockwaveAbilities.get(player).effect.clears_enemy_projectiles = true;
		registry.shockwaveAbilities.get(player).effect.radius_multiplier = 0.4f;
		break;
	case AbilityUpgrade::ShockwaveEpicenter:
		registry.shockwaveAbilities.get(player).effect.max_health_damage_ratio = 0.75f;
		registry.shockwaveAbilities.get(player).effect.min_damage = 25.f;
		break;
	case AbilityUpgrade::ShockwaveAftershock:
		registry.shockwaveAbilities.get(player).effect.max_health_damage_ratio = 0.50f;
		registry.shockwaveAbilities.get(player).effect.min_damage = 15.f;
		ability->cooldown_ms = 20000.f;
		break;
	case AbilityUpgrade::FireZoneSlowBurn:
		registry.fireZoneAbilities.get(player).damage_multiplier = 1.5f;
		break;
	case AbilityUpgrade::FireZoneWildfire:
		registry.fireZoneAbilities.get(player).damage_multiplier = 0.75f;
		registry.fireZoneAbilities.get(player).radius *= 1.2f;
		break;
	case AbilityUpgrade::FireZoneRekindle:
		registry.fireZoneAbilities.get(player).radius = 240.f;
		ability->max_charges = 2;
		ability->charges = ability->max_charges;
		ability->cooldown_remaining_ms = 0.f;
		break;
	default:
		// Reject unsupported upgrade values.
		return false;
	}

	ability->cooldown_remaining_ms = std::min(
		ability->cooldown_remaining_ms, ability->cooldown_ms);

	// Record the selection only after its effect has been applied successfully.
	ability->upgrade = upgrade;
	return true;
}

void AbilitySystem::deactivate_ability(Entity player)
{
	if (registry.rageAbilities.has(player)) {
		RageAbility& rage = registry.rageAbilities.get(player);
		if (!rage.stat_bonuses_applied) return;
		if (registry.stats.has(player)) {
			Stats& stats = registry.stats.get(player);
			stats.move_speed -= rage.applied_move_speed_bonus;
			stats.fire_rate -= rage.applied_fire_rate_bonus;
			stats.bullet_speed -= rage.applied_projectile_speed_bonus;
		}

		rage.applied_move_speed_bonus = 0.f;
		rage.applied_fire_rate_bonus = 0.f;
		rage.applied_projectile_speed_bonus = 0.f;
		rage.stat_bonuses_applied = false;
	}

}

void AbilitySystem::refresh_rage_bonuses(Entity player)
{
	if (!registry.rageAbilities.has(player) || !registry.stats.has(player))
		return;

	// Remove only the bonuses from the previous calculation.
	// Permanent stat upgrades earned during Rage are kept.
	deactivate_ability(player);

	RageAbility& rage = registry.rageAbilities.get(player);
	Stats& stats = registry.stats.get(player);

	float fire_multiplier = rage.fire_rate_multiplier;
	float projectile_multiplier = rage.projectile_speed_multiplier;

	if (rage.low_health_boost_multiplier > 0.f &&
		registry.healths.has(player)) {

		const float strength = get_rage_health_strength(
			rage,
			registry.healths.get(player),
			stats
		);

		fire_multiplier +=
			(rage.low_health_boost_multiplier - fire_multiplier) * strength;

		projectile_multiplier +=
			(rage.low_health_boost_multiplier - projectile_multiplier) *
			strength;
	}

	rage.applied_move_speed_bonus =
		stats.move_speed * (rage.movement_speed_multiplier - 1.f);

	rage.applied_fire_rate_bonus =
		stats.fire_rate * (fire_multiplier - 1.f);

	rage.applied_projectile_speed_bonus =
		stats.bullet_speed * (projectile_multiplier - 1.f);

	stats.move_speed += rage.applied_move_speed_bonus;
	stats.fire_rate += rage.applied_fire_rate_bonus;
	stats.bullet_speed += rage.applied_projectile_speed_bonus;

	rage.stat_bonuses_applied = true;
}

void AbilitySystem::on_enemy_killed(Entity player)
{
	if (!registry.players.has(player) ||
		!registry.healths.has(player) || registry.deathTimers.has(player) ||
		registry.healths.get(player).current_hp <= 0.f)
		return;

	// Double Shot's passive healing also counts normal weapon kills.
	// This callback runs once when the world processes each defeated enemy.
	if (registry.bigBulletAbilities.has(player) && registry.stats.has(player)) {
		const BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player);
		if (big_bullet.upgrade == AbilityUpgrade::BigBulletDoubleShot &&
			big_bullet.kill_heal_ratio > 0.f) {
			Health& health = registry.healths.get(player);
			const float max_hp = registry.stats.get(player).max_health;
			health.current_hp = std::min(
				max_hp, health.current_hp + max_hp * big_bullet.kill_heal_ratio
			);
		}
	}

	if (!registry.rageAbilities.has(player))
		return;

	RageAbility& rage = registry.rageAbilities.get(player);
	if (rage.effect_remaining_ms <= 0.f)
		return;

	// Kills extend an active Rage; they never restart an expired one.
	rage.effect_remaining_ms += rage.kill_extension_ms;

	if (rage.effect_max_ms > 0.f) {
		const float time_left_before_cap = std::max(
			0.f, rage.effect_max_ms - rage.effect_elapsed_ms
		);
		rage.effect_remaining_ms = std::min(
			rage.effect_remaining_ms, time_left_before_cap
		);
	}
}

bool AbilitySystem::activate_big_bullet(Entity player,
	GLFWwindow* window, RenderSystem* renderer)
{
	BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player);

	// Make sure the player has everything needed to fire.
	if (!registry.motions.has(player) || !registry.stats.has(player) ||
		window == nullptr || renderer == nullptr)
		return false;

	const Motion& motion = registry.motions.get(player);
	const Stats& stats = registry.stats.get(player);

	vec2 direction = cursor_world_position(window, *renderer) - motion.position;
	const float length = glm::length(direction);

	if (length < 0.0001f)
		return false;

	direction /= length;

	// Calculate the projectile using the player's stats and upgrade settings.
	// The equipped weapon doesn't change Big Bullet.
	const float bullet_size = stats.bullet_size *
		big_bullet.projectile_size_multiplier;

	const float bullet_speed = stats.bullet_speed *
		big_bullet.projectile_speed_multiplier;

	const float bullet_damage = stats.damage *
		big_bullet.projectile_damage_multiplier;
	const int hits_remaining = stats.max_bullet_hits < 0.f ? -1 :
		std::max(1, static_cast<int>(std::floor(stats.max_bullet_hits * big_bullet.projectile_pierce_multiplier)));

	if (bullet_size <= 0.f || bullet_speed <= 0.f)
		return false;

	// Create the first projectile.
	fire_big_bullet_projectile(player, direction,
		bullet_speed, bullet_damage, bullet_size, hits_remaining);

	if (big_bullet.upgrade == AbilityUpgrade::BigBulletDoubleShot) {
		// Both shots use the same size and damage.
		// The second shot fires after a short delay.
		big_bullet.second_shot_pending = true;
		big_bullet.second_shot_just_queued = true;
		big_bullet.second_shot_remaining_ms = 350.f;
		big_bullet.second_shot_direction = direction;
		big_bullet.second_shot_size = bullet_size;
		big_bullet.second_shot_speed = bullet_speed;
		big_bullet.second_shot_damage = bullet_damage;
		big_bullet.second_shot_hits = hits_remaining;
	}

	return true;
}

bool AbilitySystem::activate_ability(Entity player, GLFWwindow* window, RenderSystem* renderer, bool alternate_cast)
{
	if (!registry.stats.has(player) ||
		!registry.healths.has(player) || registry.deathTimers.has(player) ||
		registry.healths.get(player).current_hp <= 0.f)
		return false;

	// Reuse the shared helper to find whichever ability the player has equipped.
	Ability* ability = get_ability(player);

	if (!ability)
		return false;

	const bool recovery_heal = alternate_cast && registry.shieldAbilities.has(player) &&
		ability->upgrade == AbilityUpgrade::ShieldRecovery;

	// Kills can finish the cooldown before the burst ends.
	// Finish the queued shot before accepting another cast.
	if (registry.bigBulletAbilities.has(player) &&
		registry.bigBulletAbilities.get(player).second_shot_pending)
		return false;

	if (ability->max_charges > 1) {
		if (ability->charges <= 0)
			return false;
	}
	else if (ability->cooldown_remaining_ms > 0.f && !recovery_heal) {
		return false;
	}

	// A long kill streak can outlast Rage's cooldown. Wait to end before able to recast.
	if (registry.rageAbilities.has(player) &&
		ability->effect_remaining_ms > 0.f)
		return false;

	// Shift uses Recovery's healing action instead of generating shield.
	if (recovery_heal) {

		ShieldAbility& shield = registry.shieldAbilities.get(player);
		if (shield.shield_per_heal_hp <= 0.f)
			return false;

		Health& health = registry.healths.get(player);
		const Stats& stats = registry.stats.get(player);

		const float missing_hp =
			std::max(0.f, stats.max_health - health.current_hp);

		const float healing = std::min(
			missing_hp,
			shield.shield_hp / shield.shield_per_heal_hp
		);

		if (healing <= 0.f)
			return false;

		health.current_hp = std::min(
			stats.max_health,
			health.current_hp + healing
		);

		shield.shield_hp = std::max(0.f, shield.shield_hp - healing * shield.shield_per_heal_hp);
		return true;
	}

	// Deactivate ability before applying ability effects
	deactivate_ability(player);

	if (registry.shieldAbilities.has(player)) {
		ShieldAbility& shield = registry.shieldAbilities.get(player);

		const Stats& stats = registry.stats.get(player);
		const Player& progression = registry.players.get(player);
		const float bonus_health = progression.bonus_max_health(stats.max_health);
		constexpr float bonus_health_gain_ratio = 0.05f;
		float shield_gain = shield.shield_gain + bonus_health_gain_ratio * bonus_health;

		if (shield.low_health_gain > 0.f) {
			// Scale from the normal gain at full HP to the maximum gain
			// at 40% HP or below.
			const float health_ratio =
				registry.healths.get(player).current_hp /
				std::max(1.f, stats.max_health);

			const float strength = std::clamp(
				(1.f - health_ratio) /
				std::max(0.0001f, 1.f - shield.gain_peak_health_ratio),
				0.f,
				1.f
			);

			constexpr float full_health_bonus_gain_ratio = 0.10f;
			constexpr float low_health_bonus_gain_ratio = 0.20f;
			const float base_gain = shield.shield_gain + full_health_bonus_gain_ratio * bonus_health;
			const float max_gain = shield.low_health_gain + low_health_bonus_gain_ratio * bonus_health;
			shield_gain = base_gain + (max_gain - base_gain) * strength;
		}

		shield.shield_hp = std::min(shield.shield_hp + shield_gain, shield.capacity(progression, stats.max_health));
	}
	else if (registry.rageAbilities.has(player)) {
		RageAbility& rage = registry.rageAbilities.get(player);

		refresh_rage_bonuses(player);

		rage.effect_remaining_ms = rage.activation_duration_ms;
		rage.effect_elapsed_ms = 0.f;
	}
	else if (registry.bigBulletAbilities.has(player)) {
		// Keep Big Bullet's activation logic separate from the other abilities.
		if (!activate_big_bullet(player, window, renderer))
			return false;
	}
	else if (registry.shockwaveAbilities.has(player)) {
		if (!registry.motions.has(player)) return false;
		auto& shockwave = registry.shockwaveAbilities.get(player);
		vec2 origin = registry.motions.get(player).position;
		if (shockwave.upgrade == AbilityUpgrade::ShockwaveEpicenter) {
			if (!window || !renderer)
				return false;
			origin = cursor_world_position(window, *renderer);
		}
		createShockwave(origin, shockwave.effect, player);
		if (shockwave.upgrade == AbilityUpgrade::ShockwaveAftershock) {
			shockwave.aftershocks_remaining = aftershock_count;
			shockwave.time_to_aftershock_ms = aftershock_interval_ms;
		}
	}
	else if (registry.fireZoneAbilities.has(player)) {
		if (!window || !renderer || !registry.players.has(player))
			return false;

		const FireZoneAbility& fire = registry.fireZoneAbilities.get(player);
		constexpr float radius_bonus_per_level = 0.02f;
		const int levels_gained = std::max(0, registry.players.get(player).level - 1);
		const float radius = fire.radius * (1.f + radius_bonus_per_level * levels_gained);
		const float damage = registry.stats.get(player).damage * fire.damage_multiplier;
		const vec2 center = cursor_world_position(window, *renderer);
		const Entity zone = createFireZone(center, radius);
		if (fire.upgrade == AbilityUpgrade::FireZoneSlowBurn) {
			registry.fireZones.get(zone).burn = FireZoneBurn{ player, radius, damage };
		}
		else if (fire.upgrade == AbilityUpgrade::FireZoneWildfire) {
			registry.fireZones.get(zone).burn = FireZoneBurn{ player, radius, damage, 4, 1000.f, 100.f, 10 };
		}
		else {
			damage_fire_zone_enemies(center, radius, damage, player);
			if (fire.upgrade == AbilityUpgrade::FireZoneRekindle &&
				registry.motions.has(player) && glm::distance(registry.motions.get(player).position, center) <= radius) {
				Health& health = registry.healths.get(player);
				const float max_hp = registry.stats.get(player).max_health;
				health.current_hp = std::min(max_hp, health.current_hp + 0.10f * max_hp);
			}
		}
	}
	else {
		return false;
	}

	// The first spent charge starts the timer. Later casts keep its progress.
	if (ability->charges == ability->max_charges)
		ability->cooldown_remaining_ms = ability->cooldown_ms;
	if (ability->max_charges > 1)
		--ability->charges;
	return true;
}
