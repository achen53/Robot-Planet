#include "enemy_spawn_system.hpp"
#include "common.hpp"
#include "map_generation_system.hpp"
#include "render_system.hpp"
#include "spatial_grid.hpp"
#include "tiny_ecs_registry.hpp"
#include <algorithm>
#include <random>

namespace {
    std::default_random_engine& rng()
    {
        static std::default_random_engine engine(std::random_device{}());
        return engine;
    }
}

std::array<EnemyManager, BasicEnemyTypeCount> EnemySpawnSystem::makeDefaultEnemyManagement()
{
    std::array<EnemyManager, BasicEnemyTypeCount> managers{};
    const auto add = [&managers](EnemyType type, std::function<Entity(vec2)> create_enemy) -> EnemyManager& {
        EnemyManager& manager = managers[static_cast<std::size_t>(type)];
        manager.type = type;
        manager.createEnemy = std::move(create_enemy);
        return manager;
    };

    EnemyManager& basic = add(EnemyType::Basic, createBasicEnemy);
    basic.unlock_structure = 0;
    basic.unlock_level = 0;
    basic.max_enemies = 70;
    basic.population_ceiling = 100;
    basic.spawn_number = 3;
    basic.spawn_number_increase_condition = 3;
    basic.max_enemies_increase_condition = 1;
    basic.max_enemies_increase_amount = 5.f;
    basic.spawn_number_increase_amount = 1;

    EnemyManager& ranged = add(EnemyType::Ranged, createRangedEnemy);
    ranged.unlock_structure = 0;
    ranged.unlock_level = 0;
    ranged.max_enemies = 30;
    ranged.population_ceiling = 50;
    ranged.spawn_number = 1;
    ranged.spawn_number_increase_condition = 3;
    ranged.max_enemies_increase_condition = 1;
    ranged.max_enemies_increase_amount = 3.f;
    ranged.spawn_number_increase_amount = 1;

    EnemyManager& dasher = add(EnemyType::Dasher, createDasherEnemy);
    dasher.unlock_structure = 1;
    dasher.unlock_level = 0;
    dasher.max_enemies = 5;
    dasher.spawn_number = 1;
    dasher.spawn_number_increase_condition = 4;
    dasher.max_enemies_increase_condition = 1;
    dasher.max_enemies_increase_amount = 1.5f;
    dasher.spawn_number_increase_amount = 1;

    EnemyManager& shielder = add(EnemyType::Shielder, createShielderEnemy);
    shielder.unlock_structure = 0;
    shielder.unlock_level = 5;
    shielder.max_enemies = 5;
    shielder.spawn_number = 1;
    shielder.spawn_number_increase_condition = 4;
    shielder.max_enemies_increase_condition = 1;
    shielder.max_enemies_increase_amount = 1.5f;
    shielder.spawn_number_increase_amount = 1;

    EnemyManager& sprayer = add(EnemyType::Sprayer, createSprayerEnemy);
    sprayer.unlock_structure = 0;
    sprayer.unlock_level = 4;
    sprayer.max_enemies = 5;
    sprayer.spawn_number = 1;
    sprayer.spawn_number_increase_condition = 4;
    sprayer.max_enemies_increase_condition = 1;
    sprayer.max_enemies_increase_amount = 1.5f;
    sprayer.spawn_number_increase_amount = 1;

    EnemyManager& cannoneer = add(EnemyType::Cannoneer, createCannoneerEnemy);
    cannoneer.unlock_structure = 0;
    cannoneer.unlock_level = 3;
    cannoneer.max_enemies = 5;
    cannoneer.spawn_number = 1;
    cannoneer.spawn_number_increase_condition = 4;
    cannoneer.max_enemies_increase_condition = 1;
    cannoneer.max_enemies_increase_amount = 1.5f;
    cannoneer.spawn_number_increase_amount = 1;

    EnemyManager& sniper = add(EnemyType::Sniper, createSniperEnemy);
    sniper.unlock_structure = 1;
    sniper.unlock_level = 6;
    sniper.max_enemies = 5;
    sniper.spawn_number = 1;
    sniper.spawn_number_increase_condition = 4;
    sniper.max_enemies_increase_condition = 1;
    sniper.max_enemies_increase_amount = 1.5f;
    sniper.spawn_number_increase_amount = 1;

    return managers;
}

void EnemySpawnSystem::reset() {
    enemy_management = default_enemy_management;
    structure_completion_level = 0;
}

bool EnemySpawnSystem::isCellFarFromPlayer(int cell_index, vec2 player_position) const
{
    // Distance from the player to the closest point of the cell, so every spawn position in the cell
    // is at least this far.
    const vec2 min_corner = map_generation::cell_origin(cell_index);
    const vec2 nearest = glm::clamp(player_position, min_corner, min_corner + vec2(map_generation::cell_size));
    const vec2 distance = glm::abs(player_position - nearest);
    return distance.x > spawn_min_distance_screens * window_width_px ||
        distance.y > spawn_min_distance_screens * window_height_px;
}

std::vector<int> EnemySpawnSystem::getEligibleCells(vec2 player_position) const
{
    std::vector<int> eligible_cells;
    for (int cell_index = 0; cell_index < map_generation::cell_count; ++cell_index) {
        if (map_generation::map_cells[cell_index].regular && isCellFarFromPlayer(cell_index, player_position))
            eligible_cells.push_back(cell_index);
    }
    return eligible_cells;
}

const std::vector<vec2>& EnemySpawnSystem::getFreeSpawnPositions(int cell_index) const
{
    // Walls never move, so the free tiles only change when the grid does.
    if (free_spawn_positions_version != spatial_grid.getVersion()) {
        free_spawn_positions_cache.fill(std::nullopt);
        free_spawn_positions_version = spatial_grid.getVersion();
    }

    std::optional<std::vector<vec2>>& cached = free_spawn_positions_cache[cell_index];
    if (!cached) {
        cached.emplace();
        const vec2 min_corner = map_generation::cell_origin(cell_index);
        for (int row = 0; row < map_generation::cell_tiles; ++row) {
            for (int column = 0; column < map_generation::cell_tiles; ++column) {
                const vec2 tile_center = min_corner +
                    vec2(column + 0.5f, row + 0.5f) * map_generation::tile_size;
                const std::optional<GridIndex> index = spatial_grid.worldToGridIndex(tile_center);
                if (!index || spatial_grid.isWall(*index))
                    continue;
                cached->push_back(spatial_grid.gridIndexToWorld(*index));
            }
        }
    }
    return *cached;
}

std::vector<vec2> EnemySpawnSystem::getGroupPositions(int cell_index, int count) const
{
    std::vector<vec2> positions = getFreeSpawnPositions(cell_index);
    if (positions.empty())
        return positions;

    std::uniform_int_distribution<size_t> anchor_dist(0, positions.size() - 1);
    const vec2 anchor = positions[anchor_dist(rng())];
    const size_t group_size = std::min(positions.size(), static_cast<size_t>(count));
    std::partial_sort(positions.begin(), positions.begin() + group_size, positions.end(),
        [&anchor](vec2 a, vec2 b) { return glm::dot(a - anchor, a - anchor) < glm::dot(b - anchor, b - anchor); });
    positions.resize(group_size);
    return positions;
}

bool EnemySpawnSystem::isUnlocked(const EnemyManager& manager) const
{
    if (manager.unlock_structure > structure_completion_level)
        return false;
    return registry.players.components.empty() || registry.players.components.front().level >= manager.unlock_level;
}

void EnemySpawnSystem::raiseDifficulty() {
    for (EnemyManager& manager : enemy_management) {
        if (!isUnlocked(manager)) {
            continue;
        }
        manager.curr_difficulty_tier++;

        // A condition of 0 never increases (and avoids a modulo by zero).
        if (manager.spawn_number_increase_condition > 0 &&
            manager.curr_difficulty_tier % manager.spawn_number_increase_condition == 0)
            manager.spawn_number += manager.spawn_number_increase_amount;
        if (manager.max_enemies_increase_condition > 0 &&
            manager.curr_difficulty_tier % manager.max_enemies_increase_condition == 0) {
            // Round cumulative growth down so a fractional increase carries to the next tier.
            const int growth_steps = manager.curr_difficulty_tier / manager.max_enemies_increase_condition;
            const int previous_growth = static_cast<int>((growth_steps - 1) * manager.max_enemies_increase_amount);
            const int current_growth = static_cast<int>(growth_steps * manager.max_enemies_increase_amount);
            manager.max_enemies += current_growth - previous_growth;
            if (manager.population_ceiling)
                manager.max_enemies = std::min(manager.max_enemies, *manager.population_ceiling);
        }
    }
}

EnemySpawnSystem::EnemyCounts EnemySpawnSystem::countEnemies() const
{
    EnemyCounts counts;
    for (std::size_t i = 0; i < registry.enemies.components.size(); ++i) {
        const Enemy& enemy = registry.enemies.components[i];
        const auto type_index = static_cast<std::size_t>(enemy.type);
        if (type_index >= counts.per_type.size())
            continue;
        counts.per_type[type_index]++;
        const Entity entity = registry.enemies.entities[i];
        if (registry.motions.has(entity)) {
            const int cell = map_generation::cell_at(registry.motions.get(entity).position);
            if (cell >= 0) {
                counts.per_cell[cell]++;
                counts.per_type_cell[type_index][cell]++;
            }
        }
    }
    return counts;
}

int EnemySpawnSystem::pickGroupCell(const std::vector<int>& eligible_cells,
    const std::array<int, map_generation::cell_count>& cell_counts,
    const std::array<int, map_generation::cell_count>& type_cell_counts,
    int group_size, std::vector<vec2>& positions) const
{
    // Tiers of cells by how many enemies of this type they hold, fewest first. A later tier is only
    // used when no cell of the earlier ones has room.
    std::vector<int> tier_levels;
    for (int cell : eligible_cells)
        tier_levels.push_back(type_cell_counts[cell]);
    std::sort(tier_levels.begin(), tier_levels.end());
    tier_levels.erase(std::unique(tier_levels.begin(), tier_levels.end()), tier_levels.end());

    for (int level : tier_levels) {
        std::vector<int> tier;
        for (int cell : eligible_cells) {
            if (type_cell_counts[cell] == level)
                tier.push_back(cell);
        }

        // Candidates are the emptiest cells of the tier (within the tolerance of the emptiest one).
        int fewest = cell_counts[tier.front()];
        for (int cell : tier)
            fewest = std::min(fewest, cell_counts[cell]);
        std::vector<int> candidates;
        for (int cell : tier) {
            if (cell_counts[cell] <= fewest + cell_count_tolerance)
                candidates.push_back(cell);
        }

        // Try them in random order until one has room. If none do, the cells of the tier outside the
        // tolerance are skipped too, and the next tier is tried.
        while (!candidates.empty()) {
            std::uniform_int_distribution<size_t> candidate_dist(0, candidates.size() - 1);
            const size_t candidate_index = candidate_dist(rng());
            positions = getGroupPositions(candidates[candidate_index], group_size);
            if (!positions.empty())
                return candidates[candidate_index];
            candidates.erase(candidates.begin() + candidate_index);
        }
    }
    return -1;
}

void EnemySpawnSystem::step()
{
    if (registry.players.entities.empty() || !registry.motions.has(registry.players.entities.front()))
        return;
    const vec2 player_position = registry.motions.get(registry.players.entities.front()).position;

    EnemyCounts counts = countEnemies();
    const std::vector<int> eligible_cells = getEligibleCells(player_position);
    if (eligible_cells.empty())
        return;

    int groups_left = max_groups_per_step;
    for (std::size_t type_index = 0; type_index < enemy_management.size(); ++type_index) {
        EnemyManager& manager = enemy_management[type_index];
        if (!isUnlocked(manager) || manager.max_enemies <= 0 || manager.spawn_number <= 0)
            continue;

        while (groups_left > 0) {
            const int missing = manager.max_enemies - counts.per_type[type_index];
            // Wait until a whole group fits, unless the max is smaller than a group.
            if (missing <= 0 || (missing < manager.spawn_number && manager.max_enemies >= manager.spawn_number))
                break;
            const int group_size = std::min(manager.spawn_number, missing);

            std::vector<vec2> positions;
            const int cell = pickGroupCell(eligible_cells, counts.per_cell,
                counts.per_type_cell[type_index], group_size, positions);
            if (cell < 0)
                break; // No free tile in any candidate cell.

            for (const vec2& position : positions)
                manager.createEnemy(position);
            counts.per_type[type_index] += static_cast<int>(positions.size());
            counts.per_cell[cell] += static_cast<int>(positions.size());
            counts.per_type_cell[type_index][cell] += static_cast<int>(positions.size());
            --groups_left;
        }
    }
}
