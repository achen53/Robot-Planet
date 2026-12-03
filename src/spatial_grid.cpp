#include "spatial_grid.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

#include "tiny_ecs_registry.hpp"
#include "vector_field.hpp"

namespace
{
	// Order within a cell does not matter, so swap with the last element and pop.
	void eraseEntity(std::vector<Entity>& entities, Entity entity)
	{
		const auto it = std::find(entities.begin(), entities.end(), entity);
		if (it == entities.end())
			return;
		*it = entities.back();
		entities.pop_back();
	}
}

SpatialGrid spatial_grid;

GridPosition SpatialGrid::worldToGridPosition(vec2 world_position) const
{
	return {
		static_cast<int>(std::floor(world_position.x / cell_size)),
		static_cast<int>(std::floor(world_position.y / cell_size))
	};
}

std::optional<GridIndex> SpatialGrid::worldToGridIndex(vec2 world_position) const
{
	return gridPositionToIndex(worldToGridPosition(world_position));
}

std::optional<GridIndex> SpatialGrid::gridPositionToIndex(GridPosition position) const
{
	const int x = position.first - grid_min_x;
	const int y = position.second - grid_min_y;
	if (x < 0 || y < 0 || grid.empty() ||
		static_cast<size_t>(x) >= grid.size() || static_cast<size_t>(y) >= grid.front().size())
		return std::nullopt;
	return GridIndex{ static_cast<unsigned int>(x), static_cast<unsigned int>(y) };
}

// Returns world coordinates corresponding to center of the grid cell
vec2 SpatialGrid::gridIndexToWorld(GridIndex index) const
{
	return gridPositionToWorld({
		static_cast<int>(index.first) + grid_min_x,
		static_cast<int>(index.second) + grid_min_y });
}

vec2 SpatialGrid::gridPositionToWorld(GridPosition position) const
{
	return { (position.first + 0.5f) * cell_size, (position.second + 0.5f) * cell_size };
}

bool SpatialGrid::isWall(GridIndex index) const
{
	return grid[index.first][index.second].has_wall;
}

bool SpatialGrid::isBlocked(GridPosition position) const
{
	const std::optional<GridIndex> index = gridPositionToIndex(position);
	return !index || isWall(*index);
}

// Amanatides-Woo grid traversal.
bool SpatialGrid::isSegmentClear(vec2 from, vec2 to) const
{
	const vec2 delta = to - from;
	GridPosition cell = worldToGridPosition(from);
	const GridPosition end = worldToGridPosition(to);

	const int step_x = delta.x > 0.f ? 1 : -1;
	const int step_y = delta.y > 0.f ? 1 : -1;
	const float inf = std::numeric_limits<float>::infinity();
	// Parameter t (0..1 along the segment) at which the line crosses the next cell border, and the
	// change in t for crossing one whole cell.
	const float t_delta_x = delta.x != 0.f ? cell_size / std::abs(delta.x) : inf;
	const float t_delta_y = delta.y != 0.f ? cell_size / std::abs(delta.y) : inf;
	float t_max_x = delta.x != 0.f
		? ((step_x > 0 ? (cell.first + 1) * cell_size - from.x : from.x - cell.first * cell_size) / std::abs(delta.x)) : inf;
	float t_max_y = delta.y != 0.f
		? ((step_y > 0 ? (cell.second + 1) * cell_size - from.y : from.y - cell.second * cell_size) / std::abs(delta.y)) : inf;

	const int max_cells = std::abs(end.first - cell.first) + std::abs(end.second - cell.second) + 1;
	for (int i = 0; i < max_cells; ++i)
	{
		if (isBlocked(cell))
			return false;

		if (t_max_x < t_max_y)
		{
			cell.first += step_x;
			t_max_x += t_delta_x;
		}
		else
		{
			cell.second += step_y;
			t_max_y += t_delta_y;
		}
	}
	return true;
}

void SpatialGrid::getEntityGridPositions(Entity entity,
	std::vector<GridPosition>& positions) const
{
	// Clear previous results while retaining allocated capacity.
	positions.clear();
	assert(registry.motions.has(entity) && "Entity must have a motion component");
	assert(registry.colliders.has(entity) && "Entity must have a collider component");
	const Motion& motion = registry.motions.get(entity);
	const Collider& collider = registry.colliders.get(entity);

	float min_x = motion.position.x;
	float max_x = motion.position.x;
	float min_y = motion.position.y;
	float max_y = motion.position.y;
	if (collider.type == ColliderType::Circle)
	{
		const float radius = std::abs(collider.radius);
		min_x -= radius;
		max_x += radius;
		min_y -= radius;
		max_y += radius;
	}
	else
	{
		assert(!collider.vertices.empty() && "Mesh collider must have vertices");
		min_x = min_y = std::numeric_limits<float>::max();
		max_x = max_y = std::numeric_limits<float>::lowest();
		const float c = collider.is_rotated ? std::cos(motion.angle) : 1.f;
		const float s = collider.is_rotated ? std::sin(motion.angle) : 0.f;
		for (const vec2& vertex : collider.vertices)
		{
			const vec2 scaled = vertex * motion.scale;
			const float x = motion.position.x + c * scaled.x - s * scaled.y;
			const float y = motion.position.y + s * scaled.x + c * scaled.y;
			min_x = std::min(min_x, x);
			max_x = std::max(max_x, x);
			min_y = std::min(min_y, y);
			max_y = std::max(max_y, y);
		}
	}
	const GridPosition first = worldToGridPosition({ min_x, min_y });
	const int first_x = first.first;
	const int last_x = static_cast<int>(std::ceil(max_x / cell_size)) - 1;
	const int first_y = first.second;
	const int last_y = static_cast<int>(std::ceil(max_y / cell_size)) - 1;
	if (first_x > last_x || first_y > last_y)
		return;

	// Generate unique cell positions in sorted order.
	for (int x = first_x; x <= last_x; ++x)
		for (int y = first_y; y <= last_y; ++y)
			positions.emplace_back(x, y);
}

void SpatialGrid::ensureGridContains(const std::vector<GridPosition>& positions)
{
	if (positions.empty())
		return;

	int min_x = positions.front().first;
	int max_x = min_x;
	int min_y = positions.front().second;
	int max_y = min_y;
	for (const GridPosition& position : positions)
	{
		min_x = std::min(min_x, position.first);
		max_x = std::max(max_x, position.first);
		min_y = std::min(min_y, position.second);
		max_y = std::max(max_y, position.second);
	}

	const int previous_min_x = grid_min_x;
	const int previous_min_y = grid_min_y;
	const size_t previous_columns = grid.size();
	const size_t previous_rows = grid.empty() ? 0 : grid.front().size();

	if (min_x < grid_min_x)
	{
		const size_t added_columns = static_cast<size_t>(grid_min_x - min_x);
		const size_t current_rows = grid.empty() ? 0 : grid.front().size();
		grid.insert(grid.begin(), added_columns,
			std::vector<SpatialGridCell>(current_rows));
		grid_min_x = min_x;
	}
	if (min_y < grid_min_y)
	{
		const size_t added_rows = static_cast<size_t>(grid_min_y - min_y);
		for (auto& column : grid)
			column.insert(column.begin(), added_rows, SpatialGridCell{});
		grid_min_y = min_y;
	}

	const size_t required_columns = static_cast<size_t>(max_x - grid_min_x + 1);
	const size_t required_rows = static_cast<size_t>(max_y - grid_min_y + 1);

	const size_t row_count = std::max(
		required_rows,
		grid.empty() ? size_t{0} : grid.front().size()
	);

	grid.resize(std::max(grid.size(), required_columns));
	for (auto& column : grid)
    	column.resize(row_count);

	// Growing the grid can shift the indices of every cell.
	if (grid_min_x != previous_min_x || grid_min_y != previous_min_y ||
		grid.size() != previous_columns || row_count != previous_rows)
		++version;
}

void SpatialGrid::registerEntity(Entity entity, EntityType type)
{
	// Reuse the temporary cell position buffer.
	getEntityGridPositions(entity, position_scratch);
	const auto& positions = position_scratch;
	if (positions.empty())
		return;
	ensureGridContains(positions);
	if (type == EntityType::Static)
		++version;

	for (const auto& position : positions)
	{
		SpatialGridCell& cell = grid[static_cast<size_t>(position.first - grid_min_x)]
			[static_cast<size_t>(position.second - grid_min_y)];
		if (type == EntityType::Static)
		{
			cell.static_entities.push_back(entity);
			if (registry.walls.has(entity))
				cell.has_wall = true;
		}
		else
			cell.dynamic_entities.push_back(entity);
	}

	// Retain occupied cells for future movement updates.
	if (type == EntityType::Dynamic)
		dynamic_entities[entity] = positions;
}

void SpatialGrid::clear()
{
	// Clear collision grid data.
	grid.clear();
	dynamic_entities.clear();
	grid_min_x = 0;
	grid_min_y = 0;
	++version;

	// Release pathfinding data associated with the old map.
	vector_field.reset();
}

void SpatialGrid::updateDynamicEntities()
{
	for (auto entity_it = dynamic_entities.begin(); entity_it != dynamic_entities.end(); )
	{
		const Entity entity = entity_it->first;
		if (!registry.motions.has(entity) || !registry.colliders.has(entity))
		{
			for (const GridPosition& position : entity_it->second)
			{
				const size_t x = static_cast<size_t>(position.first - grid_min_x);
				const size_t y = static_cast<size_t>(position.second - grid_min_y);
				if (x < grid.size() && y < grid[x].size())
					eraseEntity(grid[x][y].dynamic_entities, entity);
			}
			entity_it = dynamic_entities.erase(entity_it);
			continue;
		}

		// Reuse the buffer instead of allocating a new set each update.
		getEntityGridPositions(entity, position_scratch);
		const auto& new_positions = position_scratch;
		const auto& old_positions = entity_it->second;
		if (new_positions == old_positions)
		{
			++entity_it;
			continue;
		}
		ensureGridContains(new_positions);

		for (const GridPosition& position : old_positions)
			if (!std::binary_search(new_positions.begin(),
				new_positions.end(), position))
				eraseEntity(grid[static_cast<size_t>(position.first - grid_min_x)]
					[static_cast<size_t>(position.second - grid_min_y)].dynamic_entities, entity);

		for (const GridPosition& position : new_positions)
		{
			if (std::binary_search(old_positions.begin(),
				old_positions.end(), position))
				continue;
			const size_t x = static_cast<size_t>(position.first - grid_min_x);
			const size_t y = static_cast<size_t>(position.second - grid_min_y);
			grid[x][y].dynamic_entities.push_back(entity);
		}
		entity_it->second = new_positions;
		++entity_it;
	}
}

GridIndexBounds SpatialGrid::getPlayerCenteredWindowBounds() const
{
	// Return indices for a 1.5-screen-sized window around the player, clipped to the grid edges.
	const float window_width = 1.5f * window_width_px;
	const float window_height = 1.5f * window_height_px;

	assert(!registry.players.entities.empty() && "A player is required to center the grid window");
	const Entity player = registry.players.entities.front();
	assert(registry.motions.has(player) && "Player must have a motion component");
	const vec2 player_position = registry.motions.get(player).position;

	const int window_first_x = static_cast<int>(std::floor(
		(player_position.x - window_width / 2.f) / cell_size));
	const int window_last_x = static_cast<int>(std::ceil(
		(player_position.x + window_width / 2.f) / cell_size)) - 1;
	const int window_first_y = static_cast<int>(std::floor(
		(player_position.y - window_height / 2.f) / cell_size));
	const int window_last_y = static_cast<int>(std::ceil(
		(player_position.y + window_height / 2.f) / cell_size)) - 1;

	if (grid.empty())
		return { { 0, 0 }, { 0, 0 } };

	const int grid_last_x = grid_min_x + static_cast<int>(grid.size()) - 1;
	const int grid_last_y = grid_min_y + static_cast<int>(grid.front().size()) - 1;
	const int first_x = std::max(window_first_x, grid_min_x);
	const int last_x = std::min(window_last_x, grid_last_x);
	const int first_y = std::max(window_first_y, grid_min_y);
	const int last_y = std::min(window_last_y, grid_last_y);
	if (first_x > last_x || first_y > last_y)
		return { { 0, 0 }, { 0, 0 } };

	return {
		{ static_cast<unsigned int>(first_x - grid_min_x), static_cast<unsigned int>(first_y - grid_min_y) },
		{ static_cast<unsigned int>(last_x - grid_min_x + 1), static_cast<unsigned int>(last_y - grid_min_y + 1) }
	};
}


void SpatialGrid::getNearbyDynamicEntities(vec2 position, float radius, std::vector<Entity>& out) const
{
	out.clear();
	const GridPosition min_cell = worldToGridPosition(position - vec2(radius));
	const GridPosition max_cell = worldToGridPosition(position + vec2(radius));
	for (int x = min_cell.first; x <= max_cell.first; ++x) {
		for (int y = min_cell.second; y <= max_cell.second; ++y) {
			const std::optional<GridIndex> index = gridPositionToIndex({ x, y });
			if (!index)
				continue;
			const auto& cell_entities = grid[index->first][index->second].dynamic_entities;
			out.insert(out.end(), cell_entities.begin(), cell_entities.end());
		}
	}
	// An entity spanning several cells is listed in each, so remove the duplicates.
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
}
