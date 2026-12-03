#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "common.hpp"

namespace map_generation
{
	constexpr float tile_size = 50.f;

	// Repeat the cheese pattern.
	constexpr float ground_texture_world_size = 50.f;

	// Brightness multiplier for the cheese ground.
	constexpr float ground_texture_brightness = 0.60f;

	constexpr int cell_tiles = 12;
	constexpr float cell_size = tile_size * cell_tiles;
	constexpr int map_columns = 9;
	constexpr int map_rows = 9;

	constexpr int cell_count = map_columns * map_rows;

	// A cell is identified by one index into map_cells: row-major, so row * map_columns + column.
	constexpr int index_of_cell(int row, int column) { return row * map_columns + column; }
	constexpr int cell_row(int cell_index) { return cell_index / map_columns; }
	constexpr int cell_column(int cell_index) { return cell_index % map_columns; }
	// World position of the cell's top-left corner. The map is offset by one tile from the world origin
	// (see map_size).
	inline vec2 cell_origin(int cell_index)
	{
		return vec2(tile_size) + vec2(static_cast<float>(cell_column(cell_index)),
			static_cast<float>(cell_row(cell_index))) * cell_size;
	}
	// Index of the cell containing a world position, or -1 if the position is outside the cells.
	inline int cell_at(vec2 world_position)
	{
		const vec2 cell = glm::floor((world_position - vec2(tile_size)) / cell_size);
		if (cell.x < 0.f || cell.y < 0.f || cell.x >= map_columns || cell.y >= map_rows)
			return -1;
		return index_of_cell(static_cast<int>(cell.y), static_cast<int>(cell.x));
	}

	constexpr float structure_room_size = 1000.f;
	constexpr float structure2_room_size = 1500.f;
	constexpr float structure3_room_radius = structure_room_size / 2.f + tile_size;
	inline const vec2 structure_room_centers[] = {
		{ 10000.f, 10000.f },
		{ 15000.f, 10000.f },
		{ 20000.f, 10000.f }
	};
	inline const vec2 structure_room_sizes[] = {
		vec2(structure_room_size), vec2(structure2_room_size), vec2(structure3_room_radius * 2.f)
	};

	struct CellTemplate
	{
		std::array<std::string_view, cell_tiles> tiles;
	};

	struct MapCell
	{
		std::array<char, cell_tiles * cell_tiles> tiles{};
		bool visited = false;
		int structure = -1;
		std::optional<Entity> upgrade_temple_orb;
		bool weapon_temple = false;
		// A regular template cell: not the starting cell, a structure or a temple. Enemies spawn only here.
		bool regular = false;
	};
	inline std::array<MapCell, cell_count> map_cells;
	inline vec2 map_player_position = { 0.f, 0.f };
	void reveal_visible_cells(vec2 view_min, vec2 view_max);

	vec2 map_size();
	void generate();
}
