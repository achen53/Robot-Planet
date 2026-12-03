#pragma once

#include <optional>
#include <utility>
#include <unordered_map>
#include <vector>

#include "tiny_ecs.hpp"
#include "map_generation_system.hpp"

template<typename CellType>
using Grid = std::vector<std::vector<CellType>>;
using GridPosition = std::pair<int, int>;
// Indices into grid[x][y]. Never negative, unlike GridPosition (a world cell coordinate):
// index = position - grid_min.
using GridIndex = std::pair<unsigned int, unsigned int>;
using GridIndexBounds = std::pair<GridIndex, GridIndex>; // begin inclusive, end exclusive

// Callers select whether an 's cell positions should be tracked for updates.
enum class EntityType {	Static,	Dynamic };

// Static entities never move after registration; dynamic entities are re-binned every tick.
// Keeping them apart lets collision and pathfinding skip static-vs-static work.
struct SpatialGridCell {
	std::vector<Entity> static_entities;
	std::vector<Entity> dynamic_entities;
	// True if a wall overlaps this cell. Set when the wall is registered, since walls never move.
	bool has_wall = false;
};

// Grid coordinates can be negative; grid_min_* map world cell coordinates to vector indices.
class SpatialGrid {
public:
	using EntityGrid = Grid<SpatialGridCell>;

private:
	EntityGrid grid;
	// Store occupied cells in sorted vectors.
	std::unordered_map<Entity, std::vector<GridPosition>> dynamic_entities;

	// Reusable buffer for entity cell calculations.
	std::vector<GridPosition> position_scratch;
	int grid_min_x = 0;
	int grid_min_y = 0;
	float cell_size = map_generation::tile_size; // each cell in the grid is same size as a wall tile
	unsigned int version = 0; 					 // used by vector_field. version updates when grid resizes, static entities added, or grid is cleared.
	void getEntityGridPositions(Entity entity,
		std::vector<GridPosition>& positions) const;
	void ensureGridContains(const std::vector<GridPosition>& positions);

public:
	GridPosition worldToGridPosition(vec2 world_position) const;
	// Empty if the position is outside the grid.
	std::optional<GridIndex> worldToGridIndex(vec2 world_position) const;
	// Empty if the cell position is outside the grid.
	std::optional<GridIndex> gridPositionToIndex(GridPosition position) const;
	vec2 gridIndexToWorld(GridIndex index) const;
	// World position of the cell's center. Works for cells outside the grid.
	vec2 gridPositionToWorld(GridPosition position) const;
	// True if a wall overlaps the cell. The index must be inside the grid.
	bool isWall(GridIndex index) const;
	// True if a wall overlaps the cell, or the cell is outside the grid (nothing walkable lies there).
	bool isBlocked(GridPosition position) const;
	// True if the segment touches no blocked cell. Walks every cell the segment touches, so a line
	// that only clips the corner of a wall cell is still caught.
	bool isSegmentClear(vec2 from, vec2 to) const;
	// Fills `out` with the dynamic entities registered in the cells within radius of position (a
	// superset of those within radius), without duplicates.
	void getNearbyDynamicEntities(vec2 position, float radius, std::vector<Entity>& out) const;
	void registerEntity(Entity entity, EntityType type);
	void updateDynamicEntities();
	void clear();
	const EntityGrid& getGrid() const { return grid; }
	// Changes whenever a static entity is registered, the grid is cleared, or the grid grows (which
	// shifts indices). Anything cached per cell, such as walls, is stale once this changes.
	unsigned int getVersion() const { return version; }
	const std::unordered_map<Entity, std::vector<GridPosition>>& getDynamicEntities() const { return dynamic_entities; }
	GridIndexBounds getPlayerCenteredWindowBounds() const;
};

extern SpatialGrid spatial_grid;
