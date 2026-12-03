#pragma once

#include <tuple>
#include <vector>

#include "common.hpp"
#include "components.hpp"

struct StructureEnemySpawn {
    EnemyType type;
    vec2 relative_position;
};

using StructureWave = std::vector<StructureEnemySpawn>;
using StructureSpawn = std::vector<StructureWave>;

class StructureSpawnSystem {
private:
    vec2 structure_world_coordinates = { 0.f, 0.f };
    vec2 structure_size = { 0.f, 0.f };
    StructureSpawn structure_spawn;
    std::vector<Entity> active_wave_enemies;
    std::vector<Entity> warning_entities;
    std::size_t current_wave = 0;
    bool is_active = false;
    bool has_started = false;
	AreaType active_area = AreaType::Overworld;
    bool completion_pending = false;
    float warning_remaining_ms = 0.f;
    float warning_flash_elapsed_ms = 0.f;
    bool warning_visible = true;

    std::vector<std::tuple<vec2, vec2, StructureSpawn>> structures;

    void beginWaveWarning();
    void clearWarningMarkers();
    void setWarningVisible(bool visible);
    void spawnCurrentWave();

public:

    StructureSpawnSystem();
    void startStructure(unsigned int structure_number);
    void step(float elapsed_ms);
    bool consumeCompletion();
    void reset();

    vec2 getStructurePosition(unsigned int structure_number) const;
    vec2 getStructureSize(unsigned int structure_number) const;
};
