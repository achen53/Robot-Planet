#include "map_generation_system.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <random>

#include "world_init.hpp"
#include "spatial_grid.hpp"
#include "tiny_ecs_registry.hpp"
#include "visual_theme.hpp"

namespace
{
	constexpr float outer_wall_thickness = 1000.f;
	constexpr float structure_room_wall_thickness = 1000.f;
	constexpr int min_structure_spacing = 2; // In map cells.

	struct CellMarkers
	{
		vec2 teleport_position_sum = { 0.f, 0.f };
		int teleport_tile_count = 0;
	};

	constexpr map_generation::CellTemplate empty_ground = {{
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............",
		"............"
	}};

	constexpr map_generation::CellTemplate big_rock = {{
		"............",
		"...######...",
		"..########..",
		".##########.",
		".##########.",
		".##########.",
		".##########.",
		".##########.",
		".##########.",
		"..########..",
		"...######...",
		"............"
	}};

	constexpr map_generation::CellTemplate l_shaped_wall = {{
		"............",
		".##.........",
		".##.........",
		".##.........",
		".##.........",
		".##.........",
		".##.........",
		".##.........",
		".##########.",
		".##########.",
		"............",
		"............"
	}};

	constexpr map_generation::CellTemplate random_rocks = {{
		"............",
		"...##.......",
		"..####......",
		"..####......",
		"...##.......",
		"........##..",
		".......####.",
		"..##...####.",
		".####...##..",
		".####.......",
		"..##........",
		"............"
	}};

	constexpr map_generation::CellTemplate structure = {{
		"............",
		"............",
		"..########..",
		"..########..",
		"..########..",
		"..########..",
		"..########..",
		"..########..",
		"..########..",
		"..########..",
		".....TT.....",
		"............"
	}};

	constexpr map_generation::CellTemplate arc = {{
		"............",
		"......####..",
		"....#####...",
		"...####.....",
		"...##.......",
		"...##.......",
		"...##.......",
		"...###......",
		"....###.....",
		"....#####...",
		"......####..",
		"............"
	}};

	constexpr map_generation::CellTemplate upgrade_temple = {{
		"............",
		".####..####.",
		".#........#.",
		".#.##..##.#.",
		".#.#....#.#.",
		".....U......",
		"............",
		".#.#....#.#.",
		".#.##..##.#.",
		".#........#.",
		".####..####.",
		"............"
	}};

	// The same room as the upgrade temple, with a weapon (W) in place of the upgrade.
	constexpr map_generation::CellTemplate weapon_temple = {{
		"............",
		".####..####.",
		".#........#.",
		".#.##..##.#.",
		".#.#....#.#.",
		".....W......",
		"............",
		".#.#....#.#.",
		".#.##..##.#.",
		".#........#.",
		".####..####.",
		"............"
	}};

	constexpr map_generation::CellTemplate big_small_rock = {{
		"............",
		"............",
		"...#####....",
		"..#######...",
		"..#######...",
		"..#######...",
		"....####....",
		"............",
		"............",
		"........##..",
		"............",
		"............"
	}};

	constexpr map_generation::CellTemplate little_rocks = {{
		"............",
		"............",
		"...#........",
		"...##.......",
		".........#..",
		".........#..",
		"............",
		"............",
		"............",
		"....##......",
		"....##......",
		"............"
	}};

	constexpr map_generation::CellTemplate vertical_wall = {{
		"............",
		".........##.",
		"......####..",
		".....##.....",
		".....#......",
		"...###......",
		"...#........",
		"..##........",
		"............",
		"............",
		"............",
		"............"
	}};

	int cell_ring(int cell_index)
	{
		const int row = map_generation::cell_row(cell_index);
		const int column = map_generation::cell_column(cell_index);
		return std::max(std::abs(row - map_generation::map_rows / 2),
			std::abs(column - map_generation::map_columns / 2));
	}

	const map_generation::CellTemplate& select_regular_template(int roll)
	{
		if (roll < 55)
			return empty_ground;
		if (roll < 65)
			return big_rock;
		if (roll < 70)
			return l_shaped_wall;
		if (roll < 80)
			return random_rocks;
		if (roll < 85)
			return arc;
		if (roll < 90)
			return big_small_rock;
		if (roll < 95)
			return little_rocks;
		return vertical_wall;
	}

	// Choose a wall sprite based on the walls beside this tile.
	// This only changes the artwork, not the wall's collision or position.
	TEXTURE_ASSET_ID choose_wall_texture(
		const map_generation::CellTemplate& cell,
		int row, int column, int rotation)
	{
		const int size = map_generation::cell_tiles;

		// Check which neighboring tiles are also walls.
		bool north = row > 0 && cell.tiles[row - 1][column] == '#';
		bool south = row < size - 1 && cell.tiles[row + 1][column] == '#';
		bool west = column > 0 && cell.tiles[row][column - 1] == '#';
		bool east = column < size - 1 && cell.tiles[row][column + 1] == '#';

		// The map can rotate its layouts randomly.
		// Rotate the connections too so the artwork still lines up.
		for (int i = 0; i < rotation; i++) {
			bool old_north = north;
			north = west;
			west = south;
			south = east;
			east = old_north;
		}

		// Straight walls connect on opposite sides.
		if (east && west && !north && !south)
			return TEXTURE_ASSET_ID::WALL_STRAIGHT_H;

		if (north && south && !east && !west)
			return TEXTURE_ASSET_ID::WALL_STRAIGHT_V;

		// Use a regular block for corners, thick walls, junctions, isolated blocks, or shapes without a matching sprite.
		return TEXTURE_ASSET_ID::WALL_BLOCK;
	}

	void generate_cell(
		const map_generation::CellTemplate& cell,
		vec2 origin,
		int rotation,
		CellMarkers* markers = nullptr,
		bool hide_wall_sprites = false,
		WeaponType weapon_type = WeaponType::Gun,
		bool skip_wall_colliders = false)
	{
		auto& map_cell = map_generation::map_cells[map_generation::cell_at(origin)];
		for (int row = 0; row < map_generation::cell_tiles; row++) {

			for (int column = 0; column < map_generation::cell_tiles; column++) {
				const char tile = cell.tiles[row][column];
				int rotated_row = row;
				int rotated_column = column;

				if (rotation == 1) {
					rotated_row = column;
					rotated_column = map_generation::cell_tiles - 1 - row;
				} else if (rotation == 2) {
					rotated_row = map_generation::cell_tiles - 1 - row;
					rotated_column = map_generation::cell_tiles - 1 - column;
				} else if (rotation == 3) {
					rotated_row = map_generation::cell_tiles - 1 - column;
					rotated_column = row;
				}

				const vec2 position = origin + vec2(
					(rotated_column + 0.5f) * map_generation::tile_size,
					(rotated_row + 0.5f) * map_generation::tile_size);

				map_cell.tiles[rotated_row * map_generation::cell_tiles + rotated_column] = tile;
				switch (tile) {
				case '#':
				{
					// Food Structure 1 uses its own fitted collision mesh.
					if (skip_wall_colliders)
						break;

					// Find the appropriate wall sprite for this tile.
					const TEXTURE_ASSET_ID wall_texture =
						choose_wall_texture(cell, row, column, rotation);

					// Keep the wall collision, but hide its artwork under buildings.
					Entity wall = createWall(
						position,
						{ map_generation::tile_size, map_generation::tile_size },
						wall_texture
					);

					if (hide_wall_sprites) {
						registry.renderRequests.remove(wall);
					}
					break;
				}
				// TODO: Implement upgrade drop spawn
				case 'U':
					map_cell.upgrade_temple_orb = createUpgradeDrop(position);
					break;
				// A weapon on the ground. The caller chooses which one.
				case 'W':
					createWeaponPickup(position, weapon_type);
					break;
				// TODO: Implement teleport cell for structures
				case 'T':
					if (markers != nullptr) {
						markers->teleport_position_sum += position;
						markers->teleport_tile_count++;
					}
					break;
				case '.':
					break;
				default:
					assert(false && "Unknown map tile");
				}
			}
		}
	}

	void generate_outer_walls(vec2 size)
	{
		createWall({ size.x / 2.f, -outer_wall_thickness / 2.f }, { size.x + 2.f * outer_wall_thickness, outer_wall_thickness });
		createWall({ size.x / 2.f, size.y + outer_wall_thickness / 2.f }, { size.x + 2.f * outer_wall_thickness, outer_wall_thickness });
		createWall({ -outer_wall_thickness / 2.f, size.y / 2.f }, { outer_wall_thickness, size.y + 2.f * outer_wall_thickness });
		createWall({ size.x + outer_wall_thickness / 2.f, size.y / 2.f }, { outer_wall_thickness, size.y + 2.f * outer_wall_thickness });
	}

	// Hand-placed rock for Structure 2: a solid block of wall tiles centered on `center`.
	// `center` must be offset so the block's corners land on the 50-unit tile grid.
	void create_rock(vec2 center, int tiles_x, int tiles_y)
	{
		const float tile = map_generation::tile_size;
		const vec2 top_left = center - vec2(tiles_x * tile, tiles_y * tile) / 2.f;
		for (int y = 0; y < tiles_y; y++)
			for (int x = 0; x < tiles_x; x++)
				createWall(top_left + vec2((x + 0.5f) * tile, (y + 0.5f) * tile),
					{ tile, tile }, TEXTURE_ASSET_ID::WALL_BLOCK);
	}

	void generate_structure_room(vec2 center, float room_size, bool circular)
	{
		if (circular) {
			const float radius = map_generation::structure3_room_radius;
			const float outer_radius = radius + structure_room_wall_thickness;
			const float row_height = map_generation::tile_size;
			for (float y = -outer_radius + row_height / 2.f; y < outer_radius; y += row_height) {
				const float inner_x = std::abs(y) < radius ? std::sqrt(radius * radius - y * y) : 0.f;
				const float width = outer_radius - inner_x;
				createWall(center + vec2(-(outer_radius + inner_x) / 2.f, y), { width, row_height });
				createWall(center + vec2((outer_radius + inner_x) / 2.f, y), { width, row_height });
			}
			return;
		}

		const float half_size = room_size / 2.f;
		const float wall_offset = half_size + structure_room_wall_thickness / 2.f;
		const float wall_length = room_size + 2.f * structure_room_wall_thickness;

		createWall({ center.x, center.y - wall_offset }, { wall_length, structure_room_wall_thickness });
		createWall({ center.x, center.y + wall_offset }, { wall_length, structure_room_wall_thickness });
		createWall({ center.x - wall_offset, center.y }, { structure_room_wall_thickness, wall_length });
		createWall({ center.x + wall_offset, center.y }, { structure_room_wall_thickness, wall_length });
	}
}

void map_generation::reveal_visible_cells(vec2 view_min, vec2 view_max)
{
	const vec2 first = (view_min - vec2(tile_size)) / cell_size;
	const vec2 end = (view_max - vec2(tile_size)) / cell_size;
	const int first_column = std::clamp(static_cast<int>(std::floor(first.x)), 0, map_columns);
	const int first_row = std::clamp(static_cast<int>(std::floor(first.y)), 0, map_rows);
	const int end_column = std::clamp(static_cast<int>(std::ceil(end.x)), 0, map_columns);
	const int end_row = std::clamp(static_cast<int>(std::ceil(end.y)), 0, map_rows);

	for (int row = first_row; row < end_row; ++row)
		for (int column = first_column; column < end_column; ++column)
			map_cells[index_of_cell(row, column)].visited = true;
}

vec2 map_generation::map_size()
{
	// return { map_columns * cell_size, map_rows * cell_size };
	// TODO: remove this hard coded +1 tile gap from the arena walls once enemy stops getting caught on walls
	return { map_columns * cell_size + 2.f * tile_size,
		map_rows * cell_size + 2.f * tile_size };
}

void map_generation::generate()
{
	spatial_grid.clear();
	map_cells = {};
	map_player_position = map_size() / 2.f;

	std::mt19937 random_engine(std::random_device{}());
	std::uniform_int_distribution<int> cell_distribution(0, map_rows * map_columns - 1);
	std::uniform_int_distribution<int> layout_distribution(0, 99);
	std::uniform_int_distribution<int> rotation_distribution(0, 3);

	// Cover the overworld with repeating sand tiles.
	// One large floor entity is enough for the whole map.
	const vec2 overworld_size = map_size();

	createTiledFloor(
		overworld_size / 2.f,
		overworld_size,
		TEXTURE_ASSET_ID::FLOOR_SAND
	);

	// Keep structure floors separate from the overworld floor.
	// The renderer chooses steel or cheese according to the active theme.
	for (int i = 0; i < 3; i++)
		createTiledFloor(
			structure_room_centers[i],
			structure_room_sizes[i],
			TEXTURE_ASSET_ID::FLOOR_STEEL
		);

	int structure_cells[3];
	for (int i = 0; i < 3; i++) {
		bool too_close;
		do {
			structure_cells[i] = cell_distribution(random_engine);
			const int row = cell_row(structure_cells[i]);
			const int column = cell_column(structure_cells[i]);
			too_close = false;
			for (int j = 0; j < i; j++) {
				const int rows_apart = std::abs(row - cell_row(structure_cells[j]));
				const int columns_apart = std::abs(column - cell_column(structure_cells[j]));
				if (std::max(rows_apart, columns_apart) < min_structure_spacing) {
					too_close = true;
					break;
				}
			}
		} while (cell_ring(structure_cells[i]) != i + 2 || too_close);
	}

	int upgrade_temple_cells[3];
	for (int i = 0; i < 3; i++) {
		const int ring = i < 2 ? 4 : 3;
		bool occupied;
		do {
			upgrade_temple_cells[i] = cell_distribution(random_engine);
			occupied = std::find(std::begin(structure_cells), std::end(structure_cells),
				upgrade_temple_cells[i]) != std::end(structure_cells);
			for (int j = 0; j < i; j++)
				occupied = occupied || upgrade_temple_cells[i] == upgrade_temple_cells[j];
		} while (cell_ring(upgrade_temple_cells[i]) != ring || occupied);
	}

	// Two weapon temples, one on ring 3 and one on ring 4. They never share a
	// cell with a structure or an upgrade temple.
	int weapon_temple_cells[2];
	for (int i = 0; i < 2; i++) {
		const int ring = i == 0 ? 3 : 4;
		bool occupied;
		do {
			weapon_temple_cells[i] = cell_distribution(random_engine);
			occupied = std::find(std::begin(structure_cells), std::end(structure_cells),
				weapon_temple_cells[i]) != std::end(structure_cells) ||
				std::find(std::begin(upgrade_temple_cells), std::end(upgrade_temple_cells),
				weapon_temple_cells[i]) != std::end(upgrade_temple_cells);
		} while (cell_ring(weapon_temple_cells[i]) != ring || occupied);
	}

	// Each weapon temple holds a different weapon (never the starting Gun).
	std::array<WeaponType, 5> weapon_pool = {
		WeaponType::MachineGun, WeaponType::Shotgun,
		WeaponType::Sniper, WeaponType::Cannon,
		WeaponType::Sprayer
	};
	std::shuffle(weapon_pool.begin(), weapon_pool.end(), random_engine);
	const WeaponType weapon_temple_types[2] = { weapon_pool[0], weapon_pool[1] };

	const int starting_cell = index_of_cell(map_rows / 2, map_columns / 2);
	CellMarkers structure_markers[3];
	vec2 structure_sprite_positions[3];

	for (int row = 0; row < map_rows; row++) {
		for (int column = 0; column < map_columns; column++) {
			const int cell_index = index_of_cell(row, column);
			// TODO: remove this hard coded +1 tile gap from the arena walls once enemy stops getting caught on walls
			const vec2 origin = cell_origin(cell_index);
			int structure_index = -1;
			for (int i = 0; i < 3; i++) {
				if (cell_index == structure_cells[i])
					structure_index = i;
			}
			int weapon_temple_index = -1;
			for (int i = 0; i < 2; i++) {
				if (cell_index == weapon_temple_cells[i])
					weapon_temple_index = i;
			}

			if (cell_index == starting_cell)
				generate_cell(empty_ground, origin, 0);
			else if (structure_index >= 0) {

				// Food structures provide their own fitted collision meshes.
				generate_cell(
					structure,
					origin,
					0,
					&structure_markers[structure_index],
					true,
					WeaponType::Gun,
					visual_theme::isFoodPlanet()
				);

				structure_sprite_positions[structure_index] =
					origin + vec2(cell_size / 2.f);
			}
			else if (std::find(std::begin(upgrade_temple_cells), std::end(upgrade_temple_cells),
				cell_index) != std::end(upgrade_temple_cells))
				generate_cell(upgrade_temple, origin, 0);
			else if (weapon_temple_index >= 0)
				generate_cell(weapon_temple, origin, 0, nullptr, false,
					weapon_temple_types[weapon_temple_index]);
			else {
				generate_cell(select_regular_template(layout_distribution(random_engine)), origin, rotation_distribution(random_engine));
				map_cells[cell_index].regular = true;
			}
			map_cells[cell_index].structure = structure_index;
			map_cells[cell_index].weapon_temple = weapon_temple_index >= 0;
		}
	}

	generate_outer_walls(map_size());

	// Draw the first visible ring just outside the playable overworld.
	// The existing large wall colliders remain unchanged.
	const vec2 world_size = map_size();
	const float tile = tile_size;
	const float half_tile = tile / 2.f;

	// Four repeating edges.
	createBoundaryVisual(
		{ world_size.x / 2.f, -half_tile },
		{ world_size.x, tile },
		TEXTURE_ASSET_ID::BOUNDARY_N
	);

	createBoundaryVisual(
		{ world_size.x / 2.f, world_size.y + half_tile },
		{ world_size.x, tile },
		TEXTURE_ASSET_ID::BOUNDARY_S
	);

	createBoundaryVisual(
		{ -half_tile, world_size.y / 2.f },
		{ tile, world_size.y },
		TEXTURE_ASSET_ID::BOUNDARY_W
	);

	createBoundaryVisual(
		{ world_size.x + half_tile, world_size.y / 2.f },
		{ tile, world_size.y },
		TEXTURE_ASSET_ID::BOUNDARY_E
	);

	// Four corners, each using one tile.
	createBoundaryVisual(
		{ -half_tile, -half_tile },
		{ tile, tile },
		TEXTURE_ASSET_ID::BOUNDARY_CORNER_NW
	);

	createBoundaryVisual(
		{ world_size.x + half_tile, -half_tile },
		{ tile, tile },
		TEXTURE_ASSET_ID::BOUNDARY_CORNER_NE
	);

	createBoundaryVisual(
		{ world_size.x + half_tile, world_size.y + half_tile },
		{ tile, tile },
		TEXTURE_ASSET_ID::BOUNDARY_CORNER_SE
	);

	createBoundaryVisual(
		{ -half_tile, world_size.y + half_tile },
		{ tile, tile },
		TEXTURE_ASSET_ID::BOUNDARY_CORNER_SW
	);

	const TEXTURE_ASSET_ID structure_textures[3] = {
		TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER,
		TEXTURE_ASSET_ID::STRUCTURE_REACTOR_HUB,
		TEXTURE_ASSET_ID::STRUCTURE_COMMAND_CORE
	};

	const AreaType structure_areas[] = { AreaType::Structure1, AreaType::Structure2, AreaType::Structure3 };
	for (int i = 0; i < 3; i++) {
		const vec2 center = structure_room_centers[i];
		generate_structure_room(center, structure_room_sizes[i].x, i == 2);
		if (i == 1) {
			// Structure 2: four hand-placed 4x4-tile rocks around the open centre.
			for (float dx : { -300.f, 300.f })
				for (float dy : { -300.f, 300.f })
					create_rock(center + vec2(dx, dy), 4, 4);
		}
		createStructure1Sprite(
			structure_sprite_positions[i],
			vec2(tile_size * 8.f),
			structure_textures[i]
		);
		const vec2 entrance = structure_markers[i].teleport_position_sum / (float)structure_markers[i].teleport_tile_count;
		createTeleportBlock(entrance, { tile_size * 2.f, tile_size }, center, structure_areas[i], i == 0);
		if (visual_theme::isFoodPlanet()) {

			// Use one centered sauce exit instead of two separate tiles.
			Entity exit = createTeleportBlock(
				center,
				{ tile_size * 2.f, tile_size },
				entrance,
				AreaType::Overworld,
				false
			);

			registry.teleporters.get(exit).source_area =
				structure_areas[i];
		}
		else {

			// Preserve the original Classic exit tiles.
			for (float offset : {
				-tile_size / 2.f,
					tile_size / 2.f
			}) {

				Entity exit = createTeleportBlock(
					center + vec2(offset, 0.f),
					vec2(tile_size),
					entrance,
					AreaType::Overworld,
					false
				);

				registry.teleporters.get(exit).source_area =
					structure_areas[i];
			}
		}
	}
}
