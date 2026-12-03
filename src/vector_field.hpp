#pragma once

#include <limits>
#include <optional>
#include <vector>

#include "spatial_grid.hpp"
#include "tiny_ecs.hpp"

// Flow-field pathfinding toward the player.
//
// A search floods a heat map (path cost to the player) over a rectangle of the spatial grid and
// turns it into one direction per cell, so many enemies share one search. Two searches fill one
// grid-wide direction field:
//   - recalculateVectors() searches the whole grid. It gives enemies outside the player's window a
//     path, but it is a snapshot: it leads to where the player was when it last ran.
//   - update() searches only the player-centered window every tick. Cells it reaches get fresh
//     directions; the rest of the window keeps the global ones (e.g. a path that leaves the window
//     to go around a long wall).
//
// Call update() once per AI tick. It runs the global search itself when the field is
// out of date, so recalculateVectors() rarely needs calling directly.
class VectorField {
private:
	static constexpr float unreachable_cost = std::numeric_limits<float>::infinity();

	// The global search reruns once the player is this many cells from where it last ran.
	static constexpr int global_refresh_distance_cells = 5;

	// Both grids cover the whole spatial grid, indexed like it: [x][y] is cell index (x, y).
	Grid<float> heat_map;           // scratch for the current search: path cost, unreachable_cost if none
	Grid<vec2> directions;          // what getDirectionToPlayer reads: global field plus window overrides
	Grid<vec2> global_directions;   // result of the last whole-grid search

	// Dijkstra search node ordered by path cost.
	struct Node
	{
		float cost;
		int x;
		int y;

		bool operator>(const Node& other) const
		{
			return cost > other.cost;
		}
	};

	// Reusable priority queue storage.
	std::vector<Node> search_queue;

	// Cells the current search may visit (begin inclusive, end exclusive, in cell indices).
	GridIndexBounds region = { { 0, 0 }, { 0, 0 } };

	// Window that last overrode `directions`, restored to the global field before the next one.
	GridIndexBounds window = { { 0, 0 }, { 0, 0 } };

	// Cache the source of the last local search.
	std::optional<GridIndex> last_local_source;

	// The global field exists once global_directions is non-empty.
	unsigned int field_version = 0;       // spatial grid version the field was built for
	GridIndex last_player_index = { 0, 0 };   // the player's cell when the global search last ran

	bool isInRegion(int x, int y) const;
	// In the region and not a wall.
	bool isFree(int x, int y) const;
	// A wall inside the region. Cells outside the region are not counted.
	bool isRegionWall(int x, int y) const;
	bool canStep(int x, int y, int neighbor_index) const; // x, y must be inside the region
	// Floods from `source` over [begin, end) and writes a direction into `out` for every cell it
	// reaches. Unreached cells in the region are left unchanged in `out`.
	void search(GridIndex begin, GridIndex end, GridIndex source, Grid<vec2>& out);

public:
	// Searches the whole grid from the player. Runs by itself from update() at the start, when the
	// spatial grid changes, and when the player has moved away from the last global search.
	void recalculateVectors();
	void update();

	// Release cached pathfinding data.
	void reset();
	// Follow the global/local field, finishing directly toward the current player position
	// inside their shared unblocked cell. Return zero if no valid route or separation remains.
	vec2 getDirectionToPlayer(Entity enemy) const;
};

extern VectorField vector_field;
