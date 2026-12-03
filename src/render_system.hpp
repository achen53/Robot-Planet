#pragma once

#include <array>
#include <map>
#include <utility>
#include <vector>
#include "common.hpp"
#include "components.hpp"
#include "tiny_ecs.hpp"
#include "game_settings.hpp"

// System responsible for setting up OpenGL and for rendering all the
// visual entities in the game
class RenderSystem {
	/**
	 * The following arrays store the assets the game will use. They are loaded
	 * at initialization and are assumed to not be modified by the render loop.
	 *
	 * Whenever possible, add to these lists instead of creating dynamic state
	 * it is easier to debug and faster to execute for the computer.
	 */
	 // Texture handles indexed by asset ID.
	std::array<GLuint, texture_count> texture_gl_handles{};

	// Owned GPU textures, excluding shared references.
	std::array<GLuint, texture_count> owned_texture_gl_handles{};

	// Original dimensions of loaded textures.
	std::array<ivec2, texture_count> texture_dimensions{};

	//const std::vector<std::pair<GEOMETRY_BUFFER_ID, std::string>> mesh_paths = {
	//};
	//std::array<Mesh, geometry_count> meshes;

	// Keep repeated paths and animation frames in their original order.
	const std::array<std::string, texture_count> texture_paths = {
		// Common: Player idle sprite.
		textures_path("common/player/idle.png"),

		// Food theme: Basic enemy (Burger) idle.
		textures_path("food/enemies/basic/idle.png"),

		// Food theme: Ranged enemy (Soda) base frame.
		textures_path("food/enemies/ranged/frame_01.png"),

		// Common: Player running animation.
		textures_path("common/player/run_01.png"),
		textures_path("common/player/run_02.png"),
		textures_path("common/player/run_03.png"),
		textures_path("common/player/idle.png"),
		textures_path("common/player/run_05.png"),
		textures_path("common/player/run_06.png"),
		textures_path("common/player/run_07.png"),

		// Food theme: Cheese floor.
		textures_path("food/environment/floor_cheese.png"),

		// Classic theme: Steel floor and wall tiles.
		textures_path("classic/environment/floor_steel.png"),
		textures_path("classic/environment/wall_block.png"),

		// Classic theme: Straight wall tiles.
		textures_path("classic/environment/wall_straight_h.png"),
		textures_path("classic/environment/wall_straight_v.png"),

		// Classic theme: Wall corner tiles.
		textures_path("classic/environment/wall_corner_nw.png"),
		textures_path("classic/environment/wall_corner_ne.png"),
		textures_path("classic/environment/wall_corner_se.png"),
		textures_path("classic/environment/wall_corner_sw.png"),

		// Classic theme: Map boundary edges.
		textures_path("classic/environment/boundary_n.png"),
		textures_path("classic/environment/boundary_e.png"),
		textures_path("classic/environment/boundary_s.png"),
		textures_path("classic/environment/boundary_w.png"),

		// Classic theme: Map boundary corners.
		textures_path("classic/environment/boundary_corner_nw.png"),
		textures_path("classic/environment/boundary_corner_ne.png"),
		textures_path("classic/environment/boundary_corner_se.png"),
		textures_path("classic/environment/boundary_corner_sw.png"),

		// Common: Gun animation.
		textures_path("common/weapons/gun/idle.png"),
		textures_path("common/weapons/gun/hold.png"),
		textures_path("common/weapons/gun/fire_01.png"),
		textures_path("common/weapons/gun/fire_02.png"),
		textures_path("common/weapons/gun/fire_03.png"),
		textures_path("common/weapons/gun/recover.png"),

		// Food theme: Player portrait.
		textures_path("food/ui/preparation/robot_portrait.png"),

		// Food theme: Burger running animation.
		textures_path("food/enemies/basic/run_01.png"),
		textures_path("food/enemies/basic/run_02.png"),
		textures_path("food/enemies/basic/run_03.png"),
		textures_path("food/enemies/basic/run_04.png"),
		textures_path("food/enemies/basic/run_05.png"),
		textures_path("food/enemies/basic/run_06.png"),

		// Food theme: Soda animation frames.
		textures_path("food/enemies/ranged/frame_02.png"),
		textures_path("food/enemies/ranged/frame_03.png"),
		textures_path("food/enemies/ranged/frame_05.png"),

		// Classic theme: Boss fallback sprite.
		textures_path("classic/boss/body/fallback_idle.png"),

		// Classic theme: Structure exteriors.
		textures_path("classic/structures/structure_01_defense_bunker.png"),
		textures_path("classic/structures/structure_02_reactor_hub.png"),
		textures_path("classic/structures/structure_03_command_core.png"),

		// Food theme: Onion Dasher idle and running animation.
		textures_path("food/enemies/dasher/idle.png"),
		textures_path("food/enemies/dasher/run_01.png"),
		textures_path("food/enemies/dasher/run_02.png"),
		textures_path("food/enemies/dasher/run_03.png"),
		textures_path("food/enemies/dasher/run_04.png"),
		textures_path("food/enemies/dasher/run_05.png"),
		textures_path("food/enemies/dasher/run_06.png"),

		// Classic theme: Boss pillar.
		textures_path("classic/boss/pillars/pillar.png"),

		// Food theme: Start menu background.
		textures_path("food/ui/menus/start_menu_background.png"),

		// Food theme: Preparation menu assets.
		textures_path("food/ui/preparation/preparation_panel.png"),
		textures_path("food/ui/preparation/info_panel.png"),
		textures_path("food/ui/button_green.png"),
		textures_path("food/ui/preparation/robot_card.png"),

		// Food theme: Level-up panel and stat cards.
		textures_path("food/ui/stat_upgrades/panel.png"),
		textures_path("food/ui/stat_upgrades/health.png"),
		textures_path("food/ui/stat_upgrades/damage.png"),
		textures_path("food/ui/stat_upgrades/speed.png"),

		// Food theme: Health and experience HUD panel.
		textures_path("food/ui/hud/panel.png"),

		// Food theme: Health bar frames (0-10).
		textures_path("food/ui/hud/hp_00.png"),
		textures_path("food/ui/hud/hp_01.png"),
		textures_path("food/ui/hud/hp_02.png"),
		textures_path("food/ui/hud/hp_03.png"),
		textures_path("food/ui/hud/hp_04.png"),
		textures_path("food/ui/hud/hp_05.png"),
		textures_path("food/ui/hud/hp_06.png"),
		textures_path("food/ui/hud/hp_07.png"),
		textures_path("food/ui/hud/hp_08.png"),
		textures_path("food/ui/hud/hp_09.png"),
		textures_path("food/ui/hud/hp_10.png"),

		// Food theme: Experience bar frames (0-10).
		textures_path("food/ui/hud/xp_00.png"),
		textures_path("food/ui/hud/xp_01.png"),
		textures_path("food/ui/hud/xp_02.png"),
		textures_path("food/ui/hud/xp_03.png"),
		textures_path("food/ui/hud/xp_04.png"),
		textures_path("food/ui/hud/xp_05.png"),
		textures_path("food/ui/hud/xp_06.png"),
		textures_path("food/ui/hud/xp_07.png"),
		textures_path("food/ui/hud/xp_08.png"),
		textures_path("food/ui/hud/xp_09.png"),
		textures_path("food/ui/hud/xp_10.png"),

		// Food theme: Tomato projectiles.
		textures_path("food/projectiles/tomato_green.png"),
		textures_path("food/projectiles/tomato_red.png"),
		textures_path("food/projectiles/tomato_yellow.png"),

		// Common: Dialogs and information panels.
		textures_path("common/ui/dialog_panel.png"),
		textures_path("common/ui/button_blue.png"),
		textures_path("common/ui/fps_panel.png"),
		textures_path("common/ui/countdown_panel.png"),

		// Food theme: Additional stat upgrade icons.
		textures_path("food/ui/stat_upgrades/bullet_speed.png"),
		textures_path("food/ui/stat_upgrades/health_regen.png"),
		textures_path("food/ui/stat_upgrades/fire_rate.png"),
		textures_path("food/ui/stat_upgrades/bullet_size.png"),
		textures_path("food/ui/stat_upgrades/pierce.png"),

		// Classic theme: Basic enemy idle and running animation.
		textures_path("classic/enemies/basic/idle.png"),
		textures_path("classic/enemies/basic/run_01.png"),
		textures_path("classic/enemies/basic/run_02.png"),
		textures_path("classic/enemies/basic/run_03.png"),
		textures_path("classic/enemies/basic/run_04.png"),
		textures_path("classic/enemies/basic/run_05.png"),
		textures_path("classic/enemies/basic/run_06.png"),

		// Classic theme: Dasher idle and running animation.
		textures_path("classic/enemies/dasher/idle.png"),
		textures_path("classic/enemies/dasher/run_01.png"),
		textures_path("classic/enemies/dasher/run_02.png"),
		textures_path("classic/enemies/dasher/run_03.png"),
		textures_path("classic/enemies/dasher/run_04.png"),
		textures_path("classic/enemies/dasher/run_05.png"),
		textures_path("classic/enemies/dasher/run_06.png"),
		textures_path("classic/enemies/dasher/run_07.png"),
		textures_path("classic/enemies/dasher/run_08.png"),

		// Classic theme: Ranged enemy firing animation.
		textures_path("classic/enemies/ranged/idle.png"),
		textures_path("classic/enemies/ranged/recoil.png"),
		textures_path("classic/enemies/ranged/recover.png"),

		// Classic theme: Sand floor.
		textures_path("classic/environment/floor_sand.png"),

		// Classic theme: Player portrait.
		textures_path("classic/ui/preparation/player_portrait.png"),

		// Food theme: Map boundaries.
		textures_path("food/environment/boundary_horizontal.png"),
		textures_path("food/environment/boundary_vertical.png"),

		// Classic theme: Stat upgrade icons.
		textures_path("classic/ui/stat_upgrades/health.png"),
		textures_path("classic/ui/stat_upgrades/damage.png"),
		textures_path("classic/ui/stat_upgrades/move_speed.png"),
		textures_path("classic/ui/stat_upgrades/bullet_speed.png"),
		textures_path("classic/ui/stat_upgrades/health_regen.png"),
		textures_path("classic/ui/stat_upgrades/fire_rate.png"),
		textures_path("classic/ui/stat_upgrades/bullet_size.png"),
		textures_path("classic/ui/stat_upgrades/pierce.png"),

		// Classic theme: Base ability icons.
		textures_path("classic/ui/abilities/shield.png"),
		textures_path("classic/ui/abilities/rage.png"),
		textures_path("classic/ui/abilities/big_bullet.png"),
		textures_path("classic/ui/abilities/shockwave.png"),
		textures_path("classic/ui/abilities/fire_zone.png"),

		// Classic theme: Shield upgrades.
		textures_path("classic/ui/abilities/upgrades/shield_power.png"),
		textures_path("classic/ui/abilities/upgrades/shield_reflection.png"),
		textures_path("classic/ui/abilities/upgrades/shield_recovery.png"),

		// Classic theme: Rage upgrades.
		textures_path("classic/ui/abilities/upgrades/rage_endless.png"),
		textures_path("classic/ui/abilities/upgrades/rage_frenzy.png"),
		textures_path("classic/ui/abilities/upgrades/rage_last_stand.png"),

		// Classic theme: Big Bullet upgrades.
		textures_path("classic/ui/abilities/upgrades/big_bullet_heavy.png"),
		textures_path("classic/ui/abilities/upgrades/big_bullet_magazine.png"),
		textures_path("classic/ui/abilities/upgrades/big_bullet_double_shot.png"),

		// Classic theme: Shockwave upgrades.
		textures_path("classic/ui/abilities/upgrades/shockwave_bullet_clear.png"),
		textures_path("classic/ui/abilities/upgrades/shockwave_epicenter.png"),
		textures_path("classic/ui/abilities/upgrades/shockwave_aftershock.png"),

		// Classic theme: Fire Zone upgrades.
		textures_path("classic/ui/abilities/upgrades/fire_zone_slow_burn.png"),
		textures_path("classic/ui/abilities/upgrades/fire_zone_rekindle.png"),
		textures_path("classic/ui/abilities/upgrades/fire_zone_wildfire.png"),

		// Food theme: Structure exteriors.
		textures_path("food/structures/structure_01.png"),
		textures_path("food/structures/structure_02.png"),
		textures_path("food/structures/structure_03.png"),

		// Food theme: Burger Boss body frames.
		textures_path("food/boss/body/frame_01.png"),
		textures_path("food/boss/body/frame_02.png"),
		textures_path("food/boss/body/frame_03.png"),
		textures_path("food/boss/body/frame_04.png"),

		// Food theme: Boss cannon attachments.
		textures_path("food/boss/tubes/tube_01.png"),
		textures_path("food/boss/tubes/tube_02.png"),
		textures_path("food/boss/tubes/tube_03.png"),
		textures_path("food/boss/tubes/tube_04.png"),
		textures_path("food/boss/tubes/tube_05.png"),

		// Food theme: Boss transition frames.
		textures_path("food/boss/body/between_01_02.png"),
		textures_path("food/boss/body/between_02_03.png"),
		textures_path("food/boss/body/between_03_04.png"),
		textures_path("food/boss/body/between_04_01.png"),

		// Classic theme: Boss cannon attachment.
		textures_path("classic/boss/tubes/tube.png"),

		// Common: Machine Gun animation and pickup.
		textures_path("common/weapons/machine_gun/idle.png"),
		textures_path("common/weapons/machine_gun/fire_03.png"),
		textures_path("common/weapons/machine_gun/fire_02.png"),
		textures_path("common/weapons/machine_gun/fire_01.png"),
		textures_path("common/weapons/machine_gun/recover.png"),
		textures_path("common/weapons/machine_gun/pickup.png"),

		// Common: Shotgun animation and pickup.
		textures_path("common/weapons/shotgun/idle.png"),
		textures_path("common/weapons/shotgun/fire_03.png"),
		textures_path("common/weapons/shotgun/fire_02.png"),
		textures_path("common/weapons/shotgun/fire_01.png"),
		textures_path("common/weapons/shotgun/recover.png"),
		textures_path("common/weapons/shotgun/pickup.png"),

		// Common: Sniper animation and pickup.
		textures_path("common/weapons/sniper/idle.png"),
		textures_path("common/weapons/sniper/fire_03.png"),
		textures_path("common/weapons/sniper/fire_02.png"),
		textures_path("common/weapons/sniper/fire_01.png"),
		textures_path("common/weapons/sniper/recover.png"),
		textures_path("common/weapons/sniper/pickup.png"),

		// Common: Cannon animation and pickup.
		textures_path("common/weapons/cannon/idle.png"),
		textures_path("common/weapons/cannon/fire_03.png"),
		textures_path("common/weapons/cannon/fire_02.png"),
		textures_path("common/weapons/cannon/fire_01.png"),
		textures_path("common/weapons/cannon/recover.png"),
		textures_path("common/weapons/cannon/pickup.png"),

		// Common: Sprayer animation and pickup.
		textures_path("common/weapons/sprayer/idle.png"),
		textures_path("common/weapons/sprayer/fire_03.png"),
		textures_path("common/weapons/sprayer/fire_02.png"),
		textures_path("common/weapons/sprayer/fire_01.png"),
		textures_path("common/weapons/sprayer/recover.png"),
		textures_path("common/weapons/sprayer/pickup.png"),

		// Classic theme: Shielder idle sprite.
		textures_path("classic/enemies/shielder/idle.png"),

		// Classic theme: Shielder walking animation.
		textures_path("classic/enemies/shielder/walk_01.png"),
		textures_path("classic/enemies/shielder/walk_02.png"),
		textures_path("classic/enemies/shielder/walk_03.png"),
		textures_path("classic/enemies/shielder/walk_04.png"),
		textures_path("classic/enemies/shielder/walk_05.png"),
		textures_path("classic/enemies/shielder/walk_06.png"),
		textures_path("classic/enemies/shielder/walk_07.png"),
		textures_path("classic/enemies/shielder/walk_08.png"),

		// Classic theme: Sprayer body animation.
		textures_path("classic/enemies/sprayer/body_idle.png"),
		textures_path("classic/enemies/sprayer/body_walk_01.png"),
		textures_path("classic/enemies/sprayer/body_walk_02.png"),
		textures_path("classic/enemies/sprayer/body_walk_03.png"),
		textures_path("classic/enemies/sprayer/body_walk_04.png"),
		textures_path("classic/enemies/sprayer/body_walk_05.png"),
		textures_path("classic/enemies/sprayer/body_walk_06.png"),
		textures_path("classic/enemies/sprayer/body_walk_07.png"),
		textures_path("classic/enemies/sprayer/body_idle.png"),

		// Classic theme: Sprayer weapon animation.
		textures_path("classic/enemies/sprayer/weapon_idle.png"),
		textures_path("classic/enemies/sprayer/weapon_fire.png"),
		textures_path("classic/enemies/sprayer/weapon_recover.png"),

		// Classic theme: Cannoneer body animation.
		textures_path("classic/enemies/cannoneer/body_idle.png"),
		textures_path("classic/enemies/cannoneer/body_walk_01.png"),
		textures_path("classic/enemies/cannoneer/body_walk_02.png"),
		textures_path("classic/enemies/cannoneer/body_walk_03.png"),
		textures_path("classic/enemies/cannoneer/body_walk_04.png"),
		textures_path("classic/enemies/cannoneer/body_walk_05.png"),
		textures_path("classic/enemies/cannoneer/body_walk_06.png"),
		textures_path("classic/enemies/cannoneer/body_walk_07.png"),
		textures_path("classic/enemies/cannoneer/body_walk_08.png"),

		// Classic theme: Cannoneer weapon animation.
		textures_path("classic/enemies/cannoneer/weapon_idle.png"),
		textures_path("classic/enemies/cannoneer/weapon_fire.png"),
		textures_path("classic/enemies/cannoneer/weapon_recover.png"),

		// Classic theme: Sniper body animation.
		textures_path("classic/enemies/sniper/body_idle.png"),
		textures_path("classic/enemies/sniper/body_walk_01.png"),
		textures_path("classic/enemies/sniper/body_walk_02.png"),
		textures_path("classic/enemies/sniper/body_walk_03.png"),
		textures_path("classic/enemies/sniper/body_walk_04.png"),
		textures_path("classic/enemies/sniper/body_walk_05.png"),
		textures_path("classic/enemies/sniper/body_walk_06.png"),
		textures_path("classic/enemies/sniper/body_walk_07.png"),
		textures_path("classic/enemies/sniper/body_walk_08.png"),

		// Classic theme: Sniper weapon animation.
		textures_path("classic/enemies/sniper/weapon_idle.png"),
		textures_path("classic/enemies/sniper/weapon_fire.png"),
		textures_path("classic/enemies/sniper/weapon_recover.png"),

		// Food theme: Croissant Shielder walking animation.
		textures_path("food/enemies/shielder/walk_01.png"),
		textures_path("food/enemies/shielder/walk_02.png"),
		textures_path("food/enemies/shielder/walk_03.png"),
		textures_path("food/enemies/shielder/walk_04.png"),
		textures_path("food/enemies/shielder/walk_05.png"),
		textures_path("food/enemies/shielder/walk_06.png"),
		textures_path("food/enemies/shielder/walk_07.png"),
		textures_path("food/enemies/shielder/walk_08.png"),
		textures_path("food/enemies/shielder/walk_09.png"),
		textures_path("food/enemies/shielder/walk_10.png"),

		// Food theme: Croissant Shielder dash animation.
		textures_path("food/enemies/shielder/dash_01_windup.png"),
		textures_path("food/enemies/shielder/dash_02_press.png"),
		textures_path("food/enemies/shielder/dash_03_launch.png"),
		textures_path("food/enemies/shielder/dash_04_travel.png"),
		textures_path("food/enemies/shielder/dash_05_burst.png"),
		textures_path("food/enemies/shielder/dash_06_recover.png"),

		// Food theme: Sushi Sniper body animation.
		textures_path("food/enemies/sniper/body_idle.png"),
		textures_path("food/enemies/sniper/body_idle.png"),
		textures_path("food/enemies/sniper/body_walk_02.png"),
		textures_path("food/enemies/sniper/body_walk_03.png"),
		textures_path("food/enemies/sniper/body_walk_04.png"),
		textures_path("food/enemies/sniper/body_walk_05.png"),
		textures_path("food/enemies/sniper/body_walk_06.png"),
		textures_path("food/enemies/sniper/body_walk_07.png"),
		textures_path("food/enemies/sniper/body_walk_08.png"),
		textures_path("food/enemies/sniper/body_walk_09.png"),
		textures_path("food/enemies/sniper/body_walk_10.png"),
		textures_path("food/enemies/sniper/body_walk_11.png"),
		textures_path("food/enemies/sniper/body_walk_12.png"),
		textures_path("food/enemies/sniper/body_walk_13.png"),

		// Food theme: Sushi Sniper weapon arm.
		textures_path("food/enemies/sniper/arm_idle.png"),
		textures_path("food/enemies/sniper/arm_fire.png"),
		textures_path("food/enemies/sniper/arm_recover.png"),

		// Food theme: Fry Cannoneer idle and rolling animation.
		textures_path("food/enemies/cannoneer/idle.png"),
		textures_path("food/enemies/cannoneer/roll_01.png"),
		textures_path("food/enemies/cannoneer/roll_02.png"),
		textures_path("food/enemies/cannoneer/roll_03.png"),
		textures_path("food/enemies/cannoneer/roll_04.png"),
		textures_path("food/enemies/cannoneer/roll_05.png"),
		textures_path("food/enemies/cannoneer/roll_06.png"),
		textures_path("food/enemies/cannoneer/roll_07.png"),
		textures_path("food/enemies/cannoneer/roll_08.png"),
		textures_path("food/enemies/cannoneer/roll_09.png"),
		textures_path("food/enemies/cannoneer/roll_10.png"),
		textures_path("food/enemies/cannoneer/roll_11.png"),
		textures_path("food/enemies/cannoneer/roll_12.png"),
		textures_path("food/enemies/cannoneer/roll_13.png"),
		textures_path("food/enemies/cannoneer/roll_14.png"),
		textures_path("food/enemies/cannoneer/roll_15.png"),
		textures_path("food/enemies/cannoneer/roll_16.png"),

		// Food theme: Cannoneer head firing animation.
		textures_path("food/enemies/cannoneer/fire_head_01.png"),
		textures_path("food/enemies/cannoneer/fire_head_02.png"),
		textures_path("food/enemies/cannoneer/fire_head_03.png"),
		textures_path("food/enemies/cannoneer/fire_head_04.png"),
		textures_path("food/enemies/cannoneer/fire_head_05.png"),
		textures_path("food/enemies/cannoneer/idle.png"),

		// Food theme: Cannoneer bottom firing animation.
		textures_path("food/enemies/cannoneer/fire_bottom_01.png"),
		textures_path("food/enemies/cannoneer/fire_bottom_02.png"),
		textures_path("food/enemies/cannoneer/fire_bottom_03.png"),
		textures_path("food/enemies/cannoneer/fire_bottom_04.png"),
		textures_path("food/enemies/cannoneer/fire_bottom_05.png"),
		textures_path("food/enemies/cannoneer/idle.png"),

		// Food theme: Donut Sprayer body animation.
		textures_path("food/enemies/sprayer/body_idle.png"),
		textures_path("food/enemies/sprayer/body_idle.png"),
		textures_path("food/enemies/sprayer/body_walk_02.png"),
		textures_path("food/enemies/sprayer/body_walk_03.png"),
		textures_path("food/enemies/sprayer/body_walk_04.png"),
		textures_path("food/enemies/sprayer/body_walk_05.png"),
		textures_path("food/enemies/sprayer/body_walk_06.png"),
		textures_path("food/enemies/sprayer/body_walk_07.png"),
		textures_path("food/enemies/sprayer/body_walk_08.png"),
		textures_path("food/enemies/sprayer/body_walk_09.png"),
		textures_path("food/enemies/sprayer/body_walk_10.png"),
		textures_path("food/enemies/sprayer/body_walk_11.png"),
		textures_path("food/enemies/sprayer/body_walk_12.png"),
		textures_path("food/enemies/sprayer/body_walk_13.png"),

		// Food theme: Donut Sprayer fork animation.
		textures_path("food/enemies/sprayer/fork_idle.png"),
		textures_path("food/enemies/sprayer/fork_fire_01.png"),
		textures_path("food/enemies/sprayer/fork_fire_02.png"),
		textures_path("food/enemies/sprayer/fork_fire_03.png"),
		textures_path("food/enemies/sprayer/fork_fire_04.png"),
		textures_path("food/enemies/sprayer/fork_fire_05.png"),
		textures_path("food/enemies/sprayer/fork_idle.png"),

		// Food theme: Boss sauce pillars.
		textures_path("food/boss/pillars/pillar_ketchup.png"),
		textures_path("food/boss/pillars/pillar_mustard.png"),
		textures_path("food/boss/pillars/pillar_mayo.png"),
		textures_path("food/boss/pillars/pillar_bbq.png"),

		// Classic theme: Boss body animation.
		textures_path("classic/boss/body/base_01.png"),
		textures_path("classic/boss/body/base_02.png"),
		textures_path("classic/boss/body/base_03.png"),
		textures_path("classic/boss/body/base_04.png"),

		// Common: Gun pickup sprite.
		textures_path("common/weapons/gun/pickup.png"),

		// Food theme: Structure entrances.
		textures_path("food/entrances/entrance_ketchup.png"),
		textures_path("food/entrances/entrance_cheese.png"),

		// Food theme: Upgrade rewards.
		textures_path("food/drops/drop_biscuit.png"),
		textures_path("food/drops/drop_sushi.png"),

		// Food theme: Base ability icons.
		textures_path("food/ui/abilities/shield.png"),
		textures_path("food/ui/abilities/rage.png"),
		textures_path("food/ui/abilities/big_bullet.png"),
		textures_path("food/ui/abilities/shockwave.png"),
		textures_path("food/ui/abilities/fire_zone.png"),

		// Food theme: Shield upgrade icons.
		textures_path("food/ui/abilities/upgrades/shield_power.png"),
		textures_path("food/ui/abilities/upgrades/shield_reflection.png"),
		textures_path("food/ui/abilities/upgrades/shield_recovery.png"),

		// Food theme: Rage upgrade icons.
		textures_path("food/ui/abilities/upgrades/rage_endless.png"),
		textures_path("food/ui/abilities/upgrades/rage_frenzy.png"),
		textures_path("food/ui/abilities/upgrades/rage_last_stand.png"),

		// Food theme: Big Bullet upgrade icons.
		textures_path("food/ui/abilities/upgrades/big_bullet_heavy.png"),
		textures_path("food/ui/abilities/upgrades/big_bullet_magazine.png"),
		textures_path("food/ui/abilities/upgrades/big_bullet_double_shot.png"),

		// Food theme: Shockwave upgrade icons.
		textures_path("food/ui/abilities/upgrades/shockwave_bullet_clear.png"),
		textures_path("food/ui/abilities/upgrades/shockwave_epicenter.png"),
		textures_path("food/ui/abilities/upgrades/shockwave_aftershock.png"),

		// Food theme: Fire Zone upgrade icons.
		textures_path("food/ui/abilities/upgrades/fire_zone_slow_burn.png"),
		textures_path("food/ui/abilities/upgrades/fire_zone_rekindle.png"),
		textures_path("food/ui/abilities/upgrades/fire_zone_wildfire.png"),
	};

	std::array<GLuint, effect_count> effects{};

	// Cached shader uniform and attribute locations.
	struct ShaderLocations
	{
		GLint transform = -1;
		GLint projection = -1;
		GLint color = -1;
		GLint fcolor = -1;
		GLint sampler0 = -1;
		GLint uv_repeat = -1;
		GLint sprite_opacity = -1;

		// Ability and particle effects.
		GLint fade = -1;
		GLint ring_radius = -1;
		GLint ring_thickness = -1;
		GLint ring_color = -1;
		GLint opacity = -1;
		GLint particle_color = -1;
		GLint edge_softness = -1;

		// Screen effects.
		GLint time = -1;
		GLint darken_screen_factor = -1;

		// Vertex attributes.
		GLint in_position = -1;
		GLint in_texcoord = -1;
		GLint in_color = -1;
	};

	// Store locations separately for each shader program.
	std::array<ShaderLocations, effect_count> shader_locations{};
	// Make sure these paths remain in sync with the associated enumerators.
	const std::array<std::string, effect_count> effect_paths = {
		shader_path("coloured"),
		shader_path("circle"),
		shader_path("ring"),
		shader_path("particle"),
		shader_path("textured"),
		shader_path("screen"),
		shader_path("fire") };

	// GPU geometry buffers.
	std::array<GLuint, geometry_count> vertex_buffers{};
	std::array<GLuint, geometry_count> index_buffers{};

	// Cached index counts for static geometry.
	std::array<GLsizei, geometry_count> geometry_index_counts{};

public:
	// Initialize the window
	bool init(GLFWwindow* window);

	// Upload geometry without copying vertex or index data.
	template <class T>
	void bindVBOandIBO(GEOMETRY_BUFFER_ID gid,
		const std::vector<T>& vertices,
		const std::vector<uint16_t>& indices);

	bool initializeGlTextures();

	bool initializeGlEffects();

	//void initializeGlMeshes();
	//Mesh& getMesh(GEOMETRY_BUFFER_ID id) { return meshes[(int)id]; }

	void initializeGlGeometryBuffers();
	// Initialize the screen texture used as intermediate render target
	// The draw loop first renders to this texture, then it is used for the wind
	// shader
	bool initScreenTexture();

	// Destroy resources associated to one or all entities created by the system
	~RenderSystem();

	// Draw all entities
	void draw(float elapsed_ms);

	// Receive the current score from WorldSystem each frame.
	void setScore(unsigned int score) { current_score = score; }

	void setCameraPosition(vec2 position) { camera_position = position; }
	vec2 getCameraPosition() const { return camera_position; }
	// Display shortcuts and Settings buttons use the same saved preferences.
	void toggleFPSCounter() {
		show_fps_counter = !show_fps_counter;
		game_settings().show_fps = show_fps_counter;
		game_settings().save();
	}

	void toggleVsync() {
		setVsync(!vsync_enabled);
		game_settings().vsync = vsync_enabled;
		game_settings().save();
	}

	void toggleFullscreen();

	// Expose the current display state for the Settings UI.
	bool isVsyncEnabled() const { return vsync_enabled; }
	bool isFullscreen() const { return fullscreen; }
	bool isFPSVisible() const { return show_fps_counter; }

	mat3 createProjectionMatrix();

private:
	// Upload an individual texture with its filtering settings.
	bool uploadTexture(uint i, bool use_mipmaps);

	bool vsync_enabled = true;
	bool fullscreen = false;
	int offscreen_w = window_width_px, offscreen_h = window_height_px;
	void setVsync(bool enabled);

	// Internal drawing functions for each entity type
	void drawTexturedMesh(Entity entity, const mat3& projection);
	void drawMap(const mat3& projection, bool minimap = false);
	void drawUICircle(vec2 position, float diameter, vec3 color, const mat3& projection);

	// TODO: placeholder for now for health display, later will be replaced by a handdrawn UI.
	// Draw a solid rectangle without creating another ECS entity.
	// This will be used for UI elements and simple number displays.
	void drawUIRectangle(vec2 position, vec2 size, vec3 color,
		const mat3& projection, float angle = 0.f);

	// Draw a sprite with optional tint, repetition and rotation.
	void drawUISprite(TEXTURE_ASSET_ID texture, vec2 position,
		vec2 size, const mat3& projection,
		vec3 tint = vec3(1.f),
		vec2 uv_repeat = vec2(1.f),
		float angle = 0.f,
		float opacity = 1.f);

	// Draw the Burger Boss's animated tube attachments.
	void drawFoodBossTubes(Entity entity, vec2 draw_scale,
		const mat3& projection, bool foreground);

	// Draw pixel-font UI text with adjustable size and colour.
	void drawMenuLabel(const std::string& text, vec2 center,
		const mat3& projection, float pixel_size = 4.f,
		vec3 text_color = { 1.f, 1.f, 1.f });

	// Draw the frame to the screen
	void drawToScreen();

	// Display an entity's current and maximum HP using simple digits.
	void drawHealthNumbers(Entity entity, vec2 top_center, float scale,
		const mat3& projection);

	// Reuse the same 7-segment digits for HP and the FPS counter.
	void drawSevenSegmentText(const std::string& text,
		vec2 top_center, float scale, const mat3& projection);

	// Draw the practice arena
	void drawTutorialArena(const mat3& world_projection);

	// Draw tutorial UI
	void drawTutorialUI(const mat3& ui_projection);

	// Shared score HUD for gameplay and tutorial highlights.
	void drawScoreHUD(const mat3& projection, bool highlight = false);

	// Draw HP numbers, backgrounds, and bars above the given (visible) enemies.
	void drawEnemyHealth(const std::vector<Entity>& enemies, const mat3& projection);

	// Window handle
	GLFWwindow* window = nullptr;

	// Shared vertex array object.
	GLuint vao = 0;

	// Track OpenGL initialization for safe resource cleanup.
	bool gl_initialized = false;

	// Screen texture handles
	GLuint frame_buffer = 0;
	GLuint off_screen_render_buffer_color = 0;
	GLuint off_screen_render_buffer_depth = 0;
	vec2 camera_position = { window_width_px / 2.f, window_height_px / 2.f };

	// Count rendered frames and update the FPS display twice per second.
	float fps_elapsed_ms = 0.f;
	int fps_frames = 0;
	int current_fps = 0;
	unsigned int current_score = 0;
	bool show_fps_counter = true;

	Entity screen_state_entity;

	// Per-frame scratch data filled by draw(), kept as members to reuse memory.
	// Visible entities grouped by render layer (ordered, so iterating it draws
	// back to front), and the visible enemies (for their health bars).
	std::map<int, std::vector<Entity>> layer_buckets;
	std::vector<Entity> visible_enemies;
};

bool loadEffectFromFile(
	const std::string& vs_path, const std::string& fs_path, GLuint& out_program);
