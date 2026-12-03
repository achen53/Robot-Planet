#include "structure_spawn_system.hpp"

#include "enemy_init.hpp"
#include "map_generation_system.hpp"
#include "tiny_ecs_registry.hpp"

#include <algorithm>

namespace
{
	constexpr float warning_duration_ms = 1000.f;
	constexpr float warning_flash_interval_ms = 200.f;
	constexpr float warning_square_size = 50.f;
	constexpr int warning_render_layer = 20;

	Entity createWarningSquare(vec2 position)
	{
		Entity entity;
		Motion& motion = registry.motions.emplace(entity);
		motion.position = position;
		motion.scale = { warning_square_size, warning_square_size };
		motion.velocity = { 0.f, 0.f };
		motion.angle = 0.f;
		registry.colors.insert(entity, { 1.f, 0.f, 0.f });
		return entity;
	}

	void addWarningRenderRequest(Entity entity)
	{
		registry.renderRequests.insert(entity, {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::COLOURED,
			GEOMETRY_BUFFER_ID::RECTANGLE,
			warning_render_layer
		});
	}
}

StructureSpawnSystem::StructureSpawnSystem()
{
    structures = {
        {
            map_generation::structure_room_centers[0] - map_generation::structure_room_sizes[0] / 2.f,
            map_generation::structure_room_sizes[0],
            {
                // Wave 1: 4 Basic
                {
                    { EnemyType::Basic, { 200.f, 200.f } },
                    { EnemyType::Basic, { 800.f, 200.f } },
                    { EnemyType::Basic, { 200.f, 800.f } },
                    { EnemyType::Basic, { 800.f, 800.f } },
                },
                // Wave 2: 2 Basic + 1 Ranged + 1 Sprayer
                {
                    { EnemyType::Basic, { 150.f, 500.f } },
                    { EnemyType::Basic, { 850.f, 500.f } },
                    { EnemyType::Ranged, { 500.f, 150.f } },
                    { EnemyType::Sprayer, { 500.f, 850.f } },
                },
                // Wave 3: 3 Basic + 1 Sniper + 1 Cannoneer
                {
                    { EnemyType::Basic, { 200.f, 500.f } },
                    { EnemyType::Basic, { 800.f, 500.f } },
                    { EnemyType::Basic, { 500.f, 800.f } },
                    { EnemyType::Sniper, { 150.f, 150.f } },
                    { EnemyType::Cannoneer, { 850.f, 150.f } },
                },
                // Wave 4: 1 Sniper + 1 Ranged + 1 Sprayer + 1 Shielder + 1 Cannoneer
                {
                    { EnemyType::Sniper, { 800.f, 500.f } },
                    { EnemyType::Ranged, { 150.f, 150.f } },
                    { EnemyType::Sprayer, { 850.f, 150.f } },
                    { EnemyType::Shielder, { 500.f, 350.f } },
                    { EnemyType::Cannoneer, { 500.f, 850.f } },
                },
                // Wave 5 (final): 2 Sprayer + 1 Dasher
                {
                    { EnemyType::Dasher, { 500.f, 850.f } },
                    { EnemyType::Sprayer, { 850.f, 150.f } },
                    { EnemyType::Sprayer, { 150.f, 850.f } },
                },
            },
        },
        {
            map_generation::structure_room_centers[1] - map_generation::structure_room_sizes[1] / 2.f,
            map_generation::structure_room_sizes[1],
            // Arena is 1500x1500 with four rocks around the centre (positions are offsets from its top-left corner).
            // Spawn spots are a ring 150 units inside the walls, every 150 units (x or y = 150, 300, ... 1350).
            // The rocks sit well inside that ring, and the centre (750,750) stays clear for the player.
            {
                // Wave 1: 4 Basic + 4 Ranged + 2 Cannoneer + 2 Sniper + 2 Sprayer
                {
                    { EnemyType::Cannoneer, { 450.f, 150.f } },
                    { EnemyType::Cannoneer, { 1050.f, 1350.f } },
                    { EnemyType::Sniper, { 1050.f, 150.f } },
                    { EnemyType::Sniper, { 450.f, 1350.f } },
                    { EnemyType::Sprayer, { 750.f, 150.f } },
                    { EnemyType::Sprayer, { 750.f, 1350.f } },
                    { EnemyType::Basic, { 150.f, 450.f } },
                    { EnemyType::Basic, { 150.f, 1050.f } },
                    { EnemyType::Basic, { 1350.f, 450.f } },
                    { EnemyType::Basic, { 1350.f, 1050.f } },
                    { EnemyType::Ranged, { 150.f, 150.f } },
                    { EnemyType::Ranged, { 1350.f, 150.f } },
                    { EnemyType::Ranged, { 150.f, 1350.f } },
                    { EnemyType::Ranged, { 1350.f, 1350.f } },
                },
                // Wave 2: 2 Dasher + 2 Sniper + 2 Sprayer + 2 Cannoneer
                {
                    { EnemyType::Dasher, { 150.f, 750.f } },
                    { EnemyType::Dasher, { 1350.f, 750.f } },
                    { EnemyType::Sniper, { 1350.f, 150.f } },
                    { EnemyType::Sniper, { 150.f, 1350.f } },
                    { EnemyType::Sprayer, { 750.f, 150.f } },
                    { EnemyType::Sprayer, { 750.f, 1350.f } },
                    { EnemyType::Cannoneer, { 150.f, 150.f } },
                    { EnemyType::Cannoneer, { 1350.f, 1350.f } },
                },
                // Wave 3: 2 Shielder + 2 Sniper + 2 Sprayer + 2 Cannoneer
                {
                    { EnemyType::Shielder, { 750.f, 150.f } },
                    { EnemyType::Shielder, { 750.f, 1350.f } },
                    { EnemyType::Sniper, { 150.f, 150.f } },
                    { EnemyType::Sniper, { 1350.f, 1350.f } },
                    { EnemyType::Sprayer, { 1350.f, 150.f } },
                    { EnemyType::Sprayer, { 150.f, 1350.f } },
                    { EnemyType::Cannoneer, { 150.f, 750.f } },
                    { EnemyType::Cannoneer, { 1350.f, 750.f } },
                },
                // Wave 4: 4 Dasher + 4 Sniper
                {
                    { EnemyType::Dasher, { 150.f, 750.f } },
                    { EnemyType::Dasher, { 1350.f, 750.f } },
                    { EnemyType::Dasher, { 750.f, 150.f } },
                    { EnemyType::Dasher, { 750.f, 1350.f } },
                    { EnemyType::Sniper, { 450.f, 150.f } },
                    { EnemyType::Sniper, { 1050.f, 150.f } },
                    { EnemyType::Sniper, { 450.f, 1350.f } },
                    { EnemyType::Sniper, { 1050.f, 1350.f } },
                },
                // Wave 5 (final): 4 Ranged + 2 Shielder + 2 Cannoneer + 2 Dasher + 2 Sniper
                {
                    { EnemyType::Ranged, { 150.f, 150.f } },
                    { EnemyType::Ranged, { 1350.f, 150.f } },
                    { EnemyType::Ranged, { 150.f, 1350.f } },
                    { EnemyType::Ranged, { 1350.f, 1350.f } },
                    { EnemyType::Shielder, { 600.f, 150.f } },
                    { EnemyType::Shielder, { 900.f, 1350.f } },
                    { EnemyType::Cannoneer, { 150.f, 750.f } },
                    { EnemyType::Cannoneer, { 1350.f, 750.f } },
                    { EnemyType::Dasher, { 750.f, 150.f } },
                    { EnemyType::Dasher, { 750.f, 1350.f } },
                    { EnemyType::Sniper, { 150.f, 450.f } },
                    { EnemyType::Sniper, { 1350.f, 1050.f } },
                },
            },
        },
        {
            map_generation::structure_room_centers[2] - map_generation::structure_room_sizes[2] / 2.f,
            map_generation::structure_room_sizes[2],
            // TODO: Add new enemy spawn logic for Structure 3 suited to its circular arena.
            {
                {
					{ EnemyType::Boss, map_generation::structure_room_sizes[2] / 2.f + vec2(0.f, -300.f) }
				}
                },
                },
    };
}

void StructureSpawnSystem::startStructure(unsigned int structure_number)
{
    if (structure_number == 0 || structure_number > structures.size())
        return;

    const std::size_t structure_index = structure_number - 1;
    structure_world_coordinates = std::get<0>(structures[structure_index]);
    structure_size = std::get<1>(structures[structure_index]);
    structure_spawn = std::get<2>(structures[structure_index]);
    active_wave_enemies.clear();
    current_wave = 0;
    has_started = true;
    completion_pending = false;
    is_active = !structure_spawn.empty();

    if (is_active)
        beginWaveWarning();
}

void StructureSpawnSystem::beginWaveWarning()
{
    clearWarningMarkers();
    if (current_wave >= structure_spawn.size())
        return;

    for (const StructureEnemySpawn& enemy_spawn : structure_spawn[current_wave]) {
        const vec2 center = structure_world_coordinates + enemy_spawn.relative_position;
        warning_entities.push_back(createWarningSquare(center));
    }

    warning_remaining_ms = warning_duration_ms;
    warning_flash_elapsed_ms = 0.f;
    warning_visible = true;
    setWarningVisible(true);
}

void StructureSpawnSystem::clearWarningMarkers()
{
	for (Entity entity : warning_entities)
        registry.remove_all_components_of(entity);
	warning_entities.clear();
}

void StructureSpawnSystem::setWarningVisible(bool visible)
{
    warning_visible = visible;
	for (Entity entity : warning_entities) {
        if (visible && !registry.renderRequests.has(entity))
            addWarningRenderRequest(entity);
        else if (!visible && registry.renderRequests.has(entity))
            registry.renderRequests.remove(entity);
    }
}

void StructureSpawnSystem::spawnCurrentWave()
{
    if (current_wave >= structure_spawn.size()) {
        is_active = false;
        return;
    }

    active_wave_enemies.clear();
    for (const StructureEnemySpawn& enemy_spawn : structure_spawn[current_wave]) {
        const vec2 position = structure_world_coordinates + enemy_spawn.relative_position;
        Entity enemy;
        switch (enemy_spawn.type) {
        case EnemyType::Basic:
            enemy = createBasicEnemy(position);
            break;
        case EnemyType::Ranged:
            enemy = createRangedEnemy(position);
            break;
        case EnemyType::Dasher:
            enemy = createDasherEnemy(position);
            break;
		case EnemyType::Shielder:
			enemy = createShielderEnemy(position);
			break;
		case EnemyType::Sprayer:
			enemy = createSprayerEnemy(position);
			break;
		case EnemyType::Cannoneer:
			enemy = createCannoneerEnemy(position);
			break;
		case EnemyType::Sniper:
			enemy = createSniperEnemy(position);
			break;
		case EnemyType::Boss:
			enemy = createBossEnemy(position);
			break;
        default:
            continue;
        }
        active_wave_enemies.push_back(enemy);
    }
}

void StructureSpawnSystem::step(float elapsed_ms)
{
    if (registry.players.entities.empty())
        return;

    const Entity player = registry.players.entities.front();
    if (!registry.areaStates.has(player))
        return;

    switch (registry.areaStates.get(player).current) {
    case AreaType::Structure1:
    case AreaType::Structure2:
    case AreaType::Structure3:
        if (!has_started || active_area != registry.areaStates.get(player).current) {
			active_area = registry.areaStates.get(player).current;
            startStructure(static_cast<unsigned int>(active_area));
            return;
        }
        break;
    default:
        return;
    }

    if (!is_active)
        return;

    if (warning_remaining_ms > 0.f) {
        warning_remaining_ms = std::max(0.f, warning_remaining_ms - elapsed_ms);
        warning_flash_elapsed_ms += elapsed_ms;
        while (warning_flash_elapsed_ms >= warning_flash_interval_ms) {
            warning_flash_elapsed_ms -= warning_flash_interval_ms;
            setWarningVisible(!warning_visible);
        }

        if (warning_remaining_ms <= 0.f) {
            clearWarningMarkers();
            spawnCurrentWave();
        }
        return;
    }

    for (Entity enemy : active_wave_enemies) {
        if (registry.enemies.has(enemy))
            return;
    }

    ++current_wave;
    if (current_wave >= structure_spawn.size()) {
        is_active = false;
        completion_pending = true;
        return;
    }

    beginWaveWarning();
}

bool StructureSpawnSystem::consumeCompletion()
{
    const bool completed = completion_pending;
    completion_pending = false;
    return completed;
}

void StructureSpawnSystem::reset()
{
    clearWarningMarkers();
    structure_world_coordinates = { 0.f, 0.f };
    structure_size = { 0.f, 0.f };
    structure_spawn = {};
    active_wave_enemies.clear();
    current_wave = 0;
    is_active = false;
    has_started = false;
	active_area = AreaType::Overworld;
    completion_pending = false;
    warning_remaining_ms = 0.f;
    warning_flash_elapsed_ms = 0.f;
    warning_visible = true;
}

vec2 StructureSpawnSystem::getStructurePosition(unsigned int structure_number) const
{
    if (structure_number == 0 || structure_number > structures.size())
        return { 0.f, 0.f }; // Return default position if invalid

    return std::get<0>(structures[structure_number - 1]);
}

vec2 StructureSpawnSystem::getStructureSize(unsigned int structure_number) const
{
    if (structure_number == 0 || structure_number > structures.size())
        return { 0.f, 0.f }; // Return default size if invalid

    return std::get<1>(structures[structure_number - 1]);
}
