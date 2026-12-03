#pragma once
#include "enemy_init.hpp"
#include <array>
#include <functional>
#include <optional>
#include <vector>
#include "map_generation_system.hpp"
#include "tiny_ecs_registry.hpp"

// Spawn settings for one enemy type. Defaults are configured in makeDefaultEnemyManagement
// (enemy_spawn_system.cpp).
struct EnemyManager {
    // What to spawn.
    EnemyType type;
    std::function<Entity(vec2)> createEnemy;

    // Unlocking: the type spawns once both are met.
    int unlock_structure; // after completion of this structure
    int unlock_level; // once the player reaches this level

    // Population, which grows with difficulty.
    int max_enemies; // total in the overworld
    std::optional<int> population_ceiling; // highest the cap can grow
    int spawn_number; // enemies per spawned group

    // Difficulty scaling: every *_increase_condition difficulty tiers, add the matching *_increase_amount.
    // A condition of 0 never increases.
    int spawn_number_increase_condition;
    int spawn_number_increase_amount;
    int max_enemies_increase_condition;
    float max_enemies_increase_amount; // fractional growth carries across tiers

    int curr_difficulty_tier = 0; // how difficult the spawner is
};

// Keeps each enemy type at its max_enemies in the overworld by spawning groups of spawn_number.
// A group spawns once the type is at least spawn_number below its max (or short of the max, if the max is
// below spawn_number). Each group goes into a regular template cell (not the starting cell, a structure
// or a temple) that has the fewest enemies in it, and spawns together near one point in the cell.
// A cell is only used while the player is more than spawn_min_distance_screens screens from the whole
// cell, so enemies never appear in view.
class EnemySpawnSystem {
private:
    // A cell can spawn only if the player is farther than this many screens from the whole cell, along
    // either axis (screen width for x, screen height for y).
    static constexpr float spawn_min_distance_screens = 1.f;
    // Most groups spawned in one step, so filling the map from empty is spread over several frames.
    static constexpr int max_groups_per_step = 3;
    // A group goes into a random cell among those with at most this many more enemies than the emptiest
    // eligible cell.
    static constexpr int cell_count_tolerance = 3;

    // The spawner's enemies, per type and per map cell (by where the enemy is now).
    struct EnemyCounts {
        std::array<int, BasicEnemyTypeCount> per_type{};
        std::array<int, map_generation::cell_count> per_cell{};
        // Enemies of each type in each cell, indexed [type][cell].
        std::array<std::array<int, map_generation::cell_count>, BasicEnemyTypeCount> per_type_cell{};
    };
    EnemyCounts countEnemies() const;

    bool isCellFarFromPlayer(int cell_index, vec2 player_position) const;
    // The regular cells that are far enough from the player to spawn in.
    std::vector<int> getEligibleCells(vec2 player_position) const;
    // True once the structure and the player level the type needs have been reached.
    bool isUnlocked(const EnemyManager& manager) const;

    // World positions of the non-wall tiles in a map cell. Cached until the spatial grid changes.
    const std::vector<vec2>& getFreeSpawnPositions(int cell_index) const;
    // `count` free positions of the cell closest to a random free position, empty if there are none.
    std::vector<vec2> getGroupPositions(int cell_index, int count) const;
    // Picks a cell for a group and fills `positions` with where a group of `group_size` goes. Cells with
    // the fewest enemies of the group's own type win first (so groups of one type spread across cells);
    // among those, a random one of the emptiest cells (by all enemies) that has room. Returns the cell,
    // or -1 if none has a free tile.
    int pickGroupCell(const std::vector<int>& eligible_cells,
        const std::array<int, map_generation::cell_count>& cell_counts,
        const std::array<int, map_generation::cell_count>& type_cell_counts,
        int group_size, std::vector<vec2>& positions) const;

    // The starting settings of each type, indexed by EnemyType. Set in the .cpp.
    static std::array<EnemyManager, BasicEnemyTypeCount> makeDefaultEnemyManagement();
    const std::array<EnemyManager, BasicEnemyTypeCount> default_enemy_management = makeDefaultEnemyManagement();
    std::array<EnemyManager, BasicEnemyTypeCount> enemy_management = default_enemy_management;
    int structure_completion_level = 0;

    // Free tiles per cell, rebuilt when the spatial grid's version changes (walls are static otherwise).
    mutable std::array<std::optional<std::vector<vec2>>, map_generation::cell_count> free_spawn_positions_cache;
    mutable unsigned int free_spawn_positions_version = 0;
public:
    void reset();
    void step();
    void raiseDifficulty();
    void updateStructureCompletion(int structure_number) { structure_completion_level = structure_number; };
};
