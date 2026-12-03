#include "vector_field.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

#include <glm/geometric.hpp>

#include "tiny_ecs_registry.hpp"

VectorField vector_field;

namespace
{
	constexpr float diagonal_cost = 1.41421356f;

	// How strongly a cell is pushed away from wall cells on its diagonals (relative to a unit direction). Used to reduce corner collisions
	constexpr float diagonal_push_strength = 0.4f;

	struct Neighbor
	{
		int dx;
		int dy;
		float cost;
	};

	constexpr Neighbor neighbors[8] = {
		{ -1, -1, diagonal_cost },{ 0, -1, 1.f },{ 1, -1, diagonal_cost },
		{ -1,  0, 1.f },{ 1,  0, 1.f },
		{ -1,  1, diagonal_cost },{ 0,  1, 1.f },{ 1,  1, diagonal_cost },
	};

	// The player's cell, or nothing if there is no player or it is outside the grid.
	std::optional<GridIndex> getPlayerCell()
	{
		if (registry.players.entities.empty())
			return std::nullopt;
		const Entity player = registry.players.entities.front();
		if (!registry.motions.has(player))
			return std::nullopt;
		return spatial_grid.worldToGridIndex(registry.motions.get(player).position);
	}
}

bool VectorField::isInRegion(int x, int y) const
{
	return x >= static_cast<int>(region.first.first) && y >= static_cast<int>(region.first.second) &&
		x < static_cast<int>(region.second.first) && y < static_cast<int>(region.second.second);
}

bool VectorField::isFree(int x, int y) const
{
	return isInRegion(x, y) && !isRegionWall(x, y);
}

bool VectorField::isRegionWall(int x, int y) const
{
	return isInRegion(x, y) &&
		spatial_grid.isWall({ static_cast<unsigned int>(x), static_cast<unsigned int>(y) });
}

// A step from (x, y) to neighbors[i] is legal if the target is free and, for a diagonal, both
// orthogonal cells are free too. This stops paths from cutting wall corners, which an enemy with a
// radius cannot do. The rule is symmetric, so every reachable cell has a legal cheaper neighbor.
bool VectorField::canStep(int x, int y, int neighbor_index) const
{
	const Neighbor& neighbor = neighbors[neighbor_index];
	if (!isFree(x + neighbor.dx, y + neighbor.dy))
		return false;
	return neighbor.dx == 0 || neighbor.dy == 0 ||
		(isFree(x + neighbor.dx, y) && isFree(x, y + neighbor.dy));
}

void VectorField::search(GridIndex begin, GridIndex end, GridIndex source, Grid<vec2>& out)
{
	region = { begin, end };

	for (unsigned int x = begin.first; x < end.first; ++x)
		std::fill(heat_map[x].begin() + begin.second, heat_map[x].begin() + end.second, unreachable_cost);

	// Heat map: Dijkstra outward from the source over 8 neighbors.
	const int source_x = static_cast<int>(source.first);
	const int source_y = static_cast<int>(source.second);
	// Reuse queue memory between pathfinding searches.
	search_queue.clear();
	const std::greater<Node> compare{};

	heat_map[source_x][source_y] = 0.f;
	search_queue.push_back({ 0.f, source_x, source_y });
	std::push_heap(search_queue.begin(), search_queue.end(), compare);

	while (!search_queue.empty())
	{
		// Process the node with the lowest path cost.
		std::pop_heap(search_queue.begin(), search_queue.end(), compare);
		const Node node = search_queue.back();
		search_queue.pop_back();

		if (node.cost > heat_map[node.x][node.y])
			continue; // a cheaper route to this cell was already found

		for (int i = 0; i < 8; ++i)
		{
			if (!canStep(node.x, node.y, i))
				continue;

			const Neighbor& neighbor = neighbors[i];
			const int next_x = node.x + neighbor.dx;
			const int next_y = node.y + neighbor.dy;

			const float cost = node.cost + neighbor.cost;
			if (cost < heat_map[next_x][next_y])
			{
				heat_map[next_x][next_y] = cost;
				search_queue.push_back({ cost, next_x, next_y });
				std::push_heap(search_queue.begin(), search_queue.end(), compare);
			}
		}
	}

	// Vector field: each reached cell points along the downhill gradient.
	for (int x = begin.first; x < static_cast<int>(end.first); ++x)
		for (int y = begin.second; y < static_cast<int>(end.second); ++y)
		{
			if (isRegionWall(x, y) || heat_map[x][y] == unreachable_cost)
				continue;

			vec2 sum(0.f);
			for (int i = 0; i < 8; ++i)
			{
				const Neighbor& neighbor = neighbors[i];
				const int nx = x + neighbor.dx;
				const int ny = y + neighbor.dy;

				if (!isInRegion(nx, ny))
					continue;
				if (isRegionWall(nx, ny)) {
					// Only push away from true corners: if either cell beside this diagonal is also a
					// wall, the diagonal is part of a flat wall and pushing would tilt the vector
					// sideways (e.g. in a 2-wide corridor).
					if (neighbor.dx != 0 && neighbor.dy != 0 &&
						!isRegionWall(x + neighbor.dx, y) && !isRegionWall(x, y + neighbor.dy)) {
						// Add slight bias away from corners
						sum -= vec2(neighbor.dx, neighbor.dy) / neighbor.cost * diagonal_push_strength;
					}
					continue;
				}
				if (!canStep(x, y, i) || heat_map[nx][ny] == unreachable_cost)
					continue;

				const float drop = heat_map[x][y] - heat_map[nx][ny];
				if (drop <= 0.f)
					continue; // not downhill

				sum += vec2(neighbor.dx, neighbor.dy) / neighbor.cost * drop;
			}

			// No component can point into an adjacent wall: such steps are rejected by canStep above.
			vec2 direction(0.f);
			const float length = glm::length(sum);
			if (length > 0.0001f)
				direction = sum / length;
			else
			{
				// No usable direction (the downhill pulls cancelled out): head for the first legal
				// neighbor with the lowest cost, as long as it is cheaper than this cell.
				float best_heat = heat_map[x][y];
				for (int i = 0; i < 8; ++i)
				{
					if (!canStep(x, y, i))
						continue;
					const Neighbor& neighbor = neighbors[i];
					const int nx = x + neighbor.dx;
					const int ny = y + neighbor.dy;
					if (heat_map[nx][ny] < best_heat)
					{
						best_heat = heat_map[nx][ny];
						direction = vec2(neighbor.dx, neighbor.dy) / neighbor.cost;
					}
				}
			}
			out[x][y] = direction;
		}
}

void VectorField::reset()
{
	// Release all cached pathfinding grid allocations.
	Grid<float>{}.swap(heat_map);
	Grid<vec2>{}.swap(directions);
	Grid<vec2>{}.swap(global_directions);

	// Release cached search queue memory.
	std::vector<Node>{}.swap(search_queue);

	// Reset cached search state.
	region = { { 0, 0 },{ 0, 0 } };
	window = { { 0, 0 },{ 0, 0 } };
	last_local_source.reset();
	last_player_index = { 0, 0 };
	field_version = 0;
}

void VectorField::recalculateVectors()
{

	// Release stale pathfinding data if there is no valid player cell.
	const std::optional<GridIndex> source = getPlayerCell();
	if (!source)
	{
		reset();
		return;
	}

	const SpatialGrid::EntityGrid& grid = spatial_grid.getGrid();
	const unsigned int width = static_cast<unsigned int>(grid.size());
	const unsigned int height = static_cast<unsigned int>(grid.front().size());

	// Reuse existing grid allocations whenever possible.
	heat_map.resize(width);
	global_directions.resize(width);

	for (auto& column : heat_map)
		column.resize(height, unreachable_cost);

	// Reset directions before calculating a fresh global field.
	for (auto& column : global_directions)
	{
		column.resize(height);
		std::fill(column.begin(), column.end(), vec2(0.f));
	}

	search({ 0, 0 }, { width, height }, *source, global_directions);

	directions = global_directions;
	window = { { 0, 0 },{ 0, 0 } };
	last_local_source.reset();
	last_player_index = *source;
	field_version = spatial_grid.getVersion();
}

void VectorField::update()
{
	const std::optional<GridIndex> source = getPlayerCell();
	if (!source)
		return;

	// Rebuild the global field if the walls or grid layout changed, or the player has left it behind.
	const int moved_x = std::abs(static_cast<int>(source->first) - static_cast<int>(last_player_index.first));
	const int moved_y = std::abs(static_cast<int>(source->second) - static_cast<int>(last_player_index.second));
	if (global_directions.empty() || field_version != spatial_grid.getVersion() ||
		std::max(moved_x, moved_y) >= global_refresh_distance_cells)
	{
		recalculateVectors();
		if (global_directions.empty())
			return;
	}

	const GridIndexBounds bounds = spatial_grid.getPlayerCenteredWindowBounds();
	if (bounds.second.first <= bounds.first.first || bounds.second.second <= bounds.first.second)
		return;

	// Skip redundant local searches when the inputs are unchanged.
	if (last_local_source && *last_local_source == *source && window == bounds)
		return;

	// The previous window may hold directions that no longer apply: put the global ones back.
	for (unsigned int x = window.first.first; x < window.second.first; ++x)
		for (unsigned int y = window.first.second; y < window.second.second; ++y)
			directions[x][y] = global_directions[x][y];

	// Fresh local directions for every window cell the local search reaches.
	window = bounds;
	search(window.first, window.second, *source, directions);

	last_local_source = *source;
}

vec2 VectorField::getDirectionToPlayer(Entity enemy) const
{
	if (field_version != spatial_grid.getVersion() ||
		registry.players.entities.empty() ||
		!registry.motions.has(enemy)) {
		return vec2(0.f);
	}

	const Entity player = registry.players.entities.front();

	if (!registry.motions.has(player))
		return vec2(0.f);

	const vec2 enemy_position =
		registry.motions.get(enemy).position;

	const vec2 player_position =
		registry.motions.get(player).position;

	const std::optional<GridIndex> index =
		spatial_grid.worldToGridIndex(enemy_position);

	// Only read directions from a valid, unblocked grid cell.
	if (!index ||
		index->first >= directions.size() ||
		index->second >= directions[index->first].size() ||
		spatial_grid.isWall(*index)) {
		return vec2(0.f);
	}

	// Fitted bodies can remain apart inside one grid cell.
	if (spatial_grid.worldToGridPosition(enemy_position) ==
		spatial_grid.worldToGridPosition(player_position)) {

		const vec2 to_player = player_position - enemy_position;
		const float distance = glm::length(to_player);

		return distance > 0.0001f
			? to_player / distance
			: vec2(0.f);
	}

	return directions[index->first][index->second];
}