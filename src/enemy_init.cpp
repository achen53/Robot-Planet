#include "enemy_init.hpp"
#include "boids.hpp"
#include "tiny_ecs_registry.hpp"
#include "spatial_grid.hpp"
#include "visual_theme.hpp"
#include "classic_enemy_art.hpp"

// Shared setup with each enemy's size and body hitbox ready before registration.
static Entity createEnemyBase(
	vec2 pos, EnemyType type, float family_scale = 1.f)
{
	auto entity = Entity();

	const bool is_burger = is_burger_enemy_type(type);
	const bool is_onion = type == EnemyType::Dasher;
	const bool is_soda = is_soda_enemy_type(type);

	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };

	motion.scale = vec2(50.f);

	if (is_burger)
		motion.scale = vec2(BASIC_ENEMY_SPRITE_SIZE);
	else if (is_onion)
		motion.scale = vec2(DASHER_SPRITE_SIZE);
	else if (is_soda)
		motion.scale = vec2(RANGED_SPRITE_SIZE);

	// Preserve M4's larger variants relative to their artwork family.
	motion.scale *= family_scale;

	// Adjust Food Planet enemy sizes while preserving Classic geometry.
	if (visual_theme::isFoodPlanet()) {

		// Keep the Burger comfortably larger than the player.
		if (type == EnemyType::Basic) {
			motion.scale *= 107.f / BASIC_ENEMY_SPRITE_SIZE;
		}

		// Adjust Soda enemies while preserving their relative sizes.
		else if (is_soda) {
			motion.scale *= 97.f / RANGED_SPRITE_SIZE;
		}
	}

	Collider& collider = registry.colliders.emplace(entity);
	collider.type = ColliderType::Mesh;
	collider.radius = 0.f;

	// Soda bodies rotate with their aim.
	// Burger and onion bodies remain upright.
	collider.is_rotated = is_soda;

	if (!visual_theme::isFoodPlanet()) {

		// Restore M4's original collision dimensions in Classic mode.
		// Keep Motion::scale unchanged because rendering and muzzle
		// positioning already account for the larger food sprite canvas.
		const float classic_body_size =
			(is_onion ? 75.f : 50.f) * family_scale;

		// Collision vertices are normalized by Motion::scale.
		const vec2 half =
			vec2(classic_body_size * 0.5f) / motion.scale;

		collider.vertices = {
			{ -half.x, -half.y },
			{ -half.x,  half.y },
			{ half.x,  half.y },
			{ half.x, -half.y }
		};

		// Reset the cached bounding radius for the new geometry.
		collider.radius = 0.f;
	}
	else if (type == EnemyType::Shielder) {

		// Food Planet: fit the Croissant's armored body and shield.
		// Exclude the blade, small decorations and dash trails.
		collider.vertices = {
			{ -0.18f, -0.29f },
			{ -0.31f, -0.20f },
			{ -0.39f, -0.02f },
			{ -0.39f,  0.17f },
			{ -0.31f,  0.31f },
			{ 0.31f,  0.31f },
			{ 0.39f,  0.17f },
			{ 0.39f, -0.02f },
			{ 0.31f, -0.20f },
			{ 0.18f, -0.29f }
		};

		// Keep the mesh symmetric and upright when the sprite flips.
		collider.is_rotated = false;

		// Recalculate the cached bounding radius.
		collider.radius = 0.f;
	}
	else if (is_burger) {

		// Food Planet: fit the stable Burger head and torso.
		// Exclude the antenna and animated limbs.
		const vec2 body_min = vec2(-32.f, -54.f) / 144.f;
		const vec2 body_max = vec2(32.f, 34.f) / 144.f;

		collider.vertices = {
			{ body_min.x, body_min.y },
			{ body_min.x, body_max.y },
			{ body_max.x, body_max.y },
			{ body_max.x, body_min.y }
		};
	}
	else if (is_onion) {
		// Fit the onion bulb and green neck across all six poses.
		// Nails and animated legs stay outside the stable body hitbox.
		const vec2 body_min = vec2(-43.f, -27.5f) / 105.f;
		const vec2 body_max = vec2(43.f, 34.5f) / 105.f;

		collider.vertices = {
			{ body_min.x, body_min.y },
			{ body_min.x, body_max.y },
			{ body_max.x, body_max.y },
			{ body_max.x, body_min.y }
		};
	}
	else if (type == EnemyType::Sniper) {

		// Food Planet: fit the main sushi roll.
		collider.vertices = {
			{ -0.17f, -0.28f },
			{ -0.27f, -0.21f },
			{ -0.27f,  0.23f },
			{ -0.17f,  0.29f },
			{ 0.17f,  0.29f },
			{ 0.27f,  0.23f },
			{ 0.27f, -0.21f },
			{ 0.17f, -0.28f }
		};

		// Keep the body collider upright while the forearm aims.
		collider.is_rotated = false;
		collider.radius = 0.f;
	}
	else if (type == EnemyType::Cannoneer) {

		// Food Planet: fit the Fry body and its central wheels.
		collider.vertices = {
			{ -0.11f, -0.40f },
			{ -0.15f, -0.365f },
			{ -0.21f, -0.12f },
			{ -0.21f,  0.105f },
			{ -0.145f, 0.31f },
			{ -0.10f,  0.35f },
			{ 0.10f,  0.35f },
			{ 0.145f, 0.31f },
			{ 0.21f,  0.105f },
			{ 0.21f, -0.12f },
			{ 0.15f, -0.365f },
			{ 0.11f, -0.40f }
		};

		collider.is_rotated = true;

		// Recalculate the cached bounding radius.
		collider.radius = 0.f;
	}
	else if (type == EnemyType::Sprayer) {

		// Food Planet: fit the main Donut body.
		collider.vertices = {
			{ -0.085f, -0.230f },
			{ -0.150f, -0.120f },
			{ -0.170f,  0.070f },
			{ -0.140f,  0.200f },
			{ -0.085f,  0.285f },
			{ 0.085f,  0.285f },
			{ 0.140f,  0.200f },
			{ 0.170f,  0.070f },
			{ 0.150f, -0.120f },
			{ 0.085f, -0.230f }
		};

		// The body stays upright regardless of the fork's aiming angle.
		collider.is_rotated = false;
		collider.radius = 0.f;
		}
	else if (is_soda) {

			// Fit the can and face.
			// Exclude the long straw, eyebrows, and most wheels.
			const vec2 body_min = vec2(-36.f, -34.5f) / 104.f;
			const vec2 body_max = vec2(36.f, 30.5f) / 104.f;

			collider.vertices = {
				{ body_min.x, body_min.y },
				{ body_min.x, body_max.y },
				{ body_max.x, body_max.y },
				{ body_max.x, body_min.y }
			};
			}

	// Base stats and reward.
	// Specialized factories adjust these after the shared setup.
	Enemy& enemy = registry.enemies.emplace(entity);
	enemy.type = type;
	enemy.xp_reward = 10;

	Stats& stats = registry.stats.emplace(entity);
	stats.contact_damage = 10.f;
	stats.move_speed = 125.f;
	stats.max_health = 40.f;
	stats.fire_rate = 1.f;

	Health& health = registry.healths.emplace(entity);
	health.current_hp = stats.max_health;

	registry.knockbacks.emplace(entity);

	// Preserve the original artwork colours.
	registry.colors.insert(entity, { 1.f, 1.f, 1.f });

	// Choose the initial sprite according to the active visual theme.
	const bool food_theme = visual_theme::isFoodPlanet();

	// Select the initial artwork for each enemy and visual theme.
	const TEXTURE_ASSET_ID idle_texture =
		food_theme && type == EnemyType::Shielder
		? TEXTURE_ASSET_ID::FOOD_SHIELDER_WALK_01
		: food_theme && type == EnemyType::Sniper
		? TEXTURE_ASSET_ID::FOOD_SNIPER_BODY_IDLE
		: food_theme && type == EnemyType::Cannoneer
		? TEXTURE_ASSET_ID::FOOD_CANNONEER_IDLE
		: food_theme && type == EnemyType::Sprayer
		? TEXTURE_ASSET_ID::FOOD_SPRAYER_BODY_IDLE
		: is_soda
		? (food_theme
			? TEXTURE_ASSET_ID::ENEMY_RANGED
			: TEXTURE_ASSET_ID::CLASSIC_RANGED)
		: is_onion
		? (food_theme
			? TEXTURE_ASSET_ID::ENEMY_DASHER
			: TEXTURE_ASSET_ID::CLASSIC_DASHER)
		: (food_theme
			? TEXTURE_ASSET_ID::ENEMY_BASIC
			: TEXTURE_ASSET_ID::CLASSIC_BASIC);

	registry.renderRequests.insert(
		entity,
		{
			idle_texture,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		});

	// Keep Classic variant collision geometry independent of weapon rotation.
	if (!visual_theme::isFoodPlanet() &&
		classic_enemy_art::isVariant(type)) {

		collider.is_rotated = false;

		if (classic_enemy_art::isRangedVariant(type)) {

			// Body-only bounds measured relative to the sprite canvas center.
			vec2 body_min_px;
			vec2 body_max_px;

			switch (type) {
			case EnemyType::Sprayer:
				body_min_px = { -43.f, -50.f };
				body_max_px = { 43.f,  37.f };
				break;

			case EnemyType::Cannoneer:
				body_min_px = { -45.f, -79.f };
				body_max_px = { 45.f,  46.f };
				break;

			case EnemyType::Sniper:
				body_min_px = { -43.f, -76.f };
				body_max_px = { 43.f,  38.f };
				break;

			default:
				body_min_px = { -43.f, -50.f };
				body_max_px = { 43.f,  37.f };
				break;
			}

			// Convert the measured sprite pixels to normalized mesh coordinates.
			const vec2 pixel_to_local =
				classic_enemy_art::drawSize(motion, type) /
				(256.f * glm::abs(motion.scale));

			const vec2 body_min = body_min_px * pixel_to_local;
			const vec2 body_max = body_max_px * pixel_to_local;

			collider.vertices = {
				{ body_min.x, body_min.y },
				{ body_min.x, body_max.y },
				{ body_max.x, body_max.y },
				{ body_max.x, body_min.y }
			};

			// Recalculate the bounding radius from the new mesh.
			collider.radius = 0.f;
		}
	}

	// Every enemy is in the one boid group for now.
	registry.boids.insert(entity, { BoidType::Swarm });

	// Register after the final type, size, and body vertices are ready.
	spatial_grid.registerEntity(entity, EntityType::Dynamic);

	return entity;
}

Entity createBasicEnemy(vec2 pos)
{
	return createEnemyBase(pos, EnemyType::Basic);
}

Entity createRangedEnemy(vec2 pos)
{
	auto entity = createEnemyBase(pos, EnemyType::Ranged);

	// The shared base has 40 HP; M4's ordinary ranged enemy has 30.
	Stats& stats = registry.stats.get(entity);
	stats.max_health = 30.f;
	registry.healths.get(entity).current_hp = stats.max_health;

	Enemy& enemy = registry.enemies.get(entity);
	enemy.xp_reward = 20;

	Weapon& weapon = registry.weapons.emplace(entity);
	// Select the firing pose and muzzle position for the active theme.
	weapon.animation = visual_theme::isFoodPlanet()
		? WeaponAnimationProfile::RangedEnemySoda
		: WeaponAnimationProfile::RangedEnemyCannon;

	return entity;
}

Entity createDasherEnemy(vec2 pos)
{
	auto entity = createEnemyBase(pos, EnemyType::Dasher);

	registry.knockbacks.get(entity).mass = 2.f;

	Enemy& enemy = registry.enemies.get(entity);
	enemy.xp_reward = 50;
	enemy.projectile_consumption = 3;

	Stats& stats = registry.stats.get(entity);
	stats.move_speed = 220.f;
	stats.contact_damage = 15.f;
	stats.max_health = 100.f;
	registry.healths.get(entity).current_hp = stats.max_health;

	registry.dasherBehaviours.emplace(entity);

	// The shared setup selects the onion idle sprite.
	// The AI selects its six running frames when it moves.
	return entity;
}

Entity createShielderEnemy(vec2 pos)
{
	// Use burger artwork at M4's larger relative size.
	auto entity = createEnemyBase(
		pos, EnemyType::Shielder, 1.5f);

	registry.knockbacks.get(entity).mass = 3.f;

	Enemy& enemy = registry.enemies.get(entity);
	enemy.xp_reward = 30;
	enemy.projectile_consumption = 10;

	Stats& stats = registry.stats.get(entity);
	stats.move_speed = 150.f;
	stats.contact_damage = 10.f;
	stats.max_health = 150.f;
	registry.healths.get(entity).current_hp = stats.max_health;

	return entity;
}

Entity createSprayerEnemy(vec2 pos)
{
	auto entity = createEnemyBase(
		pos, EnemyType::Sprayer, 1.2f);

	Knockback& knockback = registry.knockbacks.get(entity);
	knockback.drag = 3.f;
	knockback.mass = 2.f;

	Stats& stats = registry.stats.get(entity);
	stats.max_health = 45.f;
	stats.damage = 20.f;
	stats.bullet_size = 9.6f;
	registry.healths.get(entity).current_hp = stats.max_health;

	registry.enemies.get(entity).xp_reward = 30;

	Weapon& weapon = registry.weapons.emplace(entity);
	weapon.type = WeaponType::Sprayer;
	// Select the firing pose and muzzle position for the active theme.
	weapon.animation = visual_theme::isFoodPlanet()
		? WeaponAnimationProfile::RangedEnemySoda
		: WeaponAnimationProfile::RangedEnemyCannon;

	return entity;
}

Entity createCannoneerEnemy(vec2 pos)
{
	auto entity = createEnemyBase(
		pos, EnemyType::Cannoneer, 1.5f);

	Knockback& knockback = registry.knockbacks.get(entity);
	knockback.drag = 3.f;
	knockback.mass = 2.f;

	Stats& stats = registry.stats.get(entity);
	stats.max_health = 70.f;
	stats.bullet_speed = 450.f;
	registry.healths.get(entity).current_hp = stats.max_health;

	registry.enemies.get(entity).xp_reward = 50;

	Weapon& weapon = registry.weapons.emplace(entity);
	weapon.type = WeaponType::Cannon;
	// Select the firing pose and muzzle position for the active theme.
	weapon.animation = visual_theme::isFoodPlanet()
		? WeaponAnimationProfile::RangedEnemySoda
		: WeaponAnimationProfile::RangedEnemyCannon;

	return entity;
}

Entity createSniperEnemy(vec2 pos)
{
	auto entity = createEnemyBase(
		pos, EnemyType::Sniper, 1.2f);

	Knockback& knockback = registry.knockbacks.get(entity);
	knockback.drag = 3.f;
	knockback.mass = 2.f;

	Stats& stats = registry.stats.get(entity);
	stats.max_health = 30.f;
	stats.bullet_size = 16.f;
	registry.healths.get(entity).current_hp = stats.max_health;

	registry.enemies.get(entity).xp_reward = 30;

	Weapon& weapon = registry.weapons.emplace(entity);
	weapon.type = WeaponType::Sniper;
	// Select the firing pose and muzzle position for the active theme.
	weapon.animation = visual_theme::isFoodPlanet()
		? WeaponAnimationProfile::RangedEnemySoda
		: WeaponAnimationProfile::RangedEnemyCannon;

	return entity;
}

Entity createBossEnemy(vec2 position)
{
	Entity boss = Entity();

	Motion& motion = registry.motions.emplace(boss);
	motion.position = position;
	motion.scale = { 150.f, 150.f };
	motion.velocity = { 0.f, 0.f };

	Collider& collider = registry.colliders.emplace(boss);
	collider.type = ColliderType::Mesh;

	spatial_grid.registerEntity(boss, EntityType::Dynamic);

	Stats& stats = registry.stats.emplace(boss);
	stats.max_health = 5000.f;
	stats.contact_damage = 12.f;
	stats.damage = 50.f;
	stats.move_speed = 100.f;

	Health& health = registry.healths.emplace(boss);
	health.current_hp = stats.max_health;

	registry.knockbacks.emplace(boss).mass = 100.f;

	Enemy& enemy = registry.enemies.emplace(boss);
	enemy.type = EnemyType::Boss;
	enemy.xp_reward = 0;

	registry.bossBehaviours.emplace(boss).attack_phase_start_hp =
		health.current_hp;

	registry.renderRequests.emplace(
		boss,
		RenderRequest{
			TEXTURE_ASSET_ID::BOSS_IDLE,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE,
			10
		});

	return boss;
}

Entity createBossPillar(vec2 position, float size, float max_health)
{
	Entity pillar;
	Motion& motion = registry.motions.emplace(pillar);
	motion.position = position;
	motion.scale = vec2(size);

	// Boss pillars use the default rectangular mesh collider.
	// Its dimensions come from the mesh vertices and Motion::scale.
	Collider& collider = registry.colliders.emplace(pillar);
	collider.type = ColliderType::Mesh;

	// Keep the pillar hitbox upright.
	collider.is_rotated = false;
	spatial_grid.registerEntity(pillar, EntityType::Dynamic);

	Stats& stats = registry.stats.emplace(pillar);
	stats.max_health = max_health;
	stats.move_speed = 0.f;
	stats.contact_damage = 0.f;
	registry.healths.emplace(pillar).current_hp = max_health;
	registry.enemies.emplace(pillar).type = EnemyType::BossPillar;
	registry.renderRequests.emplace(pillar, RenderRequest{
		TEXTURE_ASSET_ID::BOSS_PILLAR, EFFECT_ASSET_ID::TEXTURED, GEOMETRY_BUFFER_ID::SPRITE, 10
		});
	return pillar;
}
