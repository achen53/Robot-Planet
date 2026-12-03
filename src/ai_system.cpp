// internal
#include "ai_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "weapon_system.hpp"
#include <cmath>
#include <glm/geometric.hpp>
#include <array>
#include <algorithm>
#include <random>
#include <glm/trigonometric.hpp>
#include <world_init.hpp>
#include "vector_field.hpp"
#include "boids.hpp"
// #include "damage_system.hpp"
#include "map_generation_system.hpp"
#include "spatial_grid.hpp"
#include "enemy_init.hpp"
#include "particle_system.hpp"
#include "visual_theme.hpp"
#include "food_boss_layout.hpp"
#include "classic_boss_layout.hpp"
#include "classic_enemy_art.hpp"
#include "food_enemy_art.hpp"

namespace
{
	constexpr float boss_return_to_center_ms = 2000.f;
	constexpr float boss_attack_period_ms = 15000.f;
	constexpr float boss_attack_health_loss_fraction = 0.15f;
	constexpr float boss_empowered_health_fraction = 0.50f;
	// constexpr float boss_melee_range = 145.f;

	namespace boss_attack
	{
		// Fan volleys
		constexpr int fan_bullet_count = 5;
		constexpr float fan_bullet_spacing_degrees = 18.f;
		constexpr float fan_bullet_size = 20.f;
		constexpr float fan_bullet_speed = 250.f;
		constexpr float fan_bullet_damage = 12.f;
		constexpr std::array<float, 3> fan_volley_lead_seconds = { 0.f, 0.25f, 0.5f };
		constexpr int fan_volley_count = static_cast<int>(fan_volley_lead_seconds.size());
		constexpr float fan_volley_interval_ms = 300.f;
		constexpr float fan_burst_cooldown_ms = 1000.f;
		constexpr float fan_initial_cooldown_ms = 2000.f;

		// Rotating bullet walls
		constexpr int wall_direction_count = 4;
		constexpr float wall_fire_interval_ms = 200.f;
		constexpr float wall_bullet_speed = 125.f;
		constexpr float wall_rotation_deg_per_second = 12.f;
		constexpr float wall_bullet_size = 45.f;
		constexpr float wall_bullet_damage = 66.f;

		// Homing missiles
		constexpr float missile_speed = 1000.f / 3.f;
		constexpr float missile_size = 20.f;
		constexpr float missile_damage = 24.f;
		constexpr float missile_windup_ms = 3000.f; // Time to build the walls before the first missile
		constexpr float missile_fire_interval_ms = 800.f;
		constexpr float missile_lifetime_ms = 8000.f;
		constexpr float missile_lock_distance = 130.f; // Fly straight inside this distance
		constexpr float missile_steering_response_ms = 1000.f;
		constexpr float missile_cannon_offset_fraction = 0.43f;

		// Inward shots during the fixed orbit
		constexpr float orbit_entry_ms = 2000.f;
		constexpr float orbit_radius = map_generation::structure3_room_radius - 150.f;
		constexpr float orbit_rotation_deg_per_second = 36.f;
		constexpr float orbit_fire_interval_ms = 450.f;
		constexpr int orbit_bullet_count = 5;
		constexpr float orbit_bullet_spacing_degrees = 12.f;
		constexpr float orbit_bullet_speed = 250.f;
		constexpr float orbit_bullet_size = 20.f;
		constexpr float orbit_bullet_damage = 12.f;

		// Pillars in empowered phases
		constexpr float pillar_size = map_generation::tile_size;
		constexpr float pillar_wall_clearance = map_generation::tile_size;
		constexpr float pillar_max_health = 80.f;
		constexpr float pillar_radius = map_generation::structure3_room_radius -
			pillar_wall_clearance - pillar_size / 2.f;

		// Fan phase: all pillars rotate their firing angle on each volley.
		constexpr float pillar_fan_interval_ms = 400.f;
		constexpr float pillar_fan_bullet_speed = 180.f;
		constexpr float pillar_fan_bullet_size = 14.f;
		constexpr float pillar_fan_bullet_damage = 7.2f;
		constexpr float pillar_fan_spiral_step_degrees = 30.f;

		// Homing phase: one pillar fires a slow inward fan at a time.
		constexpr float pillar_homing_interval_ms = 1100.f;
		constexpr int pillar_homing_bullet_count = 3;
		constexpr float pillar_homing_bullet_spacing_degrees = 15.f;
		constexpr float pillar_homing_bullet_speed = 140.f;
		constexpr float pillar_homing_bullet_size = 20.f;
		constexpr float pillar_homing_bullet_damage = 14.4f;

		// Orbit phase: warn the next pillar before it fires inward.
		constexpr float pillar_orbit_trigger_degrees = 45.f;
		constexpr float pillar_orbit_warning_ms = 100.f;
		constexpr int pillar_orbit_bullet_count = 4;
		constexpr float pillar_orbit_bullet_spacing_degrees = 12.f;
		constexpr float pillar_orbit_bullet_speed = 260.f;
		constexpr float pillar_orbit_bullet_size = 16.f;
		constexpr float pillar_orbit_bullet_damage = 9.6f;

		// Reactor overload: opposite pillars alternate inward fans.
		constexpr float overload_entry_ms = 2000.f;
		constexpr float overload_duration_ms = 25000.f;
		constexpr float overload_volley_interval_ms = 1100.f;
		constexpr int overload_bullet_count = 5;
		constexpr float overload_fan_arc_degrees = 72.f;
		constexpr std::array<float, 3> overload_volley_rotation_degrees = { 0.f, 6.f, -6.f };
		constexpr float overload_bullet_spacing_degrees =
			overload_fan_arc_degrees / std::max(1, overload_bullet_count - 1);
		constexpr float overload_bullet_speed = 100.f;
		constexpr float overload_bullet_size = 15.f;
		constexpr float overload_bullet_damage = 16.f;
	}

	constexpr std::size_t bossAttackIndex(AttackType attack)
	{
		return static_cast<std::size_t>(attack);
	}

	bool shouldSwitchBossAttack(Entity boss, const BossBehavior& behavior)
	{
		const float current_hp = registry.healths.get(boss).current_hp;
		const float max_hp = registry.stats.get(boss).max_health;
		const bool reached_empowered_threshold = !behavior.empowered && current_hp <= max_hp * boss_empowered_health_fraction;
		const float health_lost = behavior.attack_phase_start_hp - current_hp;
		return reached_empowered_threshold || behavior.attack_phase_elapsed_ms >= boss_attack_period_ms ||
			health_lost >= max_hp * boss_attack_health_loss_fraction;
	}

	vec2 orbitDirection(float angle)
	{
		return { std::cos(angle), std::sin(angle) };
	}

	float bossOrbitRadius(const BossBehavior& behavior)
	{
		return behavior.empowered ? boss_attack::orbit_radius - map_generation::tile_size : boss_attack::orbit_radius;
	}

	void restoreBossPillars(BossBehavior& behavior, AttackType attack)
	{
		static const std::array<vec2, BossBehavior::pillar_count> directions = {
			vec2(1.f, 0.f), vec2(0.f, 1.f),
			vec2(-1.f, 0.f), vec2(0.f, -1.f)
		};

		// Give each Food Planet tower a consistent sauce type.
		static const std::array<TEXTURE_ASSET_ID,
			BossBehavior::pillar_count> food_pillar_textures = {
			TEXTURE_ASSET_ID::FOOD_PILLAR_KETCHUP,
			TEXTURE_ASSET_ID::FOOD_PILLAR_MUSTARD,
			TEXTURE_ASSET_ID::FOOD_PILLAR_MAYO,
			TEXTURE_ASSET_ID::FOOD_PILLAR_BBQ
		};

		const vec2 center =
			map_generation::structure_room_centers[2];

		for (std::size_t i = 0; i < directions.size(); ++i) {

			auto& pillar = behavior.pillars[i];

			if (!pillar || !registry.healths.has(*pillar)) {

				pillar = createBossPillar(
					center + directions[i] * boss_attack::pillar_radius,
					boss_attack::pillar_size,
					boss_attack::pillar_max_health
				);

				// Change only the Food Planet tower artwork.
				if (visual_theme::isFoodPlanet()) {

					RenderRequest& sprite =
						registry.renderRequests.get(*pillar);

					sprite.used_texture = food_pillar_textures[i];

					// Keep the decorative sauce below the player.
					sprite.layer = -1;
				}
			}
		}

		behavior.pillars_ready_for_phase = true;

		behavior.pillar_fire_cooldown_ms =
			attack == AttackType::Burst
			? boss_attack::pillar_fan_interval_ms
			: boss_attack::pillar_homing_interval_ms;

		behavior.pillar_spiral_degrees = 0.f;
		behavior.next_pillar_index = 0;
	}

	bool isPillarAlive(const std::optional<Entity>& pillar)
	{
		return pillar && registry.healths.has(*pillar) && registry.healths.get(*pillar).current_hp > 0.f;
	}

	bool tryFirePillarShot(const std::optional<Entity>& pillar, float offset_degrees, float speed, float damage, float size)
	{
		if (!isPillarAlive(pillar))
			return false;

		const vec2 position = registry.motions.get(*pillar).position;
		const vec2 inward = map_generation::structure_room_centers[2] - position;
		const float angle = std::atan2(inward.y, inward.x) + glm::radians(offset_degrees);
		const Entity bullet = createProjectile(ProjectileOwner::Enemy, position, orbitDirection(angle) * speed, damage, size);
		registry.projectiles.get(bullet).shooter = *pillar;
		return true;
	}

	void clearEnemyProjectiles()
	{
		for (std::size_t i = registry.projectiles.entities.size(); i > 0; --i) {
			const Entity projectile = registry.projectiles.entities[i - 1];
			if (registry.projectiles.get(projectile).owner == ProjectileOwner::Enemy)
				registry.remove_all_components_of(projectile);
		}
	}

	void updateBossOverload(Entity boss, Entity player, BossBehavior& behavior, float elapsed_ms)
	{
		const vec2 center = map_generation::structure_room_centers[2];
		if (behavior.overload_radius <= 0.f) {
			behavior.overload_radius = boss_attack::pillar_radius;
			behavior.overload_entry_remaining_ms = boss_attack::overload_entry_ms;
			behavior.return_start = registry.motions.get(boss).position;
			behavior.overload_player_start = registry.motions.get(player).position;
			behavior.overload_player_destination = center + behavior.clamp_overload_offset(
				behavior.overload_player_start - center, 2.f * map_generation::tile_size);
			behavior.orbit_warning_pillar.reset();
			registry.motions.get(player).velocity = vec2(0.f);
			registry.colliders.remove(boss);
			clearEnemyProjectiles();
			restoreBossPillars(behavior, AttackType::Overload);
			behavior.pillar_fire_cooldown_ms = 0.f;
			return;
		}

		if (behavior.overload_entry_remaining_ms > 0.f) {
			const float entry_ms = std::min(behavior.overload_entry_remaining_ms, elapsed_ms);
			behavior.overload_entry_remaining_ms -= entry_ms;
			elapsed_ms -= entry_ms;
			const float progress = 1.f - behavior.overload_entry_remaining_ms / boss_attack::overload_entry_ms;
			registry.motions.get(boss).position = glm::mix(behavior.return_start, center, progress);

			Motion& player_motion = registry.motions.get(player);
			player_motion.position = glm::mix(behavior.overload_player_start, behavior.overload_player_destination, progress);
			player_motion.velocity = vec2(0.f);
			if (behavior.overload_entry_remaining_ms > 0.f)
				return;

			behavior.overload_remaining_ms = boss_attack::overload_duration_ms;
		}

		behavior.overload_remaining_ms = std::max(0.f, behavior.overload_remaining_ms - elapsed_ms);
		if (behavior.overload_remaining_ms <= 0.f) {
			registry.healths.get(boss).current_hp = 0.f;
			clearEnemyProjectiles();
			return;
		}

		behavior.pillar_fire_cooldown_ms -= elapsed_ms;
		if (behavior.pillar_fire_cooldown_ms > 0.f)
			return;

		behavior.pillar_fire_cooldown_ms += boss_attack::overload_volley_interval_ms;
		const bool final_volley = behavior.overload_remaining_ms <=
			behavior.pillar_fire_cooldown_ms + boss_attack::overload_volley_interval_ms;
		const std::size_t volley = behavior.overload_volley_index++;
		const std::size_t first = volley % 2;
		const auto& rotations = boss_attack::overload_volley_rotation_degrees;
		const float rotation = rotations[volley % rotations.size()];
		for (const std::size_t index : { first, first + 2 }) {
			const auto& pillar = behavior.pillars[index];
			for (int i = 0; i < boss_attack::overload_bullet_count; ++i) {
				const float offset = rotation + (i - (boss_attack::overload_bullet_count - 1) / 2.f) *
					boss_attack::overload_bullet_spacing_degrees;
				tryFirePillarShot(pillar, offset, boss_attack::overload_bullet_speed,
					boss_attack::overload_bullet_damage, boss_attack::overload_bullet_size);
			}
			if (final_volley && pillar && registry.healths.has(*pillar)) {
				registry.healths.get(*pillar).current_hp = 0.f;
				particle_system.explode(registry.motions.get(*pillar).position, 1.5f);
			}
		}
	}

	void updateBossPillarAttacks(BossBehavior& behavior, AttackType attack, float elapsed_ms)
	{
		if (attack != AttackType::Burst && attack != AttackType::GuidedMissile)
			return;

		behavior.pillar_fire_cooldown_ms -= elapsed_ms;
		if (behavior.pillar_fire_cooldown_ms > 0.f)
			return;

		if (attack == AttackType::Burst) {
			behavior.pillar_fire_cooldown_ms = boss_attack::pillar_fan_interval_ms;
			for (const auto& pillar : behavior.pillars)
				tryFirePillarShot(pillar, behavior.pillar_spiral_degrees, boss_attack::pillar_fan_bullet_speed,
					boss_attack::pillar_fan_bullet_damage, boss_attack::pillar_fan_bullet_size);
			behavior.pillar_spiral_degrees = std::fmod(
				behavior.pillar_spiral_degrees + boss_attack::pillar_fan_spiral_step_degrees, 360.f);
			return;
		}

		behavior.pillar_fire_cooldown_ms = boss_attack::pillar_homing_interval_ms;
		for (std::size_t i = 0; i < behavior.pillars.size(); ++i) {
			const auto& pillar = behavior.pillars[behavior.next_pillar_index];
			behavior.next_pillar_index = (behavior.next_pillar_index + 1) % behavior.pillars.size();
			if (!isPillarAlive(pillar))
				continue;

			for (int shot = 0; shot < boss_attack::pillar_homing_bullet_count; ++shot) {
				const float offset = (shot - (boss_attack::pillar_homing_bullet_count - 1) / 2.f) *
					boss_attack::pillar_homing_bullet_spacing_degrees;
				tryFirePillarShot(pillar, offset, boss_attack::pillar_homing_bullet_speed,
					boss_attack::pillar_homing_bullet_damage, boss_attack::pillar_homing_bullet_size);
			}
			break;
		}
	}

	void updateOrbitPillarAttack(BossBehavior& behavior, float previous_angle, float elapsed_ms)
	{
		if (behavior.orbit_warning_pillar) {
			behavior.orbit_pillar_warning_ms -= elapsed_ms;
			if (behavior.orbit_pillar_warning_ms > 0.f)
				return;

			const float spacing = boss_attack::pillar_orbit_bullet_spacing_degrees;
			for (int i = 0; i < boss_attack::pillar_orbit_bullet_count; ++i) {
				const float offset = (i - (boss_attack::pillar_orbit_bullet_count - 1) / 2.f) * spacing;
				if (!tryFirePillarShot(behavior.orbit_warning_pillar, offset, boss_attack::pillar_orbit_bullet_speed,
					boss_attack::pillar_orbit_bullet_damage, boss_attack::pillar_orbit_bullet_size))
					break;
			}
			behavior.orbit_warning_pillar.reset();
		}

		const float quarter_turn = glm::radians(90.f);
		const float warning_angle = glm::radians(boss_attack::pillar_orbit_trigger_degrees);
		const int previous_pillar = static_cast<int>(std::floor((previous_angle + warning_angle) / quarter_turn));
		const int next_pillar = static_cast<int>(std::floor((behavior.orbit_angle + warning_angle) / quarter_turn));
		if (next_pillar == previous_pillar)
			return;

		const int index = (next_pillar % BossBehavior::pillar_count + BossBehavior::pillar_count) % BossBehavior::pillar_count;
		const auto& pillar = behavior.pillars[index];
		if (isPillarAlive(pillar)) {
			behavior.orbit_warning_pillar = pillar;
			behavior.orbit_pillar_warning_ms = boss_attack::pillar_orbit_warning_ms;
		}
	}

	void restoreBossCollider(Entity boss, BossBehavior& behavior)
	{
		registry.colliders.emplace(boss, std::move(behavior.return_collider));
		spatial_grid.registerEntity(boss, EntityType::Dynamic);
	}

	void beginBossSwitch(Entity boss, BossBehavior& behavior, AttackType next)
	{
		Motion& motion = registry.motions.get(boss);
		motion.velocity = { 0.f, 0.f };
		behavior.attack_phase_elapsed_ms = 0.f;
		behavior.attack_phase_start_hp = registry.healths.get(boss).current_hp;
		if (behavior.attack_phase_start_hp <= registry.stats.get(boss).max_health * boss_empowered_health_fraction)
			behavior.empowered = true;
		behavior.pillars_ready_for_phase = false;
		behavior.orbit_warning_pillar.reset();
		behavior.burst_fire_timer_ms = 0.f;

		if (next == AttackType::Burst) {
			behavior.spread_entry_remaining_ms = BossBehavior::spread_switch_duration_ms;
			behavior.projectile_cooldown_ms = 0.f;
			behavior.bursts_remaining = 0;
			return;
		}

		behavior.return_start = motion.position;
		behavior.return_collider = std::move(registry.colliders.get(boss));
		registry.colliders.remove(boss);

		if (next == AttackType::BurstRetract) {
			behavior.burst_retract_elapsed_ms = 0.f;
			behavior.next_wall_volley_ms = 0.f;
			return;
		}

		const vec2 offset = motion.position - map_generation::structure_room_centers[2];
		const float quarter_turn = glm::radians(90.f);
		behavior.orbit_angle = glm::dot(offset, offset) < 0.001f
			? 2.f * quarter_turn
			: std::round(std::atan2(offset.y, offset.x) / quarter_turn) * quarter_turn;
		behavior.orbit_entry_remaining_ms = boss_attack::orbit_entry_ms;
		behavior.orbit_fire_cooldown_ms = 0.f;
	}

	std::vector<Transition> bossAttackTransitions(AttackType first, AttackType second)
	{
		return {
			{
				[first](Entity boss) {
					BossBehavior& behavior = registry.bossBehaviours.get(boss);
					if (!shouldSwitchBossAttack(boss, behavior))
						return false;
					static std::mt19937 random_engine(std::random_device{}());
					if (!std::bernoulli_distribution(0.5)(random_engine))
						return false;
					beginBossSwitch(boss, behavior, first);
					return true;
				},
				bossAttackIndex(first)
			},
			{
				[second](Entity boss) {
					BossBehavior& behavior = registry.bossBehaviours.get(boss);
					if (!shouldSwitchBossAttack(boss, behavior))
						return false;
					beginBossSwitch(boss, behavior, second);
					return true;
				},
				bossAttackIndex(second)
			}
		};
	}
}

AISystem::AISystem() :
	movement_fsms{ {
			// Basic
			{
				{
					chaseWithBoids
				},
			},
	// Ranged
	rangedFSM(ENEMY_CONSTANTS.ranged_target_distance, ENEMY_CONSTANTS.ranged_bias_strength, ENEMY_CONSTANTS.ranged_search_radius),
	// Dasher: chase, slow and aim, dash, brake and turn, then chase again.
	{
			// Chase
			{
				chaseWithBoids,
				{
					{
						[](Entity enemy) {
							return canSeePlayer(enemy) &&
								glm::length(getVecToPlayer(enemy)) <= ENEMY_CONSTANTS.dasher_trigger_range &&
								isPathToPlayerClear(enemy) && registry.enemies.get(enemy).ms_in_current_movement_state > 250.f;
						},
						1
					}
				}
			},
	// Windup
	{
		[](Entity enemy) {
			DasherBehavior& dasher = registry.dasherBehaviours.get(enemy);

			dasher.dash_direction = getDirToPlayer(enemy);
			registry.motions.get(enemy).angle = std::atan2(dasher.dash_direction.y, dasher.dash_direction.x);
			decelerate(enemy, ENEMY_CONSTANTS.dasher_windup_deceleration);
		},
		{
			{
				// Stopped
				[](Entity enemy) {
					DasherBehavior& dasher = registry.dasherBehaviours.get(enemy);
					if (glm::length(registry.motions.get(enemy).velocity) <= 0.1f) {
						dasher.dash_remaining_ms = ENEMY_CONSTANTS.dasher_dash_ms;
						return true;
					};
					return false;
				},
				2
			}
		}
	},
	// Dash
	{
		[](Entity enemy) {
			DasherBehavior& dasher = registry.dasherBehaviours.get(enemy);

			dasher.dash_remaining_ms -= frame_dt_ms;
			registry.motions.get(enemy).velocity = dasher.dash_direction * ENEMY_CONSTANTS.dasher_dash_speed;
		},
		{
			{
				[](Entity enemy) {
					return registry.dasherBehaviours.get(enemy).dash_remaining_ms <= 0.f;
				},
				3
			}
		}
	},
	// Recover: brake and turn toward the player before chasing again.
	{
		[](Entity enemy) {
			decelerate(enemy, ENEMY_CONSTANTS.dasher_dash_deceleration);
			turnTowardsPlayer(enemy, 3.f);
		},
		{
			{
				// Stopped
				[](Entity enemy) {
					Motion& motion = registry.motions.get(enemy);
					return glm::length(motion.velocity) <= 0.1f && getAngle(getDirToPlayer(enemy),{ glm::cos(motion.angle), glm::sin(motion.angle) }) < 0.1f;
				},
				0
			}
		}
	},
},
// Shielder: flocks with boids until it becomes aware of the player, then sprints at double speed until
// close with a clear path, then chases normally. Loses track of the player: back to flocking.
{
	// Flock
	{
		flock,
		{
			{ [](Entity enemy) { return canSeePlayer(enemy); }, 1 }
		}
	},
	// Sprint
	{
		[](Entity enemy) {
			chase(enemy);
			registry.motions.get(enemy).velocity *= ENEMY_CONSTANTS.shielder_sprint_speed_multiplier;
		},
		{
			{ [](Entity enemy) { return !canSeePlayer(enemy); }, 0 },
			{
				[](Entity enemy) {
					return glm::length(getVecToPlayer(enemy)) <= ENEMY_CONSTANTS.shielder_sprint_end_distance &&
						isPathToPlayerClear(enemy);
				},
				2
			}
		}
	},
	// Chase: ease down from the sprint to move_speed, then keep chasing while aware of the player
	{
		[](Entity enemy) {
			Motion& motion = registry.motions.get(enemy);
			const float move_speed = registry.stats.get(enemy).move_speed;
			// chase() resets the speed to move_speed, so carry over the speed we had.
			const float speed = std::max(glm::length(motion.velocity), move_speed);
			chase(enemy);
			const float chase_speed = glm::length(motion.velocity);
			if (chase_speed > 0.f)
				motion.velocity *= speed / chase_speed;
			decelerate(enemy, ENEMY_CONSTANTS.shielder_deceleration, move_speed);
		},
		{
			{ [](Entity enemy) { return !canSeePlayer(enemy); }, 0 }
		}
	},
},
// Sprayer, Cannoneer, Sniper: same as Ranged with a different preferred distance
rangedFSM(ENEMY_CONSTANTS.sprayer_target_distance, ENEMY_CONSTANTS.sprayer_bias_strength, ENEMY_CONSTANTS.sprayer_search_radius),
rangedFSM(ENEMY_CONSTANTS.cannoneer_target_distance, ENEMY_CONSTANTS.cannoneer_bias_strength, ENEMY_CONSTANTS.cannoneer_search_radius),
rangedFSM(ENEMY_CONSTANTS.sniper_target_distance, ENEMY_CONSTANTS.sniper_bias_strength, ENEMY_CONSTANTS.sniper_search_radius),
// Boss
{
	{
		[](Entity boss) {
			const auto attack = static_cast<AttackType>(registry.enemies.get(boss).current_attack_state);
			if (registry.bossBehaviours.get(boss).holds_position(attack)) {
				registry.motions.get(boss).velocity = { 0.f, 0.f };
			}
			else if (attack != AttackType::BurstRetract) {
				chase(boss);
			}
		}
	},
},
} },
attack_fsms{ {
		// Basic
		{},
		// Ranged
		{ { shootIfPathClear } },
		// Dasher
		{},
		// Shielder
		{},
		// Sprayer, Cannoneer, Sniper
		{ { shootIfPathClear } },
		{ { shootIfPathClear } },
		{ { shootIfPathClear } },
		// Boss
		{
			// Burst
			{
				[this](Entity boss) {
					handleBurstAttack(boss, registry.bossBehaviours.get(boss), frame_dt_ms);
				},
				bossAttackTransitions(AttackType::BurstRetract, AttackType::OrbitEntry)
			},
	// Guided missiles
	{
		[this](Entity boss) {
			handleGuidedMissileAttack(boss, registry.bossBehaviours.get(boss), frame_dt_ms);
		},
	// { tryStartBossMelee, bossAttackIndex(AttackType::Melee) },
	bossAttackTransitions(AttackType::Burst, AttackType::OrbitEntry)
},
// Return to center, then build the bullet walls before firing missiles.
{
	[](Entity boss) {
		BossBehavior& behavior = registry.bossBehaviours.get(boss);
		const float previous_ms = behavior.burst_retract_elapsed_ms;
		behavior.burst_retract_elapsed_ms += frame_dt_ms;
		if (previous_ms < boss_return_to_center_ms) {
			const float progress = std::min(1.f, behavior.burst_retract_elapsed_ms / boss_return_to_center_ms);
			registry.motions.get(boss).position = glm::mix(behavior.return_start,
				map_generation::structure_room_centers[2], progress);
			turnTowardsPlayer(boss, 3.f);
		}

		const float windup_elapsed_ms = behavior.burst_retract_elapsed_ms - boss_return_to_center_ms;
		shootRotatingBossWalls(boss, behavior, windup_elapsed_ms);
	},
	{
		{
			[](Entity boss) {
				BossBehavior& behavior = registry.bossBehaviours.get(boss);
				if (behavior.burst_retract_elapsed_ms < boss_return_to_center_ms + boss_attack::missile_windup_ms)
					return false;

				restoreBossCollider(boss, behavior);
				behavior.missile_cooldown_ms = 0.f;
				return true;
			},
			bossAttackIndex(AttackType::GuidedMissile)
		}
	}
},
// Fire inward while circling the arena.
{
	[this](Entity boss) {
		handleOrbitAttack(boss, registry.bossBehaviours.get(boss), frame_dt_ms);
	},
	bossAttackTransitions(AttackType::Burst, AttackType::BurstRetract)
},
// Move to the nearest cardinal point before the orbit starts.
{
	[](Entity boss) {
		BossBehavior& behavior = registry.bossBehaviours.get(boss);
		behavior.orbit_entry_remaining_ms = std::max(0.f, behavior.orbit_entry_remaining_ms - frame_dt_ms);
		const vec2 outward = orbitDirection(behavior.orbit_angle);
		const vec2 destination = map_generation::structure_room_centers[2] + outward * bossOrbitRadius(behavior);
		Motion& motion = registry.motions.get(boss);
		const float progress = 1.f - behavior.orbit_entry_remaining_ms / boss_attack::orbit_entry_ms;
		motion.position = glm::mix(behavior.return_start, destination, progress);
		motion.angle = std::atan2(-outward.y, -outward.x);
	},
	{
		{
			[](Entity boss) {
				BossBehavior& behavior = registry.bossBehaviours.get(boss);
				if (behavior.orbit_entry_remaining_ms > 0.f)
					return false;

				restoreBossCollider(boss, behavior);
				return true;
			},
			bossAttackIndex(AttackType::Orbit)
		}
	}
},
// Overload updates after the enemy loop so it can restore pillars.
{},
/*
// Melee
{
	handleBossMeleeAttack,
	{
		{
			[](Entity boss) {
				return registry.bossBehaviours.get(boss).melee_hit_anim_ms <= 0.f;
			},
			bossAttackIndex(AttackType::GuidedMissile)
		}
	}
},
*/
},
} }
{
}

vec2 AISystem::getPlayerPos()
{
	const Entity player = registry.players.entities.front();
	return(registry.motions.get(player).position);
}

vec2 AISystem::getVecToPlayer(Entity enemy)
{
	return getPlayerPos() - registry.motions.get(enemy).position;
}

vec2 AISystem::getDirToPlayer(Entity enemy)
{
	const vec2 vec_to_player = getVecToPlayer(enemy);
	const float distance = glm::length(vec_to_player);
	return distance > 0.f ? vec_to_player / distance : vec2(0.f);
}

void AISystem::chase(Entity enemy)
{
	chaseWithBias(enemy, vec2(0.f), 0);
}

void AISystem::chaseWithBias(Entity enemy, vec2 bias, float bias_strength)
{
	Motion& motion = registry.motions.get(enemy);
	vec2 direction = getDirToPlayer(enemy);
	vec2 vecFieldDirection = vector_field.getDirectionToPlayer(enemy);
	motion.angle = std::atan2(direction.y, direction.x);

	if (glm::length(vecFieldDirection) == 0 && isPathToPlayerClear(enemy)) {
		vecFieldDirection = direction;
	}
	vec2 direction_sum = vecFieldDirection + bias * bias_strength;
	const float length = glm::length(direction_sum);
	motion.velocity = length > 0.f
		? direction_sum / length * registry.stats.get(enemy).move_speed
		: vec2(0.f);
}

// Boids (flocking, awareness, alerts) only run in the overworld. Anywhere else (structures, the boss room)
// enemies always chase the player, as if they were aware of them.
static bool isPlayerInOverworld()
{
	if (registry.players.entities.empty())
		return true;
	const Entity player = registry.players.entities.front();
	return !registry.areaStates.has(player) || registry.areaStates.get(player).current == AreaType::Overworld;
}

// Sprites flip left/right by the sign of cos(angle), so a velocity that wobbles around vertical would
// make them flicker. Boids turn toward their velocity at a limited rate, and only change their
// horizontal facing once the velocity points clearly left or right.
static constexpr float boid_turn_rate = 8.f;       // radians per second
static constexpr float boid_flip_dead_zone = 0.3f; // |cos(heading)| needed to flip left/right

static void faceVelocity(Entity enemy, float dt_ms)
{
	Motion& motion = registry.motions.get(enemy);
	const float speed = glm::length(motion.velocity);
	if (speed <= 0.f)
		return;

	vec2 heading = motion.velocity / speed;
	const float current_cos = std::cos(motion.angle);
	if (heading.x * current_cos < 0.f && std::fabs(heading.x) < boid_flip_dead_zone)
		heading.x = std::copysign(0.05f, current_cos); // Keep facing the same side.

	const float target = std::atan2(heading.y, heading.x);
	const float difference = std::atan2(std::sin(target - motion.angle), std::cos(target - motion.angle));
	const float max_step = boid_turn_rate * dt_ms / 1000.f;
	motion.angle += glm::clamp(difference, -max_step, max_step);
}

// Alerting: a boid that notices the player (or gets hit) warns the boids around it.
static constexpr float alert_radius = 200.f;

void AISystem::alertNearbyBoids(Entity enemy)
{
	if (!registry.enemies.has(enemy) || !registry.motions.has(enemy))
		return;
	Enemy& source = registry.enemies.get(enemy);
	// Only an enemy that was unaware alerts. Once aware, it has to lose track of the player (its vision
	// timer running out) before it can alert again.
	if (source.has_player_vision_ms > 0.f)
		return;

	const vec2 position = registry.motions.get(enemy).position;
	std::vector<Entity> nearby;
	spatial_grid.getNearbyDynamicEntities(position, alert_radius, nearby);
	for (Entity other : nearby) {
		if (other == enemy || !registry.boids.has(other) || !registry.enemies.has(other) || !registry.motions.has(other))
			continue;
		const vec2 offset = registry.motions.get(other).position - position;
		if (glm::dot(offset, offset) > alert_radius * alert_radius)
			continue;
		Enemy& alerted = registry.enemies.get(other);
		alerted.has_player_vision_ms = std::max(alerted.has_player_vision_ms, Enemy::player_vision_memory_ms);
	}
}

void AISystem::notifyAwareOfPlayer(Entity enemy)
{
	if (!registry.enemies.has(enemy))
		return;
	alertNearbyBoids(enemy); // Before refreshing the timer, so it only alerts when it was unaware.
	registry.enemies.get(enemy).has_player_vision_ms = Enemy::player_vision_memory_ms;
}

bool AISystem::canSeePlayer(Entity enemy)
{
	return registry.enemies.has(enemy) && registry.enemies.get(enemy).has_player_vision_ms > 0.f;
}

void AISystem::updatePlayerAwareness(Entity enemy)
{
	if (registry.players.entities.empty() || !registry.motions.has(enemy) || !registry.enemies.has(enemy))
		return;

	// Outside the overworld enemies are always aware of the player. They still show a '!' once, when they
	// first become aware, and never a '?'.
	if (!isPlayerInOverworld()) {
		Enemy& enemy_component = registry.enemies.get(enemy);
		enemy_component.alert_icon_ms = std::max(0.f, enemy_component.alert_icon_ms - frame_dt_ms);
		enemy_component.has_player_vision_ms = Enemy::player_vision_memory_ms;
		if (!enemy_component.was_aware_of_player) {
			enemy_component.alert_icon = AlertIcon::Exclamation;
			enemy_component.alert_icon_ms = Enemy::alert_icon_duration_ms;
			enemy_component.was_aware_of_player = true;
		}
		return;
	}
	const vec2 position = registry.motions.get(enemy).position;
	const vec2 to_player = getPlayerPos() - position;
	Enemy& enemy_component = registry.enemies.get(enemy);
	enemy_component.alert_icon_ms = std::max(0.f, enemy_component.alert_icon_ms - frame_dt_ms);
	const float sight_radius = enemy_component.sight_radius;
	const bool visible = glm::dot(to_player, to_player) <= sight_radius * sight_radius &&
		spatial_grid.isSegmentClear(position, getPlayerPos());
	// Seeing the player refreshes the memory. Out of sight it counts down, and the enemy keeps acting as
	// if it can see the player until it runs out.
	if (visible)
		notifyAwareOfPlayer(enemy);
	else
		enemy_component.has_player_vision_ms = std::max(0.f, enemy_component.has_player_vision_ms - frame_dt_ms);

	// Show a '!' when the enemy becomes aware of the player (by sight, a hit or an alert) and a '?' when
	// its vision runs out. The '!' can't repeat until the vision has run out.
	const bool aware = enemy_component.has_player_vision_ms > 0.f;
	if (aware != enemy_component.was_aware_of_player) {
		enemy_component.alert_icon = aware ? AlertIcon::Exclamation : AlertIcon::Question;
		enemy_component.alert_icon_ms = Enemy::alert_icon_duration_ms;
		enemy_component.was_aware_of_player = aware;
	}
}

void AISystem::flock(Entity enemy)
{
	if (!registry.boids.has(enemy) || !isPlayerInOverworld()) {
		chase(enemy);
		return;
	}

	steerBoid(enemy, frame_dt_ms);
	faceVelocity(enemy, frame_dt_ms);
}

void AISystem::chaseWithBoids(Entity enemy)
{
	if (canSeePlayer(enemy))
		chase(enemy);
	else
		flock(enemy);
}

// Chase until in range with a clear shot, then back off to hold target_distance and shoot.
// Goes back to chasing once farther than ranged_chase_distance_ratio * target_distance or without a clear shot,
// but only after knockback has settled.
FSM AISystem::rangedFSM(float target_distance, float bias_strength, int search_radius)
{
	return {
		{
			[bias_strength, search_radius](Entity enemy) {
				if (canSeePlayer(enemy))
					chaseWithBias(enemy, getFiringBias(enemy, getBulletWidth(enemy), search_radius), bias_strength);
				else
					flock(enemy);
			},
			{
				{
					[target_distance](Entity enemy) {
						return glm::length(getVecToPlayer(enemy)) <= target_distance && isPathToPlayerClear(enemy) && registry.enemies.get(enemy).ms_in_current_movement_state > 500.f;
					},
					1
				}
			}
		},
		{
			[target_distance](Entity enemy) { maintainDistance(enemy, target_distance); },
			{
				{
					[target_distance](Entity enemy) {
			// Wait for recoil/knockback to finish before going back to chasing.
			if (registry.knockbacks.has(enemy) &&
				glm::length(registry.knockbacks.get(enemy).velocity) > ENEMY_CONSTANTS.knockback_settle_speed)
				return false;
			return glm::length(getVecToPlayer(enemy)) > target_distance * ENEMY_CONSTANTS.ranged_chase_distance_ratio || !isPathToPlayerClear(enemy);
		},
		0
	}
}
}
	};
}
void AISystem::maintainDistance(Entity enemy, float target_distance)
{
	Motion& motion = registry.motions.get(enemy);
	vec2 direction = getVecToPlayer(enemy);
	float distance = glm::length(direction);
	if (distance <= 0.f)
		return;

	motion.angle = std::atan2(direction.y, direction.x);
	if (distance < target_distance) {
		motion.velocity = -direction / distance * registry.stats.get(enemy).move_speed * 0.7f; // Runs aways slightly slower
	}
	else {
		motion.velocity = { 0.f, 0.f };
	}
}

// Turn rate is radians per second. Turns the sprite, not the velocity
void AISystem::turnTowardsPlayer(Entity enemy, float turn_rate)
{
	Motion& motion = registry.motions.get(enemy);
	vec2 direction = getVecToPlayer(enemy);
	if (direction.x == 0.f && direction.y == 0.f)
		return;

	float target_angle = std::atan2(direction.y, direction.x);
	float angle_diff = target_angle - motion.angle;

	while (angle_diff > M_PI)  angle_diff -= 2 * M_PI;
	while (angle_diff < -M_PI) angle_diff += 2 * M_PI;

	float max_step = turn_rate * (frame_dt_ms / 1000.f);
	motion.angle += std::clamp(angle_diff, -max_step, max_step);
}

// True if a bullet fired from the enemy's centre straight at the player would not touch a wall.
bool AISystem::isPathToPlayerClear(Entity enemy) {
	if (!registry.motions.has(enemy))
		return false;
	return hasLineOfSightFrom(registry.motions.get(enemy).position, getBulletWidth(enemy));
}

bool AISystem::hasLineOfSightFrom(vec2 from, float width)
{
	if (registry.players.entities.empty())
		return false;

	const vec2 to = getPlayerPos();
	const vec2 delta = to - from;
	const float distance = glm::length(delta);

	// The projectile sweeps a strip `width` wide along the line. Walls are larger than the strip,
	// so any wall touching it crosses one of its two edges: testing the edges is enough.
	if (width <= 0.f || distance <= 0.f)
		return spatial_grid.isSegmentClear(from, to);
	const vec2 offset = vec2(-delta.y, delta.x) / distance * (width * 0.5f);
	return spatial_grid.isSegmentClear(from + offset, to + offset) &&
		spatial_grid.isSegmentClear(from - offset, to - offset);
}

vec2 AISystem::getFiringBias(Entity enemy, float bullet_width, int radius)
{
	if (registry.players.entities.empty() || !registry.motions.has(enemy))
		return vec2(0.f);

	const vec2 enemy_position = registry.motions.get(enemy).position;
	// Already has a shot: nothing to correct.
	if (hasLineOfSightFrom(enemy_position, bullet_width))
		return vec2(0.f);

	// Firing cells may not be closer to the player than the enemy is now, so the bias moves the
	// enemy sideways or back to get an angle, never in toward melee range.
	const vec2 player_position = getPlayerPos();
	const float enemy_distance_squared = glm::dot(
		player_position - enemy_position, player_position - enemy_position);

	const GridPosition enemy_cell = spatial_grid.worldToGridPosition(enemy_position);

	// Search outward in square rings of cells around the enemy and stop at the first ring that has
	// a firing cell, so nearer cells always win and far rays are only cast when nothing is close.
	for (int ring = 1; ring <= radius; ++ring)
	{
		vec2 sum(0.f);
		bool found = false;

		for (int dy = -ring; dy <= ring; ++dy)
		{
			// Top and bottom rows are walked fully; the rows between only have their two end cells.
			const int step_x = std::abs(dy) == ring ? 1 : 2 * ring;
			for (int dx = -ring; dx <= ring; dx += step_x)
			{
				const GridPosition cell = { enemy_cell.first + dx, enemy_cell.second + dy };
				if (spatial_grid.isBlocked(cell))
					continue;

				const vec2 center = spatial_grid.gridPositionToWorld(cell);

				// Never pull the enemy closer to the player.
				if (glm::dot(player_position - center, player_position - center) < enemy_distance_squared)
					continue;

				// The enemy must be able to walk there without crossing a wall.
				const vec2 to_cell = center - enemy_position;
				const float distance_squared = glm::dot(to_cell, to_cell);
				if (distance_squared < 0.0001f || !spatial_grid.isSegmentClear(enemy_position, center))
					continue;
				if (!hasLineOfSightFrom(center, bullet_width))
					continue;

				sum += to_cell / std::sqrt(distance_squared);
				found = true;
			}
		}

		if (!found)
			continue;
		// Candidates on opposite sides of the enemy can cancel out; that gives no bias and the
		// caller just chases.
		const float length = glm::length(sum);
		return length > 0.0001f ? sum / length : vec2(0.f);
	}
	return vec2(0.f);
}

// Enemies without a weapon or stats use width 0, a thin line.
float AISystem::getBulletWidth(Entity enemy) {
	if (registry.weapons.has(enemy) && registry.stats.has(enemy)) {
		return registry.stats.get(enemy).bullet_size *
			WeaponSystem::getInfo(registry.weapons.get(enemy).type).bullet_size;
	}
	return 0.f;
}

void AISystem::shootAtPlayer(Entity enemy)
{
	weapon_system.fire(enemy, getVecToPlayer(enemy));
}

void AISystem::shootIfPathClear(Entity enemy)
{
	// Only enemies that are aware of the player (chasing, not just flocking) shoot.
	if (registry.enemies.get(enemy).has_player_vision_ms > 0.f && isPathToPlayerClear(enemy))
		shootAtPlayer(enemy);
}

// Reduces the enemy's speed towards target_speed (default 0) without changing its direction.
// Never speeds the enemy up. Deceleration is in world units per second squared.
void AISystem::decelerate(Entity enemy, float deceleration, float target_speed)
{
	Motion& motion = registry.motions.get(enemy);
	const float speed = glm::length(motion.velocity);
	if (speed <= target_speed || speed <= 0.f)
		return;

	const float new_speed = std::max(target_speed, speed - deceleration * frame_dt_ms / 1000.f);
	motion.velocity = motion.velocity / speed * new_speed;
}

void AISystem::runFSM(Entity entity, const EnemyFSMList& enemy_fsms, std::size_t& current_state_index)
{
	// Check if entity has a valid FSM
	Enemy& enemy = registry.enemies.get(entity);
	const std::size_t fsm_index = static_cast<std::size_t>(enemy.type);
	if (fsm_index >= enemy_fsms.size())
		return;
	const FSM& fsm = enemy_fsms[fsm_index];
	if (fsm.empty())
		return;
	if (current_state_index >= fsm.size())
		current_state_index = 0;

	// Evaluate transition conditions, switches state immediately if one is true
	const State& current_state = fsm[current_state_index];
	for (const Transition& transition : current_state.transitions) {
		if (transition.first && transition.first(entity)) {
			if (transition.second < fsm.size())
				current_state_index = transition.second;
			break;
		}
	}

	// Perform action of final state after transition evaluations
	const State& active_state = fsm[current_state_index];
	if (active_state.action)
		active_state.action(entity);
}

void AISystem::step(float elapsed_ms)
{
	frame_dt_ms = elapsed_ms;

	if (registry.players.entities.empty())
		return;

	const Entity player = registry.players.entities.front();

	if (!registry.motions.has(player))
		return;

	// Burger movement frames, shared by Basic and Shielder.
	static constexpr std::array<TEXTURE_ASSET_ID, 6> basic_run_frames = {
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_01,
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_02,
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_03,
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_04,
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_05,
		TEXTURE_ASSET_ID::ENEMY_BASIC_RUN_06
	};

	// Onion Dasher movement frames, in the supplied 01-06 order.
	static constexpr std::array<TEXTURE_ASSET_ID, 6> dasher_run_frames = {
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_01,
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_02,
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_03,
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_04,
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_05,
		TEXTURE_ASSET_ID::ENEMY_DASHER_RUN_06
	};

	// Classic Basic and Shielder share the original six-frame animation.
	static constexpr std::array<TEXTURE_ASSET_ID, 6> classic_basic_frames = {
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_01,
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_02,
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_03,
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_04,
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_05,
		TEXTURE_ASSET_ID::CLASSIC_BASIC_RUN_06
	};

	// Classic Dasher retains its original eight-frame animation.
	static constexpr std::array<TEXTURE_ASSET_ID, 8> classic_dasher_frames = {
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_01,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_02,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_03,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_04,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_05,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_06,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_07,
		TEXTURE_ASSET_ID::CLASSIC_DASHER_RUN_08
	};

	// Only the fully extended straw poses play while moving.
	// Hold each wheel pose for two 100 ms slots to keep the 600 ms cycle.
	// The short-straw pose is reserved for successful shots below.
	static constexpr std::array<TEXTURE_ASSET_ID, 6> ranged_run_frames = {
		TEXTURE_ASSET_ID::ENEMY_RANGED,
		TEXTURE_ASSET_ID::ENEMY_RANGED,

		TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_03,
		TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_03,

		TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_05,
		TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_05
	};

	// Update movement behavior and choose the movement/idle artwork.
	for (Entity enemy : registry.enemies.entities) {
		if (!registry.motions.has(enemy) ||
			!registry.stats.has(enemy)) {
			continue;
		}

		// Defeated enemies do not update their movement.
		if (registry.healths.has(enemy) &&
			registry.healths.get(enemy).current_hp <= 0.f) {
			continue;
		}

		if (registry.boids.has(enemy))
			updatePlayerAwareness(enemy);

		Enemy& enemy_component = registry.enemies.get(enemy);

		// Keep M4's movement-state timing.
		// Some transitions require a minimum time in the current state.
		const std::size_t previous_movement_state =
			enemy_component.current_movement_state;

		runFSM(
			enemy,
			movement_fsms,
			enemy_component.current_movement_state
		);

		if (enemy_component.current_movement_state !=
			previous_movement_state) {
			enemy_component.ms_in_current_movement_state = 0.f;
		}
		else {
			enemy_component.ms_in_current_movement_state += elapsed_ms;
		}

		// Animate the Fry Cannoneer's wheels using its own sprite set.
		if (visual_theme::isFoodPlanet() &&
			enemy_component.type == EnemyType::Cannoneer &&
			registry.renderRequests.has(enemy)) {

			const Motion& motion = registry.motions.get(enemy);

			food_enemy_art::advanceCannoneerRoll(
				enemy_component,
				motion,
				elapsed_ms
			);

			// Skip the shared Soda aiming and movement animation.
			continue;
		}

		// Animate the Donut independently of the shared Soda artwork.
		if (visual_theme::isFoodPlanet() &&
			enemy_component.type == EnemyType::Sprayer &&
			registry.renderRequests.has(enemy)) {

			Motion& motion = registry.motions.get(enemy);

			// Keep gameplay geometry independent of visual mirroring.
			motion.scale = glm::abs(motion.scale);

			registry.renderRequests.get(enemy).used_texture =
				food_enemy_art::advanceSprayerWalk(
					enemy_component,
					motion,
					elapsed_ms
				);

			// Skip the original Soda rotation and movement animation.
			continue;
		}

		// Animate Food Planet variants using their own dedicated sprite sets.
		if (visual_theme::isFoodPlanet() &&
			food_enemy_art::isVariant(enemy_component.type) &&
			registry.renderRequests.has(enemy)) {

			const Motion& motion = registry.motions.get(enemy);
			RenderRequest& sprite = registry.renderRequests.get(enemy);

			if (enemy_component.type == EnemyType::Sniper) {
				food_enemy_art::advanceWalk(
					enemy_component,
					motion,
					elapsed_ms
				);

				sprite.used_texture =
					food_enemy_art::sniperBodyFrame(
						enemy_component,
						motion
					);
			}
			else {
				sprite.used_texture =
					food_enemy_art::shielderFrame(
						enemy_component,
						motion
					);
			}

			// Skip the older shared animation code.
			continue;
		}

		// Animate Classic variants independently of their movement FSM.
		if (!visual_theme::isFoodPlanet() &&
			classic_enemy_art::isVariant(enemy_component.type)) {

			const Motion& motion = registry.motions.get(enemy);

			classic_enemy_art::advanceWalk(
				enemy_component,
				motion,
				elapsed_ms
			);

			// Skip the older combined body/weapon animation.
			continue;
		}

		if (is_soda_enemy_type(enemy_component.type)) {
			Motion& motion = registry.motions.get(enemy);

			const bool food_sniper =
				visual_theme::isFoodPlanet() && enemy_component.type == EnemyType::Sniper;

			if (visual_theme::isFoodPlanet() && !food_sniper) {
				// Rotate and mirror the soda so its straw points at the player, or where it is
				// heading while it is unaware of them.
				if (canSeePlayer(enemy))
					WeaponSystem::aimSodaSprite(motion, registry.motions.get(player).position);
				else if (glm::length(motion.velocity) > 0.1f)
					WeaponSystem::aimSodaSprite(motion, motion.position + motion.velocity);
			}
			else if (!visual_theme::isFoodPlanet()) {
				motion.scale.x = std::abs(motion.scale.x);
				motion.scale.y = std::abs(motion.scale.y);

				continue;
			}
		}

		const bool is_burger =
			is_burger_enemy_type(enemy_component.type);

		const bool is_dasher =
			enemy_component.type == EnemyType::Dasher;

		const bool is_soda =
			is_soda_enemy_type(enemy_component.type);

		if ((!is_burger && !is_dasher && !is_soda) ||
			!registry.renderRequests.has(enemy)) {
			continue;
		}

		const Motion& motion = registry.motions.get(enemy);
		RenderRequest& sprite = registry.renderRequests.get(enemy);

		const bool classic_melee =
			!visual_theme::isFoodPlanet() && !is_soda;

		const TEXTURE_ASSET_ID* run_frames = is_soda
			? ranged_run_frames.data()
			: is_dasher
			? (classic_melee
				? classic_dasher_frames.data()
				: dasher_run_frames.data())
			: (classic_melee
				? classic_basic_frames.data()
				: basic_run_frames.data());

		// Classic Dasher has eight frames; the other animations have six.
		const int frame_count =
			is_dasher && classic_melee ? 8 : 6;

		if (glm::length(motion.velocity) <= 0.1f) {
			// Return to the idle sprite belonging to the current theme.
			sprite.used_texture = is_soda
				? TEXTURE_ASSET_ID::ENEMY_RANGED
				: is_dasher
				? (classic_melee
					? TEXTURE_ASSET_ID::CLASSIC_DASHER
					: TEXTURE_ASSET_ID::ENEMY_DASHER)
				: (classic_melee
					? TEXTURE_ASSET_ID::CLASSIC_BASIC
					: TEXTURE_ASSET_ID::ENEMY_BASIC);

			enemy_component.run_timer_ms = 0.f;
			enemy_component.run_frame = 0;
		}
		else {
			enemy_component.run_timer_ms += elapsed_ms;

			// Keep leftover time so animation stays consistent
			// when the frame rate changes.
			while (enemy_component.run_timer_ms >= 100.f) {
				enemy_component.run_timer_ms -= 100.f;

				enemy_component.run_frame =
					(enemy_component.run_frame + 1) % frame_count;
			}

			// Keep the animation index valid for the selected sprite family.
			enemy_component.run_frame %= frame_count;
			sprite.used_texture =
				run_frames[enemy_component.run_frame];
		}
	}

	// Update firing effects and execute attack behavior.
	for (Entity enemy : registry.enemies.entities) {
		const bool is_boss = registry.bossBehaviours.has(enemy);

		if ((!is_boss && !registry.weapons.has(enemy)) ||
			!registry.motions.has(enemy) ||
			!registry.stats.has(enemy)) {
			continue;
		}

		// Defeated enemies cannot attack.
		if (registry.healths.has(enemy) &&
			registry.healths.get(enemy).current_hp <= 0.f) {
			continue;
		}

		Enemy& enemy_component = registry.enemies.get(enemy);

		if (is_soda_enemy_type(enemy_component.type) &&
			registry.renderRequests.has(enemy)) {

			enemy_component.fire_timer_ms = std::max(
				0.f,
				enemy_component.fire_timer_ms - elapsed_ms
			);

			RenderRequest& sprite =
				registry.renderRequests.get(enemy);

			const bool food_sniper =
				visual_theme::isFoodPlanet() &&
				enemy_component.type == EnemyType::Sniper;

			const bool food_cannoneer =
				visual_theme::isFoodPlanet() &&
				enemy_component.type == EnemyType::Cannoneer;

			// Rotate the entire Fry Cannoneer toward the player.
			if (food_cannoneer) {

				Motion& motion = registry.motions.get(enemy);

				food_enemy_art::aimCannoneer(
					enemy_component,
					motion,
					registry.motions.get(player).position
				);

				// Prioritize firing and recovery over rolling animation.
				sprite.used_texture =
					food_enemy_art::cannoneerFrame(
						enemy_component,
						motion
					);
			}
			else if (food_sniper ||
				(visual_theme::isFoodPlanet() &&
					enemy_component.type == EnemyType::Sprayer)) {

				// Sushi and Donut animate their weapons independently.
				// Preserve the current body animation.
			}
			else if (visual_theme::isFoodPlanet()) {

				if (enemy_component.fire_timer_ms > 80.f) {
					// Short-straw recoil pose immediately after firing.
					sprite.used_texture =
						TEXTURE_ASSET_ID::ENEMY_RANGED_RUN_02;
				}
				else if (enemy_component.fire_timer_ms > 0.f) {
					// Recover to the extended straw.
					sprite.used_texture =
						TEXTURE_ASSET_ID::ENEMY_RANGED;
				}

				// Keep the wheel animation when no firing effect is active.
			}
			else {

				if (enemy_component.fire_timer_ms > 80.f) {
					sprite.used_texture =
						TEXTURE_ASSET_ID::CLASSIC_RANGED_RECOIL;
				}
				else if (enemy_component.fire_timer_ms > 0.f) {
					sprite.used_texture =
						TEXTURE_ASSET_ID::CLASSIC_RANGED_RECOVER;
				}
				else {
					sprite.used_texture =
						TEXTURE_ASSET_ID::CLASSIC_RANGED;
				}
			}
		}

		/*
		if (is_boss) {
			BossBehavior& behavior = registry.bossBehaviours.get(enemy);
			behavior.melee_attack_cooldown_ms = std::max(
				0.f, behavior.melee_attack_cooldown_ms - elapsed_ms);
		}
		*/

		// A successful shot starts a fresh recoil animation.
		runFSM(
			enemy,
			attack_fsms,
			enemy_component.current_attack_state
		);
	}

	// Pillars join the enemy registry after the AI finishes iterating it.
	for (Entity boss : registry.bossBehaviours.entities) {
		BossBehavior& behavior = registry.bossBehaviours.get(boss);

		const auto attack = static_cast<AttackType>(
			registry.enemies.get(boss).current_attack_state
			);

		if (registry.healths.get(boss).current_hp <= 0.f)
			continue;

		if (attack == AttackType::Overload) {
			updateBossOverload(boss, player, behavior, elapsed_ms);
			continue;
		}

		if (!behavior.empowered || behavior.is_invulnerable(attack))
			continue;

		if (!behavior.pillars_ready_for_phase) {
			restoreBossPillars(behavior, attack);
			continue;
		}

		updateBossPillarAttacks(behavior, attack, elapsed_ms);
	}

	updateGuidedMissiles(elapsed_ms);
	vector_field.update(); // Keep this last.
}

/*
bool AISystem::tryStartBossMelee(Entity boss)
{
	BossBehavior& behavior = registry.bossBehaviours.get(boss);
	if (behavior.tracking_fire_timer_ms > 0.f ||
		behavior.melee_attack_cooldown_ms > 0.f ||
		glm::length(getVecToPlayer(boss)) > boss_melee_range)
		return false;

	// The FSM runs the new state's action immediately, so keep the full windup after entry.
	behavior.melee_hit_anim_ms = 400.f + frame_dt_ms;
	behavior.melee_hit_applied = false;
	behavior.melee_attack_cooldown_ms = 1400.f;
	return true;
}

void AISystem::handleBossMeleeAttack(Entity boss)
{
	BossBehavior& behavior = registry.bossBehaviours.get(boss);
	const Entity player = registry.players.entities.front();
	const float previous_ms = behavior.melee_hit_anim_ms;
	behavior.melee_hit_anim_ms = std::max(0.f, previous_ms - frame_dt_ms);

	// Apply damage once when the animation reaches frame 3.
	if (!behavior.melee_hit_applied &&
		previous_ms > 200.f &&
		behavior.melee_hit_anim_ms <= 200.f) {

		behavior.melee_hit_applied = true;

		// The player can dodge before the claws hit.
		const float hit_distance = glm::length(
			getPlayerPos() - registry.motions.get(boss).position);

		if (hit_distance <= boss_melee_range &&
			registry.stats.has(boss) &&
			registry.healths.has(player) &&
			registry.healths.get(player).current_hp > 0.f &&
			!registry.deathTimers.has(player) &&
			!registry.player_invuln_to.has(boss)) {

			apply_damage(
				player,
				registry.stats.get(boss).contact_damage,
				boss
			);

			// Prevent repeated damage from the same swing.
			registry.player_invuln_to.emplace(boss);
		}
	}
	registry.motions.get(boss).velocity = { 0.f, 0.f };
}
*/

void AISystem::shootProjectileFan(Entity boss, int volley_index)
{
	// Copy the motion because projectile creation can grow the ECS registry.
	const Motion boss_motion = registry.motions.get(boss);
	const vec2 position = boss_motion.position;

	const Motion& player_motion =
		registry.motions.get(registry.players.entities.front());

	const vec2 aim =
		player_motion.position - position +
		player_motion.velocity *
		boss_attack::fan_volley_lead_seconds[volley_index];

	const float aim_angle = std::atan2(aim.y, aim.x);

	const float spacing =
		glm::radians(boss_attack::fan_bullet_spacing_degrees);

	// Preserve the existing offset on the second volley.
	const float fan_aim =
		aim_angle + (volley_index == 1 ? spacing / 2.f : 0.f);

	const float start_angle =
		fan_aim -
		spacing * (boss_attack::fan_bullet_count - 1) / 2.f;

	const bool classic_theme = !visual_theme::isFoodPlanet();

	BossBehavior& behavior =
		registry.bossBehaviours.get(boss);

	// Trigger recoil without overriding the smoothed fan angle.
	if (classic_theme) {

		behavior.classic_fan_spacing_degrees =
			boss_attack::fan_bullet_spacing_degrees;

		behavior.classic_fan_extension = 1.f;
		behavior.burst_fire_timer_ms = 150.f;
	}

	for (int i = 0; i < boss_attack::fan_bullet_count; ++i) {

		const float angle = start_angle + i * spacing;

		const vec2 direction = {
			std::cos(angle),
			std::sin(angle)
		};

		// Preserve Food Planet's current projectile origin.
		vec2 spawn_position = position;

		// Each Classic projectile leaves its corresponding pipe.
		if (classic_theme) {

			// Spawn from the actual visible cannon position.
			const auto pose = classic_boss_layout::fanCannon(
				boss_motion,
				behavior.classic_fan_aim,
				behavior.classic_fan_extension,
				behavior.burst_fire_timer_ms,
				behavior.classic_fan_spacing_degrees,
				i
			);

			spawn_position = pose.muzzle;
		}

		const Entity bullet = createProjectile(
			ProjectileOwner::Enemy,
			spawn_position,
			direction * boss_attack::fan_bullet_speed,
			boss_attack::fan_bullet_damage,
			boss_attack::fan_bullet_size
		);

		registry.projectiles.get(bullet).shooter = boss;
	}
}

void AISystem::shootRotatingBossWalls(Entity boss, BossBehavior& behavior, float elapsed_since_arrival_ms)
{
	// Deploy the visual cannons shortly before the first wall volley.
	behavior.wall_visual_deploy =
		elapsed_since_arrival_ms >=
		-BossBehavior::cannon_deploy_duration_ms;

	// Use the same rotation speed and timeline as the actual projectiles.
	behavior.wall_visual_angle = glm::radians(
		boss_attack::wall_rotation_deg_per_second *
		std::max(0.f, elapsed_since_arrival_ms) / 1000.f
	);

	const vec2 center = registry.motions.get(boss).position;
	constexpr float spacing_degrees = 360.f / boss_attack::wall_direction_count;
	while (behavior.next_wall_volley_ms <= elapsed_since_arrival_ms) {
		const float rotation = boss_attack::wall_rotation_deg_per_second * behavior.next_wall_volley_ms / 1000.f;
		behavior.wall_visual_angle = glm::radians(rotation);
		for (int arm = 0; arm < boss_attack::wall_direction_count; ++arm) {
			const float angle = glm::radians(rotation + spacing_degrees * arm);
			const vec2 direction = { std::cos(angle), std::sin(angle) };
			// Classic fires from its new rotating cannon openings.
			if (!visual_theme::isFoodPlanet()) {

				const auto pose = classic_boss_layout::wallCannon(
					registry.motions.get(boss),
					angle,
					behavior.classic_wall_extension
				);

				const Entity bullet = createProjectile(
					ProjectileOwner::Enemy,
					pose.muzzle,
					direction * boss_attack::wall_bullet_speed,
					boss_attack::wall_bullet_damage,
					boss_attack::wall_bullet_size
				);

				registry.projectiles.get(bullet).shooter = boss;

				// Skip the existing projectile creation for this arm.
				continue;
			}
			const Entity bullet = createProjectile(ProjectileOwner::Enemy, center,
				direction * boss_attack::wall_bullet_speed, boss_attack::wall_bullet_damage, boss_attack::wall_bullet_size);
			registry.projectiles.get(bullet).shooter = boss;
		}
		behavior.next_wall_volley_ms += boss_attack::wall_fire_interval_ms;
	}
}

void AISystem::handleGuidedMissileAttack(Entity boss, BossBehavior& behavior, float elapsed_ms)
{
	// Rotate Classic's forward cannons toward the player.
	// Food Planet uses its independent launcher renderer.
	if (!visual_theme::isFoodPlanet()) {
		turnTowardsPlayer(boss, 3.f);
	}

	behavior.attack_phase_elapsed_ms += elapsed_ms;
	const float elapsed_since_arrival_ms = behavior.burst_retract_elapsed_ms -
		boss_return_to_center_ms + behavior.attack_phase_elapsed_ms;
	shootRotatingBossWalls(boss, behavior, elapsed_since_arrival_ms);

	behavior.missile_cooldown_ms -= elapsed_ms;
	if (behavior.missile_cooldown_ms <= 0.f)
	{
		behavior.missile_cooldown_ms = boss_attack::missile_fire_interval_ms;

		// Spawn the guided missile from the boss's cannon instead of its centre.
		const Entity player = registry.players.entities.front();
		const Motion& boss_motion = registry.motions.get(boss);

		// Classic keeps its original cannon direction.
		float cannon_angle = boss_motion.angle;

		// Food Planet's rotating launcher tracks the player directly.
		if (visual_theme::isFoodPlanet() &&
			registry.motions.has(player)) {

			const vec2 direction =
				registry.motions.get(player).position -
				boss_motion.position;

			if (glm::dot(direction, direction) > 0.001f) {
				cannon_angle = std::atan2(
					direction.y, direction.x
				);
			}
		}

		const vec2 cannon_direction = {
			std::cos(cannon_angle),
			std::sin(cannon_angle)
		};

		// Match the spawn distance to the boss's rendered sprite size.
		// This places the missile just outside the cannon barrel.
		const float cannon_offset =
			std::abs(boss_motion.scale.x) * ENEMY_SPRITE_SCALE * boss_attack::missile_cannon_offset_fraction;

		// Preserve the Classic boss's original missile spawn position.
		vec2 missile_position =
			boss_motion.position + cannon_direction * cannon_offset;

		// Launch tracking missiles from the active theme's visible cannon.
		if (visual_theme::isFoodPlanet()) {

			const auto pose = food_boss_layout::launcher(
				boss_motion,
				std::atan2(cannon_direction.y, cannon_direction.x),
				behavior.food_launcher_extension,
				behavior.tracking_fire_timer_ms
			);

			missile_position = pose.muzzle;
		}
		else {

			// Ensure the Classic launcher is deployed when firing.
			behavior.classic_launcher_extension = 1.f;

			// Match the first recoil pose of the shortened launcher.
			const auto pose = classic_boss_layout::trackingCannon(
				boss_motion,
				cannon_angle,
				behavior.classic_launcher_extension,
				180.f
			);

			missile_position = pose.muzzle;
		}

		Entity missile = createGuidedMissile(
			missile_position, player, boss_attack::missile_speed, boss_attack::missile_damage,
			boss_attack::missile_size, boss_attack::missile_lifetime_ms);

		registry.projectiles.get(missile).shooter = boss;

		// Play the cannon flash when the actual missile is fired.
		behavior.tracking_fire_timer_ms = 180.f;
	}
}

void AISystem::updateGuidedMissiles(float elapsed_ms)
{
	std::vector<Entity> expired;
	expired.reserve(registry.guidedMissiles.entities.size());

	for (Entity missile : registry.guidedMissiles.entities)
	{
		GuidedMissile& guided = registry.guidedMissiles.get(missile);
		guided.lifetime -= elapsed_ms;
		if (guided.lifetime <= 0.f) {
			expired.push_back(missile);
			continue;
		}
		if (guided.heading_locked || !registry.motions.has(guided.target))
			continue;

		Motion& motion = registry.motions.get(missile);
		const vec2 direction = registry.motions.get(guided.target).position - motion.position;
		const float distance = glm::length(direction);
		if (distance <= 0.001f)
			continue;

		const vec2 desired_velocity = direction * (guided.tracking_speed / distance);
		if (distance <= boss_attack::missile_lock_distance) {
			// Aim once on the final approach, then let the missile fly straight.
			motion.velocity = desired_velocity;
			guided.heading_locked = true;
			continue;
		}
		const float t = glm::clamp(elapsed_ms / boss_attack::missile_steering_response_ms, 0.f, 1.f);
		motion.velocity = glm::mix(motion.velocity, desired_velocity, t);
	}

	for (Entity missile : expired)
		registry.remove_all_components_of(missile);
}

void AISystem::handleBurstAttack(Entity boss, BossBehavior& behavior, float elapsed_ms)
{
	// Smoothly track the player without changing aim
	// whenever the next volley is selected.
	if (!visual_theme::isFoodPlanet()) {

		const Motion& boss_motion =
			registry.motions.get(boss);

		const Motion& player_motion =
			registry.motions.get(
				registry.players.entities.front()
			);

		const vec2 aim =
			player_motion.position - boss_motion.position;

		if (glm::dot(aim, aim) > 0.0001f) {

			const float target_angle =
				std::atan2(aim.y, aim.x);

			if (behavior.classic_fan_extension <= 0.001f) {

				// Initialize the direction while the fan is hidden.
				behavior.classic_fan_aim = target_angle;
			}
			else {

				// Rotate along the shortest angular distance.
				const float difference =
					target_angle - behavior.classic_fan_aim;

				const float angle_difference = std::atan2(
					std::sin(difference),
					std::cos(difference)
				);

				// Smooth the rotation independently of firing.
				const float blend = 1.f - std::exp(
					-std::max(0.f, elapsed_ms) / 100.f
				);

				behavior.classic_fan_aim +=
					angle_difference * blend;
			}
		}
	}

	if (behavior.spread_entry_remaining_ms > 0.f) {
		const float switch_ms = std::min(behavior.spread_entry_remaining_ms, elapsed_ms);
		behavior.spread_entry_remaining_ms -= switch_ms;
		elapsed_ms -= switch_ms;
		if (behavior.spread_entry_remaining_ms > 0.f)
			return;
	}

	behavior.attack_phase_elapsed_ms += elapsed_ms;

	if (behavior.bursts_remaining == 0) {
		const float remaining_ms =
			behavior.projectile_cooldown_ms.value_or(boss_attack::fan_initial_cooldown_ms) - elapsed_ms;
		if (remaining_ms > 0.f) {
			behavior.projectile_cooldown_ms = remaining_ms;
			return;
		}

		behavior.projectile_cooldown_ms = boss_attack::fan_burst_cooldown_ms;
		behavior.bursts_remaining = boss_attack::fan_volley_count;
		behavior.burst_timer_ms = 0.f;
	}

	behavior.burst_timer_ms -= elapsed_ms;
	if (behavior.burst_timer_ms > 0.f)
		return;

	behavior.burst_timer_ms = boss_attack::fan_volley_interval_ms;
	const int volley_index = boss_attack::fan_volley_count - behavior.bursts_remaining;
	--behavior.bursts_remaining;
	shootProjectileFan(boss, volley_index);

	// Flash the radial cannons whenever a volley is fired.
	behavior.burst_fire_timer_ms = 150.f;
}

void AISystem::handleOrbitAttack(Entity boss, BossBehavior& behavior, float elapsed_ms)
{
	behavior.attack_phase_elapsed_ms += elapsed_ms;
	const float previous_angle = behavior.orbit_angle;
	behavior.orbit_angle += glm::radians(boss_attack::orbit_rotation_deg_per_second) * elapsed_ms / 1000.f;
	if (behavior.pillars_ready_for_phase)
		updateOrbitPillarAttack(behavior, previous_angle, elapsed_ms);

	const vec2 outward = orbitDirection(behavior.orbit_angle);
	Motion& motion = registry.motions.get(boss);
	const vec2 position = map_generation::structure_room_centers[2] + outward * bossOrbitRadius(behavior);
	motion.position = position;
	motion.angle = std::atan2(-outward.y, -outward.x);

	behavior.orbit_fire_cooldown_ms -= elapsed_ms;
	if (behavior.orbit_fire_cooldown_ms > 0.f)
		return;

	behavior.orbit_fire_cooldown_ms = boss_attack::orbit_fire_interval_ms;
	const float spacing = glm::radians(boss_attack::orbit_bullet_spacing_degrees);
	const float start_angle =
		motion.angle -
		spacing * (boss_attack::orbit_bullet_count - 1) / 2.f;

	const bool food_theme = visual_theme::isFoodPlanet();

	// Preserve Food Planet's existing paired cannon origins.
	vec2 left_muzzle = position;
	vec2 right_muzzle = position;

	// Calculate Classic's five muzzle positions before creating projectiles.
	std::array<vec2, boss_attack::orbit_bullet_count> classic_muzzles{};

	if (food_theme) {

		left_muzzle = food_boss_layout::pair(
			motion,
			motion.angle,
			behavior.food_angled_extension,
			behavior.burst_fire_timer_ms,
			true,
			-1
		).muzzle;

		right_muzzle = food_boss_layout::pair(
			motion,
			motion.angle,
			behavior.food_angled_extension,
			behavior.burst_fire_timer_ms,
			true,
			1
		).muzzle;
	}
	else {

		// Point the narrower Classic fan toward the arena center.
		behavior.classic_fan_aim = motion.angle;

		behavior.classic_fan_spacing_degrees =
			boss_attack::orbit_bullet_spacing_degrees;

		behavior.classic_fan_extension = 1.f;
		behavior.burst_fire_timer_ms = 150.f;

		// Cache all five muzzle positions before creating bullets.
		for (int i = 0; i < boss_attack::orbit_bullet_count; ++i) {

			const auto pose = classic_boss_layout::fanCannon(
				motion,
				behavior.classic_fan_aim,
				behavior.classic_fan_extension,
				behavior.burst_fire_timer_ms,
				behavior.classic_fan_spacing_degrees,
				i
			);

			classic_muzzles[i] = pose.muzzle;
		}
	}

	// Preserve the original projectile count and firing angles.
	for (int i = 0; i < boss_attack::orbit_bullet_count; ++i) {

		const vec2 direction =
			orbitDirection(start_angle + i * spacing);

		const vec2 spawn_position = food_theme
			? (i < boss_attack::orbit_bullet_count / 2
				? left_muzzle
				: right_muzzle)
			: classic_muzzles[i];

		const Entity bullet = createProjectile(
			ProjectileOwner::Enemy,
			spawn_position,
			direction * boss_attack::orbit_bullet_speed,
			boss_attack::orbit_bullet_damage,
			boss_attack::orbit_bullet_size
		);

		registry.projectiles.get(bullet).shooter = boss;
	}

	behavior.burst_fire_timer_ms = 150.f;
}
