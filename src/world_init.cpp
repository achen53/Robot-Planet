#include "world_init.hpp"
#include "tiny_ecs_registry.hpp"
#include "map_generation_system.hpp"
#include "spatial_grid.hpp"
#include "weapon_system.hpp"
#include "visual_theme.hpp"
#include <random>

// Set up the player entity and its starting components.
// Movement and shooting systems can use this same entity later. NOTE: IMPOORTANT
Entity createPlayer(vec2 pos)
{
	auto entity = Entity();

	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };

	// Keep the gameplay scale used by the existing body polygon.
	// The renderer controls the robot artwork's drawing size separately.
	motion.scale = { 50.f, 50.f };

	Collider& collider = registry.colliders.emplace(entity);
	collider.type = ColliderType::Mesh;

	// Preserve the existing body polygon and keep it upright while aiming.
	collider.vertices = {
		{ -0.130f, -0.180f },
		{ 0.170f, -0.180f },
		{ 0.219f, -0.078f },
		{ 0.340f,  0.040f },
		{ 0.141f,  0.650f },
		{ -0.047f,  0.650f },
		{ -0.168f,  0.113f },
		{ -0.280f, -0.010f },
		{ -0.164f, -0.090f }
	};
	collider.is_rotated = false;
	spatial_grid.registerEntity(entity, EntityType::Dynamic);

	Player& player = registry.players.emplace(entity);
	registry.areaStates.emplace(entity);

	Stats& stats = registry.stats.emplace(entity);
	stats.contact_damage = 0.f;
	player.starting_max_health = stats.max_health;

	// Give the player a small amount of passive health regeneration.
	stats.health_regen_ratio = Player::passive_health_regen_ratio;

	Health& health = registry.healths.emplace(entity);
	health.current_hp = stats.max_health;

	// Weapon recoil pushes the player through this.
	registry.knockbacks.emplace(entity).drag = 3.f;

	// The player carries weapons as separate entities listed in an inventory,
	// starting with the basic gun.
	weapon_system.addWeapon(
		entity,
		WeaponType::Gun,
		WeaponAnimationProfile::PlayerBlaster
	);

	// The player can level up stats from the level-up menu. Each level-up adds
	// a fixed amount to the stat, up to a maximum number of times, so a stat
	// ends at its start value + per_level * max_level.
	StatUpgrades& upgrades = player.upgrades;
	upgrades.set(StatUpgradeType::Health, stats.max_health * 0.2f, 5); // 100 -> 200
	upgrades.set(StatUpgradeType::Damage, 2.f, 5); // 10 -> 20
	upgrades.set(StatUpgradeType::MoveSpeed, 20.f, 5); // 200 -> 300
	upgrades.set(StatUpgradeType::BulletSpeed, 80.f, 5); // 400 -> 800
	upgrades.set(StatUpgradeType::HealthRegen, -1.f, 2); // 5 -> 3 seconds in combat
	upgrades.set(StatUpgradeType::FireRate, 0.4f, 5); // 2 -> 4 shots/s
	upgrades.set(StatUpgradeType::BulletSize, 2.4f, 5); // 12 -> 24
	upgrades.set(StatUpgradeType::MaxBulletHits, 1.f, 2); // 1 -> 3

	// White tint preserves the robot artwork's original colours.
	registry.colors.insert(entity, { 1.f, 1.f, 1.f });

	// Draw the robot using its textured sprite.
	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::PLAYER,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE
		});

	// Create a separate sprite for the player's blaster.
	// It has no collider because only the robot's body should be hittable.
	Entity blaster_sprite;
	registry.players.get(entity).blaster_sprite = blaster_sprite;

	Motion& blaster_motion = registry.motions.emplace(blaster_sprite);
	blaster_motion.position = pos;
	blaster_motion.velocity = { 0.f, 0.f };
	blaster_motion.scale = { 55.f, 27.5f };

	// The rendering system will update its position and angle each frame.
	registry.renderRequests.insert(blaster_sprite, {
		TEXTURE_ASSET_ID::BLASTER_IDLE,
		EFFECT_ASSET_ID::TEXTURED,
		GEOMETRY_BUFFER_ID::SPRITE,
		2 // In front of the player initially.
		});

	return entity;
}

Entity createWall(vec2 position, vec2 size, TEXTURE_ASSET_ID wall_texture)
{
	auto entity = Entity();

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };
	motion.scale = size;

	Collider& collider = registry.colliders.emplace(entity);
	collider.type = ColliderType::Mesh;

	registry.walls.emplace(entity);

	// Use artwork for normal 50x50 wall tiles.
	// Keep larger map boundaries as their original rectangles for now.
	const bool is_tile_wall =
		size.x == map_generation::tile_size &&
		size.y == map_generation::tile_size;

	if (is_tile_wall) {

		// White tint keeps the original colours of the PNG.
		registry.colors.insert(entity, { 1.f, 1.f, 1.f });

		registry.renderRequests.insert(entity, {
			wall_texture,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE,
			10 // High layer priority
			});

	}
	else {

		// Keep the existing rendering for large boundary walls.
		// Collision boxes unchanged.
		registry.colors.insert(entity, { 0.f, 0.f, 0.f });

		registry.renderRequests.insert(entity, {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::COLOURED,
			GEOMETRY_BUFFER_ID::RECTANGLE
			});
	}

	spatial_grid.registerEntity(entity, EntityType::Static);

	return entity;
}

// Create one large floor with a repeating texture.
// This avoids creating hundreds of separate floor entities.
Entity createTiledFloor(vec2 position, vec2 size, TEXTURE_ASSET_ID texture)
{
	Entity entity;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };
	motion.scale = size;

	// Draw the floor behind all walls, characters and weapons.
	// No collider is needed because the floor is walkable.
	registry.renderRequests.insert(
		entity,
		{
			texture,
			EFFECT_ASSET_ID::TEXTURED,
			GEOMETRY_BUFFER_ID::SPRITE,
			-10
		}
	);

	return entity;
}

// Create a visual-only boundary.
Entity createBoundaryVisual(vec2 position, vec2 size, TEXTURE_ASSET_ID texture)
{
	Entity entity;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.angle = 0.f;
	motion.velocity = { 0.f, 0.f };
	motion.scale = size;

	// Keep the original artwork colours.
	registry.colors.insert(entity, { 1.f, 1.f, 1.f });

	// Draw over the existing black outer-wall rectangles.
	registry.renderRequests.insert(entity, {
		texture,
		EFFECT_ASSET_ID::TEXTURED,
		GEOMETRY_BUFFER_ID::SPRITE,
		10 // high layer priority
		});

	return entity;
}

Entity createUpgradeDrop(vec2 position, UpgradeDropType type)
{
	auto entity = Entity();
	constexpr float diameter = 50.f;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.scale = { diameter, diameter };

	// Circular upgrade drops do not require mesh vertices.
	Collider& collider = registry.colliders.emplace(
		entity, ColliderType::Circle);
	collider.radius = diameter / 2.f;
	spatial_grid.registerEntity(entity, EntityType::Dynamic);

	registry.upgradeDrops.emplace(entity).type = type;
	registry.colors.insert(entity, type == UpgradeDropType::Ability
		? vec3(0.70f, 0.35f, 1.f)
		: vec3(0.f, 1.f, 0.f));
	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::CIRCLE,
			GEOMETRY_BUFFER_ID::CIRCLE
		});

	return entity;
}

Entity createWeaponPickup(vec2 position, WeaponType type)
{
	auto entity = Entity();
	constexpr float diameter = 40.f;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.scale = { diameter, diameter };

	registry.weaponPickups.emplace(entity).type = type;

	const std::array<float, 3>& color = WeaponSystem::getInfo(type).color;
	registry.colors.insert(entity, vec3(color[0], color[1], color[2]));
	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::CIRCLE,
			GEOMETRY_BUFFER_ID::CIRCLE
		});

	return entity;
}

Entity createStructure1Sprite(vec2 position, vec2 size,
	TEXTURE_ASSET_ID texture)
{
	Entity entity;

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.scale = size;

	// All Food Planet structures use fitted collision meshes.
	const bool food_structure =
		visual_theme::isFoodPlanet() &&
		(texture == TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER ||
			texture == TEXTURE_ASSET_ID::STRUCTURE_REACTOR_HUB ||
			texture == TEXTURE_ASSET_ID::STRUCTURE_COMMAND_CORE);

	if (food_structure) {

		vec2 tray_min;
		vec2 tray_max;

		Collider& collider = registry.colliders.emplace(entity);
		collider.type = ColliderType::Mesh;
		collider.is_rotated = false;

		// Structure 1: original pizza box.
		if (texture == TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER) {

			tray_min = { 0.059f, 0.112f };
			tray_max = { 0.969f, 0.913f };

			collider.vertices = {
				vec2(0.112f, 0.112f) - vec2(0.5f),
				vec2(0.059f, 0.874f) - vec2(0.5f),
				vec2(0.082f, 0.913f) - vec2(0.5f),
				vec2(0.950f, 0.913f) - vec2(0.5f),
				vec2(0.969f, 0.874f) - vec2(0.5f),
				vec2(0.904f, 0.112f) - vec2(0.5f)
			};
		}

		// Structure 2: Asian food base.
		else if (texture == TEXTURE_ASSET_ID::STRUCTURE_REACTOR_HUB) {

			// Preserve the original sprite size and entrance alignment.
			tray_min = { 0.0605f, 0.5664f };
			tray_max = { 0.9424f, 0.8877f };

			// Cover the takeaway box, side flaps and bamboo platform.
			// Exclude protruding chopsticks and straw decorations.
			collider.vertices = {
				vec2(31.f, 438.f) / 512.f - vec2(0.5f),
				vec2(34.f, 220.f) / 512.f - vec2(0.5f),
				vec2(77.f, 147.f) / 512.f - vec2(0.5f),
				vec2(185.f, 80.f) / 512.f - vec2(0.5f),
				vec2(302.f, 80.f) / 512.f - vec2(0.5f),
				vec2(325.f, 87.f) / 512.f - vec2(0.5f),
				vec2(442.f, 149.f) / 512.f - vec2(0.5f),
				vec2(493.f, 238.f) / 512.f - vec2(0.5f),
				vec2(483.f, 430.f) / 512.f - vec2(0.5f),
				vec2(482.f, 441.f) / 512.f - vec2(0.5f),
				vec2(474.f, 450.f) / 512.f - vec2(0.5f),
				vec2(467.f, 454.5f) / 512.f - vec2(0.5f),
				vec2(42.f, 454.5f) / 512.f - vec2(0.5f),
				vec2(33.f, 447.f) / 512.f - vec2(0.5f)
			};

			// Recalculate the bounding radius for the expanded mesh.
			collider.radius = 0.f;
		}

		// Structure 3: dessert base.
		else {

			tray_min = { 0.0533f, 0.1286f };
			tray_max = { 0.9396f, 0.8413f };

			collider.vertices = {
				vec2(0.1889f, 0.1388f) - vec2(0.5f),
				vec2(0.1430f, 0.2510f) - vec2(0.5f),
				vec2(0.0686f, 0.5518f) - vec2(0.5f),
				vec2(0.0533f, 0.7812f) - vec2(0.5f),
				vec2(0.0726f, 0.8413f) - vec2(0.5f),
				vec2(0.9161f, 0.8413f) - vec2(0.5f),
				vec2(0.9396f, 0.7863f) - vec2(0.5f),
				vec2(0.9233f, 0.6027f) - vec2(0.5f),
				vec2(0.8509f, 0.2255f) - vec2(0.5f),
				vec2(0.8060f, 0.1643f) - vec2(0.5f),
				vec2(0.5714f, 0.1286f) - vec2(0.5f)
			};
		}

		const vec2 tray_center =
			(tray_min + tray_max) * 0.5f;

		if (texture == TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER) {

			// Preserve the original Structure 1 alignment.
			motion.scale =
				(size - vec2(0.2f)) / (tray_max - tray_min);

			motion.position =
				position + (vec2(0.5f) - tray_center) * motion.scale;
		}
		else {

			// Fit the new structures by width without stretching the art.
			const float sprite_scale =
				(size.x - 0.2f) / (tray_max.x - tray_min.x);

			motion.scale = vec2(sprite_scale);

			// Align the lower edge with the original structure entrance.
			motion.position.x =
				position.x +
				(0.5f - tray_center.x) * sprite_scale;

			motion.position.y =
				position.y + (size.y - 0.2f) / 2.f +
				(0.5f - tray_max.y) * sprite_scale;
		}

		registry.walls.emplace(entity);
		spatial_grid.registerEntity(entity, EntityType::Static);
	}

	// Food structures render below players, enemies and projectiles.
	registry.renderRequests.insert(entity, {
		texture,
		EFFECT_ASSET_ID::TEXTURED,
		GEOMETRY_BUFFER_ID::SPRITE,
		food_structure ? -1 : 11
		});

	return entity;
}

Entity createTeleportBlock(vec2 position, vec2 size, vec2 destination, AreaType destination_area, bool enabled)
{
	auto entity = Entity();

	Motion& motion = registry.motions.emplace(entity);
	motion.position = position;
	motion.scale = size;

	Collider& collider = registry.colliders.emplace(entity);
	collider.type = ColliderType::Mesh;
	spatial_grid.registerEntity(entity, EntityType::Static);

	Teleporter& teleporter = registry.teleporters.emplace(entity);
	teleporter.destination = destination;
	teleporter.destination_area = destination_area;
	teleporter.enabled = enabled;

	registry.colors.insert(entity, { 0.2f, 0.8f, 0.2f });

	registry.renderRequests.insert(
		entity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::COLOURED,
			GEOMETRY_BUFFER_ID::RECTANGLE,

			// Draw Food Planet entrances behind their structures.
			(visual_theme::isFoodPlanet() &&
				destination_area != AreaType::Overworld) ? -2 : 0
		});

	return entity;
}

// Create a projectile with shared gameplay and theme-specific artwork.
Entity createProjectile(ProjectileOwner owner, vec2 pos,
	vec2 velocity, float damage, float size)
{
	Entity entity = Entity();

	// Keep the gameplay position, velocity and bullet size.
	// The renderer handles visual rotation separately.
	Motion& motion = registry.motions.emplace(entity);
	motion.position = pos;
	motion.velocity = velocity;
	motion.angle = 0.f;
	motion.scale = { size, size };

	// Store the projectile's owner and damage.
	Projectile& projectile = registry.projectiles.emplace(entity);
	projectile.owner = owner;
	projectile.damage = damage;

	// Create a circular hitbox without allocating mesh vertices.
	Collider& collider = registry.colliders.emplace(
		entity, ColliderType::Circle);
	collider.radius = size / 2.f;

	spatial_grid.registerEntity(entity, EntityType::Dynamic);

	// Both themes share projectile movement, damage and collision geometry.
	const bool player_shot = owner == ProjectileOwner::Player;

	if (visual_theme::isFoodPlanet()) {

		// Player shots use red tomatoes; enemy shots use green tomatoes.
		projectile.jam_color = player_shot
			? vec3(0.78f, 0.10f, 0.06f)
			: vec3(0.36f, 0.62f, 0.08f);

		// Preserve the hand-drawn artwork's original colours.
		registry.colors.insert(entity, { 1.f, 1.f, 1.f });

		registry.renderRequests.insert(
			entity,
			{
				player_shot
					? TEXTURE_ASSET_ID::BULLET_TOMATO_RED
					: TEXTURE_ASSET_ID::BULLET_TOMATO_GREEN,
				EFFECT_ASSET_ID::TEXTURED,
				GEOMETRY_BUFFER_ID::SPRITE
			}
		);
	}
	else {
		registry.colors.insert(
			entity,
			player_shot
			? vec3(0.f, 0.f, 1.f)
			: vec3(1.f, 0.f, 0.f)
		);

		registry.renderRequests.insert(
			entity,
			{
				TEXTURE_ASSET_ID::TEXTURE_COUNT,
				EFFECT_ASSET_ID::CIRCLE,
				GEOMETRY_BUFFER_ID::CIRCLE
			}
		);
	}

	return entity;
}

Entity createShockwave(vec2 origin, const ShockwaveEffect& effect, std::optional<Entity> caster)
{
	Entity waveEntity;

	auto& wave = registry.shockwaves.emplace(waveEntity);
	wave.effect = effect;
	wave.origin = origin;
	wave.maxRadius *= effect.radius_multiplier;
	if (caster && registry.players.has(*caster)) {
		const Player& player = registry.players.get(*caster);
		const float multiplier = 1.f + effect.bonus_per_level * (player.level - 1);
		wave.maxRadius *= multiplier;
		wave.maxStrength *= multiplier;
	}

	auto& motion = registry.motions.emplace(waveEntity);
	motion.position = origin;
	motion.velocity = vec2(0.f);
	motion.angle = 0.f;
	motion.scale = vec2(0.f); // Expands during updateShockwaves().

	registry.renderRequests.insert(
		waveEntity,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::RING,
			GEOMETRY_BUFFER_ID::SPRITE,
			-1
		}
	);

	return waveEntity;
}

// Create the Fire Zone ability's area-of-effect entity.
Entity createFireZone(vec2 origin, float radius)
{
	Entity entity;
	registry.fireZones.emplace(entity);

	Motion& motion = registry.motions.emplace(entity);
	motion.position = origin;
	motion.scale = vec2(2.f * radius);

	registry.renderRequests.insert(entity, {
		TEXTURE_ASSET_ID::TEXTURE_COUNT,
		EFFECT_ASSET_ID::FIRE,
		GEOMETRY_BUFFER_ID::SPRITE,
		-1 // Above the floor and below enemies.
		});

	return entity;
}

// Create a guided missile using the active theme's projectile artwork.
Entity createGuidedMissile(vec2 position, Entity target, float speed,
	float damage, float size, float lifetime_ms)
{
	// The shared factory sets up damage, the circular hitbox,
	// textured sprite rendering and a white texture tint.
	Entity base_projectile = createProjectile(
		ProjectileOwner::Enemy,
		position,
		vec2(0.f),
		damage,
		size
	);

	// Guided missiles retain their unique colour in both themes.
	if (visual_theme::isFoodPlanet()) {
		// Yellow tomato and matching yellow jam.
		registry.renderRequests.get(base_projectile).used_texture =
			TEXTURE_ASSET_ID::BULLET_TOMATO_YELLOW;

		registry.projectiles.get(base_projectile).jam_color =
		{ 0.92f, 0.62f, 0.06f };
	}
	else {
		// Restore the original orange guided projectile.
		registry.colors.get(base_projectile) =
		{ 1.f, 0.65f, 0.1f };
	}

	// Keep the existing guided movement and lifetime.
	GuidedMissile& guided =
		registry.guidedMissiles.emplace(base_projectile);

	guided.target = target;
	guided.tracking_speed = speed;
	guided.lifetime = lifetime_ms;

	// Keep the existing trail emitter.
	registry.particleEmitters.emplace(base_projectile);

	return base_projectile;
}
