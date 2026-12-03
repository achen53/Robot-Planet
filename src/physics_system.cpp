// internal
#include "physics_system.hpp"
#include "world_init.hpp"
#include "damage_system.hpp"
#include "ability_system.hpp"
#include "stat_upgrade_system.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <iterator>
#include <unordered_map>
#include "mesh_collision.hpp"
#include "spatial_grid.hpp"
#include "map_generation_system.hpp"
#include <particle_system.hpp>
#include "visual_theme.hpp"

// Returns true if {a, b} is a (first_type, second_type) pair in either order.
// On success, a is first_type and b is second_type (swapped if necessary).
// On failure, a and b are unchanged.
bool order_pair(Entity& a, Entity& b, ContainerInterface& container_a, ContainerInterface& container_b)
{
	if (container_a.has(a) && container_b.has(b))
		return true;

	if (container_a.has(b) && container_b.has(a)) {
		std::swap(a, b);
		return true;
	}

	return false;
}

bool skip_projectile_collision_check(Entity projectile, Entity target)
{
	return (order_pair(projectile, target, registry.projectiles, registry.enemies) &&
		registry.projectiles.get(projectile).owner == ProjectileOwner::Enemy)
		||
		(order_pair(projectile, target, registry.projectiles, registry.players) &&
			registry.projectiles.get(projectile).owner == ProjectileOwner::Player);
}


// Pause Stage 3 after the first HP loss from each damage type
static void record_stage3_damage(
	Entity player, float hp_before, TutorialTask guide)
{
	if (registry.screenStates.components.empty() ||
		!registry.healths.has(player))
		return;

	ScreenState& screen = registry.screenStates.components[0];
	const float hp_after = registry.healths.get(player).current_hp;

	if (screen.tutorial_stage != TutorialStage::Stage3 ||
		screen.tutorial_task != TutorialTask::Stage3Combat ||
		hp_after <= 0.f ||
		hp_after >= hp_before)
		return;

	if (guide == TutorialTask::Stage3ContactHit) {
		if (screen.tutorial_stage3_contact_seen)
			return;

		screen.tutorial_stage3_contact_seen = true;
	}
	else if (guide == TutorialTask::Stage3BulletHit) {
		if (screen.tutorial_stage3_bullet_seen)
			return;

		screen.tutorial_stage3_bullet_seen = true;
	}

	// Store the actual HP loss after damage is applied
	screen.tutorial_stage3_lost_hp = hp_before - hp_after;
	screen.tutorial_task = guide;
}


// Return the direction and distance needed to move the first AABB out of the second.
// CollisionResult aabb_aabb_collision(const Motion& first_motion, const Collider& first_collider, const Motion& second_motion, const Collider& second_collider)
// {
// 	const vec2 difference = first_motion.position - second_motion.position;
// 	const float overlap_x = first_collider.half.x + second_collider.half.x - abs(difference.x);
// 	const float overlap_y = first_collider.half.y + second_collider.half.y - abs(difference.y);

// 	if (overlap_x <= 0.f || overlap_y <= 0.f)
// 		return {};

// 	CollisionResult result;
// 	result.collided = true;

// 	if (overlap_x < overlap_y) {
// 		result.normal.x = difference.x < 0.f ? -1.f : 1.f;
// 		result.depth = overlap_x;
// 	} else {
// 		result.normal.y = difference.y < 0.f ? -1.f : 1.f;
// 		result.depth = overlap_y;
// 	}

// 	return result;
// }

CollisionResult circle_circle_collision(const Motion& first_motion, const Collider& first_collider, const Motion& second_motion, const Collider& second_collider)
{
	const vec2 difference = first_motion.position - second_motion.position;
	const float distance_squared = difference.x * difference.x + difference.y * difference.y;
	const float radius_sum = first_collider.radius + second_collider.radius;

	if (distance_squared >= radius_sum * radius_sum)
		return {};

	CollisionResult result;
	result.collided = true;
	const float distance = sqrt(distance_squared);
	result.normal = (distance > 0.f) ? (difference / distance) : vec2{ 1.f, 0.f };
	result.depth = radius_sum - distance;
	return result;
}

// CollisionResult circle_aabb_collision(const Motion& circle_motion, const Collider& circle_collider, const Motion& aabb_motion, const Collider& aabb_collider)
// {
// 	const vec2 difference = circle_motion.position - aabb_motion.position;
// 	const vec2 clamped = {
// 		std::max(-aabb_collider.half.x, std::min(difference.x, aabb_collider.half.x)),
// 		std::max(-aabb_collider.half.y, std::min(difference.y, aabb_collider.half.y))
// 	};

// 	const vec2 closest_point = aabb_motion.position + clamped;
// 	const vec2 circle_to_closest = closest_point - circle_motion.position;
// 	const float distance_squared = circle_to_closest.x * circle_to_closest.x + circle_to_closest.y * circle_to_closest.y;
// 	if (distance_squared >= circle_collider.radius * circle_collider.radius)
// 		return {};

// 	CollisionResult result;
// 	result.collided = true;
// 	const float distance = sqrt(distance_squared);
// 	result.normal = (distance > 0.f) ? (circle_to_closest / distance) : vec2{1.f, 0.f};
// 	result.depth = circle_collider.radius - distance;
// 	return result;
// }

CollisionResult check_collision(const Motion& first_motion, Collider& first_collider, const Motion& second_motion, Collider& second_collider)
{
	if (first_collider.type == ColliderType::Mesh && second_collider.type == ColliderType::Mesh)
		return mesh_mesh_collision(first_motion, first_collider, second_motion, second_collider);
	else if (first_collider.type == ColliderType::Circle && second_collider.type == ColliderType::Circle)
		return circle_circle_collision(first_motion, first_collider, second_motion, second_collider);
	else if (first_collider.type == ColliderType::Circle && second_collider.type == ColliderType::Mesh)
		return mesh_circle_collision(second_motion, second_collider, first_motion, first_collider);
	else if (first_collider.type == ColliderType::Mesh && second_collider.type == ColliderType::Circle) {
		return mesh_circle_collision(first_motion, first_collider, second_motion, second_collider);
	}
	return {};
}

// Test the moving bullet against the growing disk throughout this physics step.
bool shockwave_reaches_projectile(const Shockwave& wave, float previous_radius,
	float active_seconds, const Motion& bullet, float bullet_radius)
{
	vec2 offset = bullet.position - wave.origin;
	float start_radius = previous_radius + bullet_radius;
	if (dot(offset, offset) <= start_radius * start_radius)
		return true;

	vec2 travel = bullet.velocity * active_seconds;
	float growth = wave.radius - previous_radius;

	float curvature = dot(travel, travel) - growth * growth;
	float fraction = 1.f;
	if (curvature > 0.f)
		fraction = std::clamp((start_radius * growth - dot(offset, travel)) / curvature, 0.f, 1.f);

	vec2 separation = offset + fraction * travel;
	float contact_radius = start_radius + fraction * growth;
	return dot(separation, separation) <= contact_radius * contact_radius;
}

void updateShockwaves(float elapsed_ms) {
	const float dt = elapsed_ms / 1000.f;
	std::vector<Entity> finished;

	for (int i = 0; i < registry.shockwaves.components.size(); i++)
	{
		auto& wave = registry.shockwaves.components[i];

		float previous_radius = wave.radius;
		wave.radius = std::min(wave.maxRadius, wave.radius + wave.expansionSpeed * dt);

		Entity waveEntity = registry.shockwaves.entities[i];
		if (!registry.motions.has(waveEntity)) continue;
		auto& waveMotion = registry.motions.get(waveEntity);

		waveMotion.position = wave.origin;
		waveMotion.scale = vec2(2.f * wave.radius);

		if (wave.effect.clears_enemy_projectiles) {
			// On its last frame the wave may expire before the bullet finishes moving.
			float active_seconds = wave.radius < wave.maxRadius ? dt :
				(wave.maxRadius - previous_radius) / wave.expansionSpeed;
			for (size_t j = registry.projectiles.size(); j > 0; j--) {
				if (registry.projectiles.components[j - 1].owner != ProjectileOwner::Enemy)
					continue;
				const Entity bullet = registry.projectiles.entities[j - 1];
				const Motion& bullet_motion = registry.motions.get(bullet);

				if (shockwave_reaches_projectile(wave, previous_radius, active_seconds,
					bullet_motion, registry.colliders.get(bullet).radius))
				{
					// Spawn the impact effect before removing the projectile.
					particle_system.projectileImpact(bullet);
					registry.remove_all_components_of(bullet);
				}
			}
		}

		for (Entity target : registry.knockbacks.entities) {
			if (!registry.motions.has(target))
				continue;

			// The player has a Knockback for weapon recoil, but the player's
			// own shockwave must not push or damage them.
			if (registry.players.has(target))
				continue;

			// Ignore defeated shockwave targets
			if (registry.healths.has(target) &&
				registry.healths.get(target).current_hp <= 0.f)
				continue;

			if (wave.hitEntities.count(target))
				continue;

			const auto& motion = registry.motions.get(target);
			const vec2 offset = motion.position - wave.origin;
			const float distance = length(offset);

			if (distance > wave.radius || distance >= wave.maxRadius)
				continue;

			// At the exact origin, choose a fallback direction.
			const vec2 direction = distance > 0.001f ? offset / distance : vec2(1.f, 0.f);
			const float falloff = 1.f - distance / wave.maxRadius;

			auto& knockback = registry.knockbacks.get(target);
			knockback.velocity += direction * (wave.maxStrength * falloff / knockback.mass);

			// Prevent this wave from pushing it again next frame.
			wave.hitEntities.insert(target);

			if (registry.stats.has(target)) {
				const auto& stats = registry.stats.get(target);
				const float capped_health = std::min(stats.max_health, ShockwaveEffect::target_health_cap);
				const float damage = std::max(wave.effect.min_damage,
					capped_health * wave.effect.max_health_damage_ratio * falloff);
				apply_damage(target, damage);
			}
		}

		if (wave.radius >= wave.maxRadius)
			finished.push_back(registry.shockwaves.entities[i]);
	}

	// Remove after iteration: dense containers may reorder on removal.
	for (Entity entity : finished)
		registry.remove_all_components_of(entity);
}

// Keep an AABB player outside an AABB wall while allowing movement along it.
// `result` is check_collision(player, wall) for this pair, computed by the caller in that order.
void resolve_player_wall_collision(Entity player, Entity wall, const CollisionResult& result)
{
	if (!result.collided || !registry.motions.has(player) || !registry.motions.has(wall))
		return;

	Motion& player_motion = registry.motions.get(player);

	player_motion.position += result.normal * result.depth;

	float vn = dot(player_motion.velocity, result.normal);
	if (vn < 0.f)
		player_motion.velocity -= vn * result.normal;
}

static bool enemy_holds_position(Entity enemy)
{
	const Enemy& enemy_state = registry.enemies.get(enemy);
	if (enemy_state.type == EnemyType::BossPillar)
		return true;

	return registry.bossBehaviours.has(enemy) &&
		registry.bossBehaviours.get(enemy).holds_position(
			static_cast<AttackType>(enemy_state.current_attack_state));
}

// Separate enemies while removing velocity into the collision normal.
// `result` is check_collision(first_enemy, second_enemy) for this pair, computed by the caller.
void resolve_enemy_enemy_collision(Entity first_enemy, Entity second_enemy, const CollisionResult& result)
{
	if (!result.collided || !registry.motions.has(first_enemy) || !registry.motions.has(second_enemy))
		return;

	Motion& first_motion = registry.motions.get(first_enemy);
	Motion& second_motion = registry.motions.get(second_enemy);

	const bool first_stationary = enemy_holds_position(first_enemy);
	const bool second_stationary = enemy_holds_position(second_enemy);
	const vec2 separation = result.normal * result.depth;
	if (!first_stationary)
		first_motion.position += separation * (second_stationary ? 1.f : 0.5f);
	if (!second_stationary)
		second_motion.position -= separation * (first_stationary ? 1.f : 0.5f);

	// Remove each enemy's velocity component directed into the other enemy.
	const float first_into_contact = dot(first_motion.velocity, -result.normal);
	if (first_into_contact < 0.f)
		first_motion.velocity -= first_into_contact * -result.normal;

	const float second_into_contact = dot(second_motion.velocity, result.normal);
	if (second_into_contact < 0.f)
		second_motion.velocity -= second_into_contact * result.normal;
}

// Separate the player and enemy, then apply contact damage.
// `result` is check_collision(player, enemy) for this pair, computed by the caller in that order.
void resolve_player_enemy_collision(Entity player, Entity enemy, const CollisionResult& result)
{
	if (!result.collided || !registry.motions.has(player) || !registry.motions.has(enemy))
		return;

	const bool is_pillar = registry.enemies.get(enemy).type == EnemyType::BossPillar;
	if (is_pillar && is_damage_invulnerable(enemy))
		return;

	Motion& player_motion = registry.motions.get(player);
	Motion& enemy_motion = registry.motions.get(enemy);

	const float enemy_share = enemy_holds_position(enemy) ? 0.f : 0.75f;
	const vec2 separation = result.normal * result.depth;
	player_motion.position += separation * (1.f - enemy_share);
	enemy_motion.position -= separation * enemy_share;

	const float player_into_contact = dot(player_motion.velocity, -result.normal);
	if (player_into_contact < 0.f)
		player_motion.velocity -= player_into_contact * -result.normal;

	const float enemy_into_contact = dot(enemy_motion.velocity, result.normal);
	if (enemy_into_contact < 0.f)
		enemy_motion.velocity -= enemy_into_contact * result.normal;

	if (is_pillar)
		return;

	/*
	// Avoid double damage while the boss is performing a melee swing.
	// Outside melee, the boss can still deal reduced contact damage.
	if (registry.bossBehaviours.has(enemy) &&
		registry.bossBehaviours.get(enemy).melee_hit_anim_ms > 0.f)
		return;
	*/

	const bool player_invulnerable = registry.player_invuln_to.has(enemy);

	if (!player_invulnerable) {
		if (registry.stats.has(enemy)) {
			// Record actual contact damage for Stage 3
			const float hp_before = registry.healths.has(player)
				? registry.healths.get(player).current_hp : 0.f;
			// Boss contact damage is halved during normal abilities.
			// Regular enemies still deal their full contact damage.
			const float contact_damage =
				registry.stats.get(enemy).contact_damage *
				(registry.bossBehaviours.has(enemy) ? 0.5f : 1.f);

			apply_damage(player, contact_damage, enemy);
			record_stage3_damage(player, hp_before, TutorialTask::Stage3ContactHit);
		}
		registry.player_invuln_to.emplace(enemy);
	}
}

static void constrainOverloadPlayer()
{
	if (registry.players.entities.empty())
		return;

	const Entity player = registry.players.entities.front();
	if (!registry.motions.has(player) || !registry.colliders.has(player))
		return;

	for (const BossBehavior& boss : registry.bossBehaviours.components) {
		if (boss.overload_remaining_ms <= 0.f)
			continue;

		Motion& motion = registry.motions.get(player);
		const vec2 center = map_generation::structure_room_centers[2];
		const vec2 half = PLAYER_HALF_EXTENTS;
		const float margin = half.x + half.y + BossBehavior::overload_link_width;
		motion.position = center + boss.clamp_overload_offset(motion.position - center, margin);
	}
}

void PhysicsSystem::step(float elapsed_ms)
{
	// Expire contact invulnerability before processing this frame's collisions.
	std::vector<Entity> expired_player_invuln_to;
	for (Entity& entity : registry.player_invuln_to.entities) {
		PlayerInvulnTo& invuln = registry.player_invuln_to.get(entity);
		invuln.counter_ms -= elapsed_ms;
		if (invuln.counter_ms <= 0.f)
			expired_player_invuln_to.push_back(entity);
	}
	for (Entity entity : expired_player_invuln_to)
		registry.player_invuln_to.remove(entity);

	updateShockwaves(elapsed_ms);

	// Move entities based on how much time has passed, this is to (partially) avoid
	// having entities move at different speed based on the machine.
	auto& motion_registry = registry.motions;
	for (uint i = 0; i < motion_registry.size(); i++)
	{
		Motion& motion = motion_registry.components[i];
		Entity entity = motion_registry.entities[i];

		// ParticleSystem owns particle movement, drag, size and lifetime.
		// Skipping them here prevents particles from moving twice per frame.
		if (registry.particles.has(entity))
			continue;

		// Stop moving enemies after their HP reaches zero.
		if (registry.enemies.has(entity) &&
			registry.healths.has(entity) &&
			registry.healths.get(entity).current_hp <= 0.f)
			continue;

		vec2 total_velocity = motion.velocity;
		float step_seconds = elapsed_ms / 1000.f;

		if (registry.knockbacks.has(entity))
		{
			Knockback& knockback = registry.knockbacks.get(entity);
			total_velocity += knockback.velocity;
			knockback.velocity *= std::exp(-knockback.drag * step_seconds);
		}

		motion.position += total_velocity * step_seconds;

		if (visual_theme::isFoodPlanet() &&
			registry.projectiles.has(entity)) {
			// Keep the slower spin: one full turn per 400 world units travelled.
			// Faster bullets spin faster because rotation follows travel speed.
			constexpr float full_turn = 6.28318530718f;
			constexpr float distance_per_turn = 400.f;

			Projectile& projectile = registry.projectiles.get(entity);

			// Rotate only the artwork. The projectile's aiming angle remains
			// available for movement, tracking and other gameplay calculations.
			projectile.visual_rotation = std::fmod(
				projectile.visual_rotation +
				full_turn * glm::length(total_velocity) *
				step_seconds / distance_per_turn,
				full_turn);
		}
	}

	constrainOverloadPlayer();
	std::vector<Entity> entities_to_remove;
	spatial_grid.updateDynamicEntities();
	const SpatialGrid::EntityGrid& collision_grid = spatial_grid.getGrid();
	const GridIndexBounds window = spatial_grid.getPlayerCenteredWindowBounds();

	// Sort collision pairs by entity ID for consistent processing order.
	const auto entity_pair_less = [](const std::pair<Entity, Entity>& lhs,
		const std::pair<Entity, Entity>& rhs) {
			if (static_cast<unsigned int>(lhs.first) != static_cast<unsigned int>(rhs.first))
				return static_cast<unsigned int>(lhs.first) < static_cast<unsigned int>(rhs.first);
			return static_cast<unsigned int>(lhs.second) < static_cast<unsigned int>(rhs.second);
		};
	// Clear previous candidates while retaining allocated memory.
	candidate_pairs.clear();

	const auto add_candidate_pair = [this](Entity first, Entity second) {
		// Skip bullet bullet
		if (registry.projectiles.has(first) && registry.projectiles.has(second))
			return;
		const auto first_id = static_cast<unsigned int>(first);
		const auto second_id = static_cast<unsigned int>(second);
		candidate_pairs.emplace_back(first_id < second_id
			? std::make_pair(first, second)
			: std::make_pair(second, first));
		};
	for (unsigned int x = window.first.first; x < window.second.first; ++x)
		for (unsigned int y = window.first.second; y < window.second.second; ++y)
		{
			const SpatialGridCell& cell = collision_grid[static_cast<size_t>(x)][static_cast<size_t>(y)];
			// Static entities never collide with each other, so only pair dynamic-dynamic and dynamic-static.
			for (size_t i = 0; i < cell.dynamic_entities.size(); ++i)
			{
				const Entity first = cell.dynamic_entities[i];
				for (size_t j = i + 1; j < cell.dynamic_entities.size(); ++j)
					add_candidate_pair(first, cell.dynamic_entities[j]);
				for (const Entity second : cell.static_entities)
					add_candidate_pair(first, second);
			}
		}
	// Check wall collisions even outside the player's visible window.
	// Duplicate collision pairs are removed before collision resolution.
	for (const auto& [dynamic_entity, cell_positions] : spatial_grid.getDynamicEntities()) {
		for (const GridPosition& cell_position : cell_positions) {
			const std::optional<GridIndex> index = spatial_grid.gridPositionToIndex(cell_position);
			if (!index)
				continue;
			for (const Entity static_entity : collision_grid[index->first][index->second].static_entities)
				if (registry.walls.has(static_entity))
					add_candidate_pair(dynamic_entity, static_entity);
		}
	}
	// Sort and remove duplicate pairs before resolving collisions.
	std::sort(candidate_pairs.begin(), candidate_pairs.end(), entity_pair_less);

	candidate_pairs.erase(
		std::unique(candidate_pairs.begin(), candidate_pairs.end()),
		candidate_pairs.end());

	// Process each collision pair exactly once.
	for (const auto& pair : candidate_pairs)
	{
		Entity entity_i = pair.first;
		Entity entity_j = pair.second;

		if (registry.walls.has(entity_i) && registry.walls.has(entity_j))
			continue;

		if (!registry.motions.has(entity_i) || !registry.motions.has(entity_j))
			continue;

		// Ignore collisions with defeated enemies
		if ((registry.enemies.has(entity_i) &&
			registry.healths.has(entity_i) &&
			registry.healths.get(entity_i).current_hp <= 0.f) ||
			(registry.enemies.has(entity_j) &&
				registry.healths.has(entity_j) &&
				registry.healths.get(entity_j).current_hp <= 0.f))
			continue;

		// Skip projectile contacts with targets on the projectile's own side.
		if (skip_projectile_collision_check(entity_i, entity_j))
			continue;

		// Put pairs that have a resolver below into the argument order that resolver expects, so the
		// result computed here can be passed to it instead of being recomputed. order_pair leaves
		// the pair unchanged when the types don't match.
		Entity first = entity_i;
		Entity second = entity_j;
		(void)(order_pair(first, second, registry.players, registry.walls) ||
			order_pair(first, second, registry.enemies, registry.walls) ||
			order_pair(first, second, registry.enemies, registry.enemies) ||
			order_pair(first, second, registry.players, registry.enemies));

		const CollisionResult result = check_collision(registry.motions.get(first), registry.colliders.get(first), registry.motions.get(second), registry.colliders.get(second));
		if (!result.collided)
			continue;

		if (order_pair(entity_i, entity_j, registry.players, registry.walls)) {
			resolve_player_wall_collision(entity_i, entity_j, result);
		}
		else if (order_pair(entity_i, entity_j, registry.enemies, registry.walls)) {
			// enemy wall collision uses same logic as player wall for now
			resolve_player_wall_collision(entity_i, entity_j, result);
		}
		else if (order_pair(entity_i, entity_j, registry.enemies, registry.enemies)) {
			resolve_enemy_enemy_collision(entity_i, entity_j, result);
		}
		else if (order_pair(entity_i, entity_j, registry.players, registry.enemies)) {
			resolve_player_enemy_collision(entity_i, entity_j, result);
		}
		else if (order_pair(entity_i, entity_j, registry.players, registry.upgradeDrops)) {
			if (!registry.healths.has(entity_i) ||
				!registry.stats.has(entity_i) ||
				registry.healths.get(entity_i).current_hp <= 0.f ||
				registry.deathTimers.has(entity_i) ||
				registry.screenStates.components.empty())
				continue;

			Player& player = registry.players.get(entity_i);
			ScreenState& screen = registry.screenStates.components[0];
			const UpgradeDrop& drop = registry.upgradeDrops.get(entity_j);

			if (drop.type == UpgradeDropType::Ability) {
				if (player.pending_ability_pick ||
					player.pending_ability_upgrade ||
					screen.active_menu != MenuState::None ||
					(screen.tutorial_stage != TutorialStage::Inactive &&
						!(screen.tutorial_stage == TutorialStage::Stage6 &&
							screen.tutorial_task == TutorialTask::Stage6CollectReward)))
					continue;

				AbilitySystem ability_system;

				if (ability_system.get_ability(entity_i) == nullptr) {
					// Shuffle the pool once, then keep only three distinct offers.
					if (!screen.is_tutorial_ability_reward()) {
						std::array<AbilityChoice, 5> pool =
							ScreenState::tutorial_ability_choices;

						static std::mt19937 ability_rng(std::random_device{}());
						std::shuffle(pool.begin(), pool.end(), ability_rng);

						std::copy_n(
							pool.begin(),
							screen.ability_choices.size(),
							screen.ability_choices.begin()
						);
					}

					player.pending_ability_pick = true;
					screen.active_menu = MenuState::AbilitySelection;
				}
				else {
					// A second reward offers upgrades only for the equipped ability.
					if (ability_system.get_available_upgrades(entity_i).empty())
						continue;

					player.pending_ability_upgrade = true;
					screen.active_menu = MenuState::AbilityUpgradeSelection;
				}
			}
			else {
				// With every stat maxed there is nothing to level up,
				// so leave the reward where it is.
				if (stat_upgrade_system.allMaxed(entity_i))
					continue;

				// Stat rewards can wait behind either ability reward menu.
				++player.pending_stat_upgrades;

				if (screen.active_menu == MenuState::None)
					screen.active_menu = MenuState::LevelUp;
			}

			entities_to_remove.push_back(entity_j);
		}
		else if (order_pair(entity_i, entity_j, registry.projectiles, registry.enemies)) {
			Projectile& projectile = registry.projectiles.get(entity_i);

			if (projectile.owner == ProjectileOwner::Player) {
				// A piercing bullet can overlap the same enemy for several
				// frames. Remember previous targets so each is damaged once.
				const bool already_hit =
					std::find(projectile.hit_enemies.begin(),
						projectile.hit_enemies.end(), entity_j) !=
					projectile.hit_enemies.end();

				if (!already_hit) {
					// A cooldown refund requires this bullet to deliver
					// the killing blow to an enemy that was still alive.
					const bool was_alive =
						registry.healths.has(entity_j) &&
						registry.healths.get(entity_j).current_hp > 0.f;

					apply_damage(
						entity_j,
						projectile.damage,
						projectile.shooter);

					// Spawn the active theme's projectile impact effect.
					particle_system.projectileImpact(entity_i);

					// Refund the configured cooldown amount to the shooter.
					// Only Big Bullet kills provide this refund.
					if (projectile.is_big_bullet &&
						was_alive &&
						registry.healths.has(entity_j) &&
						registry.healths.get(entity_j).current_hp <= 0.f &&
						projectile.shooter.has_value()) {

						const Entity shooter = *projectile.shooter;

						if (registry.players.has(shooter) &&
							registry.healths.has(shooter) &&
							registry.healths.get(shooter).current_hp > 0.f &&
							!registry.deathTimers.has(shooter) &&
							registry.bigBulletAbilities.has(shooter)) {

							BigBulletAbility& ability =
								registry.bigBulletAbilities.get(shooter);

							ability.cooldown_remaining_ms = std::max(
								0.f,
								ability.cooldown_remaining_ms -
								ability.kill_cooldown_refund_ms);

							// Immediately grant a Magazine charge when its recharge completes.
							// Use the shared recharge function for all charge-based abilities.
							update_ability_recharge(ability, 0.f);
						}
					}

					// Keep M4's enemy-specific piercing consumption.
					// Some enemies consume more than one remaining hit.
					const int consumption =
						registry.enemies.get(entity_j).projectile_consumption;

					bool used_up = false;

					if (consumption < 0) {
						// Negative consumption always consumes the bullet,
						// including bullets with unlimited piercing.
						used_up = true;
					}
					else if (projectile.hits_remaining >= 0) {
						// Negative hits_remaining means unlimited piercing.
						// Only finite hit counts are reduced here.
						projectile.hits_remaining -= consumption;
						used_up = projectile.hits_remaining <= 0;
					}

					if (used_up) {
						entities_to_remove.push_back(entity_i);
					}
					else {
						projectile.hit_enemies.push_back(entity_j);
					}
				}
			}
		}
		else if (order_pair(entity_i, entity_j, registry.projectiles, registry.players)) {
			const Projectile& projectile = registry.projectiles.get(entity_i);

			if (projectile.owner == ProjectileOwner::Enemy) {
				// Record actual bullet damage for Stage 3.
				const float hp_before = registry.healths.has(entity_j)
					? registry.healths.get(entity_j).current_hp
					: 0.f;

				apply_damage(
					entity_j,
					projectile.damage,
					projectile.shooter);

				record_stage3_damage(
					entity_j,
					hp_before,
					TutorialTask::Stage3BulletHit);

				// Removal happens after the collision loop, so the projectile
				// still exists when jamImpact reads its position and colour.
				entities_to_remove.push_back(entity_i);
				particle_system.projectileImpact(entity_i);
			}
		}
		else if (order_pair(entity_i, entity_j, registry.projectiles, registry.walls)) {
			// Wall impacts use the same theme-specific effect.
			particle_system.projectileImpact(entity_i);
			entities_to_remove.push_back(entity_i);
		}
	}

	constrainOverloadPlayer();

	for (auto& entity : entities_to_remove)
	{
		registry.remove_all_components_of(entity);
	}
}
