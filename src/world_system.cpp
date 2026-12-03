// Header
#include "world_system.hpp"
#include "world_init.hpp"
#include "weapon_system.hpp"
#include "stat_upgrade_system.hpp"
#include "dialog_menu_layout.hpp"
#include "start_menu_layout.hpp"
#include "preparation_menu_layout.hpp"
#include "settings_menu_layout.hpp"
#include "ability_menu_layout.hpp"
#include "game_settings.hpp"

// stlib
#include <cassert>
#include <cmath>
#include <algorithm>
#include <array>

#include "damage_system.hpp"
#include <glm/geometric.hpp>
#include "map_generation_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "player_weapon_art.hpp"

WorldSystem::WorldSystem()
	: points(0) {
}

WorldSystem::~WorldSystem() {
	// Clear remaining game entities.
	registry.clear_all_components();

	// Destroy the window and release GLFW resources.
	if (window != nullptr) {
		glfwDestroyWindow(window);
		window = nullptr;
	}

	glfwTerminate();
}

// Debugging
namespace {
	void glfw_err_cb(int error, const char* desc) {
		fprintf(stderr, "%d: %s", error, desc);
	}

	// Unlock only the completed room's exits and the next structure's entrance.
	// Ability rewards call this after selection so their choice stays mandatory.
	void unlock_structure_progress(AreaType completed_area)
	{
		if (completed_area == AreaType::Overworld)
			return;

		const AreaType next_area =
			completed_area == AreaType::Structure1 ? AreaType::Structure2 :
			completed_area == AreaType::Structure2 ? AreaType::Structure3 :
			AreaType::Overworld;

		for (Teleporter& teleporter : registry.teleporters.components) {
			const bool completed_exit =
				teleporter.destination_area == AreaType::Overworld &&
				teleporter.source_area == completed_area;

			const bool next_entrance =
				next_area != AreaType::Overworld &&
				teleporter.destination_area == next_area;

			if (completed_exit || next_entrance)
				teleporter.enabled = true;
		}
	}

	// Enemies this close to where the player comes out of a structure are removed, so the player doesn't
	// return into a crowd.
	constexpr float structure_exit_clear_radius = 500.f;

	// Run when the player leaves a structure through `exit`: removes the enemies within
	// structure_exit_clear_radius of the structure's entrance (where the player reappears), and makes every
	// other enemy forget the player, since all of them were set to "aware" while the player was away (see
	// AISystem).
	void clear_enemies_outside_structure_and_reset_vision(const Teleporter& exit)
	{
		const float radius_squared = structure_exit_clear_radius * structure_exit_clear_radius;
		for (int i = (int)registry.enemies.entities.size() - 1; i >= 0; --i) {
			const Entity enemy = registry.enemies.entities[i];
			if (registry.motions.has(enemy)) {
				const vec2 offset = registry.motions.get(enemy).position - exit.destination;
				if (glm::dot(offset, offset) <= radius_squared) {
					registry.remove_all_components_of(enemy);
					continue;
				}
			}
			Enemy& enemy_component = registry.enemies.components[i];
			enemy_component.has_player_vision_ms = 0.f;
			enemy_component.was_aware_of_player = false;
			enemy_component.alert_icon = AlertIcon::None;
			enemy_component.alert_icon_ms = 0.f;
		}
	}
}

// World initialization
// Note, this has a lot of OpenGL specific things, could be moved to the renderer
GLFWwindow* WorldSystem::create_window() {
	///////////////////////////////////////
	// Initialize GLFW
	glfwSetErrorCallback(glfw_err_cb);
	if (!glfwInit()) {
		fprintf(stderr, "Failed to initialize GLFW");
		return nullptr;
	}

	//-------------------------------------------------------------------------
	// If you are on Linux or Windows, you can change these 2 numbers to 4 and 3 and
	// enable the glDebugMessageCallback to have OpenGL catch your mistakes for you.
	// GLFW / OGL Initialization
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
#if __APPLE__
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
	glfwWindowHint(GLFW_RESIZABLE, 0);

	// Create the main window (for rendering, keyboard, and mouse input)
	window = glfwCreateWindow(window_width_px, window_height_px, "Robot Planet", nullptr, nullptr);
	if (window == nullptr) {
		fprintf(stderr, "Failed to glfwCreateWindow");
		return nullptr;
	}

	// Setting callbacks to member functions (that's why the redirect is needed)
	// Input is handled using GLFW, for more info see
	// http://www.glfw.org/docs/latest/input_guide.html
	glfwSetWindowUserPointer(window, this);
	auto key_redirect = [](GLFWwindow* wnd, int _0, int _1, int _2, int _3) { ((WorldSystem*)glfwGetWindowUserPointer(wnd))->on_key(_0, _1, _2, _3); };
	glfwSetKeyCallback(window, key_redirect);

	// Send mouse button clicks to WorldSystem so the player can select upgrades.
	auto mouse_redirect = [](GLFWwindow* wnd, int button, int action, int mods) {
		((WorldSystem*)glfwGetWindowUserPointer(wnd))->on_mouse_button(button, action, mods);
		};
	glfwSetMouseButtonCallback(window, mouse_redirect);

	// background_music = Mix_LoadMUS(audio_path("music.wav").c_str()); TODO background music disabled for now
	// background_music == nullptr ||  TODO background music disabled for now

	return window;
}

void WorldSystem::init(RenderSystem* renderer_arg) {
	renderer = renderer_arg;
	//Mix_PlayMusic(background_music, -1);

	// Set all states to default
	restart_game();
}

bool WorldSystem::is_player_dying() const {
	return registry.deathTimers.has(player_robot) ||
		(registry.healths.has(player_robot) &&
			registry.healths.get(player_robot).current_hp <= 0.f);
}

bool WorldSystem::update_player_death(float elapsed_ms) {
	// Keep the completed death screen open until the player chooses an action.
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu ==
		MenuState::GameOver)
		return true;

	if (!is_player_dying())
		return false;

	// A death ends any unfinished ability reward selection.
	if (registry.players.has(player_robot)) {
		Player& player = registry.players.get(player_robot);
		player.pending_ability_pick = false;
		player.pending_ability_upgrade = false;
	}

	// Death pauses ability updates, and the tutorial can revive this same player.
	// Clear the queued shot now so it cannot fire after a retry.
	if (registry.bigBulletAbilities.has(player_robot)) {
		BigBulletAbility& big_bullet = registry.bigBulletAbilities.get(player_robot);
		big_bullet.second_shot_pending = false;
		big_bullet.second_shot_just_queued = false;
		big_bullet.second_shot_remaining_ms = 0.f;
	}
	if (registry.shockwaveAbilities.has(player_robot))
		registry.shockwaveAbilities.get(player_robot).aftershocks_remaining = 0;

	constexpr float death_duration_ms = 1500.f;
	ScreenState& screen = registry.screenStates.components[0];

	// A pickup may have opened a menu just before the killing hit.
	// Death takes priority.
	screen.active_menu = MenuState::None;
	screen.menu_before_restart = MenuState::None;
	screen.choosing_starting_loadout = false;
	screen.preview_ability = AbilityChoice::None;
	screen.ability_choices.fill(AbilityChoice::None);
	screen.stat_choices.fill(StatUpgradeType::COUNT);

	if (!registry.deathTimers.has(player_robot)) {
		if (screen.tutorial_stage == TutorialStage::Inactive) {
			for (Entity enemy : registry.enemies.entities) {

				if (registry.enemies.get(enemy).type ==
					EnemyType::BossPillar)
					continue;

				if (registry.healths.has(enemy) &&
					registry.healths.get(enemy).current_hp <= 0.f) {

					++points;
				}
			}
		}

		AbilitySystem::clear_fire_zones();
		registry.deathTimers.emplace(
			player_robot, DeathTimer{ death_duration_ms });

		// Stop the running and firing animations when death begins.
		Player& player = registry.players.get(player_robot);
		player.pending_stat_upgrades = 0;
		player.blaster_fire_timer_ms = 0.f;
		player_run_timer_ms = 0.f;
		player_run_frame = 0;
		wait_for_left_mouse_release = true;

		if (registry.renderRequests.has(player_robot))
			registry.renderRequests.get(player_robot).used_texture =
			TEXTURE_ASSET_ID::PLAYER;

		// Keep the equipped weapon visible during the death sequence.
		if (registry.renderRequests.has(player.blaster_sprite)) {

			// Preserve the currently equipped weapon during the death animation.
			const Weapon* active_weapon =
				weapon_system.getActiveWeapon(player_robot);

			const WeaponType weapon_type =
				active_weapon ? active_weapon->type : WeaponType::Gun;

			registry.renderRequests.get(player.blaster_sprite).used_texture =
				player_weapon_art::frame(weapon_type, 0.f);
		}
	}

	// Clear the last movement command as well as any remaining push.
	if (registry.motions.has(player_robot))
		registry.motions.get(player_robot).velocity = { 0.f, 0.f };

	if (registry.knockbacks.has(player_robot))
		registry.knockbacks.get(player_robot).velocity = { 0.f, 0.f };

	DeathTimer& timer = registry.deathTimers.get(player_robot);
	timer.counter_ms = std::max(0.f, timer.counter_ms - elapsed_ms);

	screen.darken_screen_factor =
		1.f - timer.counter_ms / death_duration_ms;

	update_hit_flashes(elapsed_ms);

	if (timer.counter_ms <= 0.f) {
		if (screen.tutorial_stage == TutorialStage::Stage3) {
			points = 0;
			registry.deathTimers.remove(player_robot);
			registry.healths.get(player_robot).current_hp = 1.f;
			screen.darken_screen_factor = 0.f;
			screen.active_menu = MenuState::TutorialStage3Retry;
			wait_for_left_mouse_release = true;
		}

		else if (screen.tutorial_stage == TutorialStage::Stage4) {
			restart_game();

			tutorial_system.startStage4(
				registry.screenStates.components[0],
				player_robot,
				*renderer
			);

			wait_for_left_mouse_release = true;
		}

		// Retry weapon practice after player death
		else if (screen.tutorial_stage == TutorialStage::WeaponPractice) {

			registry.deathTimers.remove(player_robot);

			screen.darken_screen_factor = 0.f;

			tutorial_system.startWeaponPractice(
				screen,
				player_robot,
				*renderer
			);

			wait_for_left_mouse_release = true;
		}

		// Restart Stage 5 after player death
		else if (screen.tutorial_stage == TutorialStage::Stage5) {
			restart_game();

			tutorial_system.startStage5(
				registry.screenStates.components[0],
				player_robot,
				*renderer
			);

			wait_for_left_mouse_release = true;
		}

		// Restart Stage 6 after player death
		else if (screen.tutorial_stage == TutorialStage::Stage6) {
			restart_game();

			tutorial_system.startStage6(
				registry.screenStates.components[0],
				player_robot,
				*renderer
			);

			wait_for_left_mouse_release = true;
		}
		else {
			screen.darken_screen_factor = 0.f;
			screen.active_menu = MenuState::GameOver;
			wait_for_left_mouse_release = true;
		}
	}

	return true;
}

// Update our game world
bool WorldSystem::step(float elapsed_ms_since_last_update) {
	if (!registry.screenStates.components.empty()) {
		ScreenState& win_screen = registry.screenStates.components[0];

		// Fade to dark with the world frozen, then show the Game Ended menu.
		if (win_fade_ms >= 0.f) {
			constexpr float win_fade_duration_ms = 1500.f;
			win_fade_ms = std::max(0.f, win_fade_ms - elapsed_ms_since_last_update);
			win_screen.darken_screen_factor = 1.f - win_fade_ms / win_fade_duration_ms;

			if (win_fade_ms <= 0.f) {
				win_fade_ms = -1.f;
				win_screen.darken_screen_factor = 0.f;
				win_screen.active_menu = MenuState::GameEnded;
				wait_for_left_mouse_release = true;
			}
			return true;
		}

		if (win_screen.active_menu == MenuState::GameEnded ||
			win_screen.active_menu == MenuState::GameOver)
			return true;
	}

	if (update_player_death(elapsed_ms_since_last_update))
		return true;

	const std::string title = "Robot Planet | Score: " + std::to_string(points);
	glfwSetWindowTitle(window, title.c_str());

	// Advance tutorial flow and pause the world while its completion screen is shown.
	ScreenState& tutorial_screen = registry.screenStates.components[0];
	const TutorialUpdateResult tutorial_result = tutorial_system.step(
		tutorial_screen,
		player_robot,
		*renderer,
		elapsed_ms_since_last_update
	);
	if (tutorial_result == TutorialUpdateResult::Finished) {
		restart_game();
		registry.screenStates.components[0].active_menu = MenuState::Preparation;
		wait_for_left_mouse_release = true;
		return true;
	}
	if (tutorial_result == TutorialUpdateResult::CompletionInProgress)
		return true;

	// Pause Stage 3 during HP explanations
	if (tutorial_screen.tutorial_stage == TutorialStage::Stage3 &&
		(tutorial_screen.tutorial_task == TutorialTask::Stage3InspectHP ||
			tutorial_screen.tutorial_task == TutorialTask::Stage3InspectScore ||
			tutorial_screen.tutorial_task == TutorialTask::Stage3ContactHit ||
			tutorial_screen.tutorial_task == TutorialTask::Stage3BulletHit))
		return true;

	// Clear ability effects before pausing Stage 4
	if (tutorial_screen.tutorial_stage == TutorialStage::Stage4 &&
		(tutorial_screen.tutorial_task == TutorialTask::InspectCooldown ||
			tutorial_screen.tutorial_task == TutorialTask::CooldownStarted ||
			tutorial_screen.tutorial_task == TutorialTask::CooldownReady)) {

		// Remove leftover bullets
		while (!registry.projectiles.entities.empty())
			registry.remove_all_components_of(
				registry.projectiles.entities.back());

		// Remove leftover shockwaves
		while (!registry.shockwaves.entities.empty())
			registry.remove_all_components_of(
				registry.shockwaves.entities.back());

		return true;
	}

	// Pause gameplay during Stage 5 XP instructions
	if (tutorial_screen.tutorial_stage == TutorialStage::Stage5 &&
		(tutorial_screen.tutorial_task == TutorialTask::Stage5InspectXP ||
			tutorial_screen.tutorial_task == TutorialTask::Stage5FirstKill ||
			tutorial_screen.tutorial_task == TutorialTask::Stage5XPFull ||
			tutorial_screen.tutorial_task == TutorialTask::Stage5Review ||
			tutorial_screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ||
			tutorial_screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP)) {
		// Remove bullets before freezing Stage 5 gameplay
		while (!registry.projectiles.entities.empty())
			registry.remove_all_components_of(
				registry.projectiles.entities.back());
		return true;
	}

	// Gameplay timers pause with the rest of the world while menus are open.
	// enemy_spawner.step(elapsed_ms_since_last_update);

	// Disable normal enemy spawning during tutorial.
	if (registry.screenStates.components[0].tutorial_stage ==
		TutorialStage::Inactive) {

		if (registry.areaStates.has(player_robot) &&
			registry.areaStates.get(player_robot).current == AreaType::Overworld) {
			enemy_spawner.step();
		}

		structure_enemy_spawner.step(elapsed_ms_since_last_update);

		if (structure_enemy_spawner.consumeCompletion()) {
			const AreaType completed_area =
				registry.areaStates.get(player_robot).current;

			enemy_spawner.updateStructureCompletion((int)completed_area);

			// Completing structure 1 or 2 raises the level cap by 5 each.
			if (completed_area == AreaType::Structure1 ||
				completed_area == AreaType::Structure2)
				registry.players.get(player_robot).level_cap += 5;

			if (completed_area == AreaType::Structure3)
			{
				win_fade_ms = 1500.f;   // same duration as the death fade
				return true;
			}

			// Structure 1 grants the base ability. Structure 2 grants its upgrade.
			// Keep M3's stat reward when no supported ability choice is available.
			const bool grants_base_ability =
				completed_area == AreaType::Structure1 &&
				ability_system.get_ability(player_robot) == nullptr;

			const bool grants_ability_upgrade =
				completed_area == AreaType::Structure2 &&
				!ability_system.get_available_upgrades(player_robot).empty();

			const bool ability_reward =
				grants_base_ability || grants_ability_upgrade;

			// Place the reward beside an exit belonging to the completed room.
			vec2 reward_position =
				registry.motions.get(player_robot).position;

			for (Entity exit : registry.teleporters.entities) {
				const Teleporter& teleporter =
					registry.teleporters.get(exit);

				if (teleporter.destination_area == AreaType::Overworld &&
					teleporter.source_area == completed_area &&
					registry.motions.has(exit)) {
					reward_position =
						registry.motions.get(exit).position -
						vec2(0.f, map_generation::tile_size);
					break;
				}
			}

			createUpgradeDrop(
				reward_position,
				ability_reward
				? UpgradeDropType::Ability
				: UpgradeDropType::Stat
			);

			// Ability rewards unlock progression when their choice is confirmed.
			// Other rewards unlock progression as soon as the room is cleared.
			if (!ability_reward)
				unlock_structure_progress(completed_area);
		}
	}

	std::vector<Entity> boss_pillars_to_remove;
	// Credit each defeated enemy once, before an active Rage can expire.
	for (int i = (int)registry.healths.entities.size() - 1; i >= 0; --i) {
		Entity entity = registry.healths.entities[i];

		if (registry.healths.get(entity).current_hp > 0.f)
			continue;

		// Player death is handled at the beginning of the world update.
		if (registry.enemies.has(entity)) {
			if (registry.enemies.get(entity).type == EnemyType::BossPillar) {
				registry.remove_all_components_of(entity);
				continue;
			}
			if (registry.bossBehaviours.has(entity)) {
				for (const auto& pillar : registry.bossBehaviours.get(entity).pillars)
					if (pillar)
						boss_pillars_to_remove.push_back(*pillar);
			}

			ScreenState& tutorial_screen =
				registry.screenStates.components[0];

			// Stage 1 shooting practice ends when its enemy dies.
			if (tutorial_screen.tutorial_stage == TutorialStage::Stage1 &&
				tutorial_screen.tutorial_task == TutorialTask::Shoot) {

				tutorial_system.onTutorialEnemyKilled(tutorial_screen);
				registry.remove_all_components_of(entity);
				continue;
			}

			// Count weapon practice kills without granting XP or score
			if (tutorial_screen.tutorial_stage == TutorialStage::WeaponPractice) {

				tutorial_screen.tutorial_weapon_kills++;

				registry.remove_all_components_of(entity);

				continue;
			}

			// Training enemies do not grant normal XP.
			if (tutorial_screen.tutorial_stage == TutorialStage::Stage2 ||
				tutorial_screen.tutorial_stage == TutorialStage::Stage4 ||
				tutorial_screen.tutorial_stage == TutorialStage::EnemyBehavior ||
				tutorial_screen.tutorial_stage == TutorialStage::Stage6) {

				if (tutorial_screen.tutorial_stage == TutorialStage::Stage4) {
					tutorial_screen.tutorial_stage4_kills++;
					ability_system.on_enemy_killed(player_robot);
				}
				else if (tutorial_screen.tutorial_stage == TutorialStage::Stage2) {
					tutorial_system.onTutorialEnemyKilled(tutorial_screen);
				}

				// Apply ability kill effects during Structure 2 practice
				else if (tutorial_screen.tutorial_stage == TutorialStage::Stage6 &&
					tutorial_screen.tutorial_task == TutorialTask::Stage6AbilityCombat) {
					ability_system.on_enemy_killed(player_robot);
				}

				registry.remove_all_components_of(entity);
				continue;
			}

			points++;

			// Count combat kills while using the normal XP system
			if (tutorial_screen.tutorial_stage == TutorialStage::Stage3) {
				tutorial_screen.tutorial_kills++;

				const std::string title =
					"Robot Planet | Score: " + std::to_string(points);

				glfwSetWindowTitle(window, title.c_str());
			}

			// Give the player this enemy's XP reward.
			if (registry.players.has(player_robot)) {
				Player& player = registry.players.get(player_robot);
				const Enemy& enemy = registry.enemies.get(entity);

				// XP stops increasing at the level cap, or once every stat is
				// maxed (a level-up would have nothing to upgrade).
				const bool can_gain_xp =
					player.level < player.level_cap &&
					!stat_upgrade_system.allMaxed(player_robot);
				if (can_gain_xp)
					player.current_xp += enemy.xp_reward;

				// Pause Stage 5 after the first kill or when XP is full.
				if (tutorial_screen.tutorial_stage == TutorialStage::Stage5 &&
					tutorial_screen.tutorial_task == TutorialTask::Stage5EarnXP) {

					if (player.current_xp >= player.xp_to_next_level)
						tutorial_screen.tutorial_task = TutorialTask::Stage5XPFull;
					else if (player.current_xp == enemy.xp_reward)
						tutorial_screen.tutorial_task = TutorialTask::Stage5FirstKill;
				}

				// Keep leftover XP when earning a level.
				while (player.current_xp >= player.xp_to_next_level &&
					player.level < player.level_cap &&
					!(tutorial_screen.tutorial_stage == TutorialStage::Stage5 &&
						(tutorial_screen.tutorial_task == TutorialTask::Stage5FirstKill ||
							tutorial_screen.tutorial_task == TutorialTask::Stage5XPFull))) {
					player.current_xp -= player.xp_to_next_level;
					player.level++;
					player.pending_stat_upgrades++;
					player.xp_to_next_level += 50;
					if (tutorial_screen.tutorial_stage != TutorialStage::Stage3)
						enemy_spawner.raiseDifficulty();
				}

				// Queue stat choices behind any menu already open.
				if (player.pending_stat_upgrades > 0 &&
					registry.screenStates.components[0].active_menu ==
					MenuState::None) {
					registry.screenStates.components[0].active_menu =
						MenuState::LevelUp;
				}
			}

			ability_system.on_enemy_killed(player_robot);
			registry.remove_all_components_of(entity);

			// Complete Stage 5 after clearing the second wave.
			if (tutorial_screen.tutorial_stage == TutorialStage::Stage5 &&
				tutorial_screen.tutorial_task == TutorialTask::Stage5SecondWave &&
				registry.enemies.entities.empty()) {

				// Clear remaining bullets before showing completion.
				while (!registry.projectiles.entities.empty())
					registry.remove_all_components_of(
						registry.projectiles.entities.back());

				tutorial_screen.tutorial_task = TutorialTask::Complete;
				tutorial_screen.active_menu = MenuState::TutorialStage5Complete;
			}
		}
	}

	for (Entity pillar : boss_pillars_to_remove)
		registry.remove_all_components_of(pillar);

	// Clear remaining bullets before combat level-up
	if (tutorial_screen.tutorial_stage == TutorialStage::Stage3 &&
		tutorial_screen.active_menu == MenuState::LevelUp) {

		while (!registry.projectiles.entities.empty())
			registry.remove_all_components_of(
				registry.projectiles.entities.back()
			);

		return true;
	}

	// A kill can open a menu or a Stage 5 explanation during this update.
	// Pause ability timers before processing a queued follow-up shot.
	if (tutorial_screen.active_menu != MenuState::None ||
		(tutorial_screen.tutorial_stage == TutorialStage::Stage5 &&
			(tutorial_screen.tutorial_task == TutorialTask::Stage5FirstKill ||
				tutorial_screen.tutorial_task == TutorialTask::Stage5XPFull)))
		return true;

	const vec2 mouse_world = cursor_world_position(window, *renderer);
	ability_system.step(elapsed_ms_since_last_update, mouse_world);

	// Advance the firing animation before handling this frame's shooting.
	// This timer pauses with gameplay because it runs in WorldSystem::step().
	if (registry.players.has(player_robot)) {
		Player& player = registry.players.get(player_robot);

		player.blaster_fire_timer_ms = std::max(
			0.f,
			player.blaster_fire_timer_ms - elapsed_ms_since_last_update
		);
	}

	// Read the movement keys every frame so the player can move in multiple directions at once.
	// WASD controls movement independently of where the player is aiming.
	if (registry.motions.has(player_robot) && registry.stats.has(player_robot)) {
		// Read the player's saved movement bindings every frame.
		const GameSettings& options = game_settings();

		vec2 direction = {
			float(options.pressed(window, ControlAction::Right)) -
			float(options.pressed(window, ControlAction::Left)),

			float(options.pressed(window, ControlAction::Down)) -
			float(options.pressed(window, ControlAction::Up))
		};

		// Fix jitter bug for pr comment
		// Stop movement toward the tutorial arena edges
		if (tutorial_screen.tutorial_stage == TutorialStage::Stage1 ||
			tutorial_screen.tutorial_stage == TutorialStage::Stage2 ||
			tutorial_screen.tutorial_stage == TutorialStage::Stage3 ||
			tutorial_screen.tutorial_stage == TutorialStage::Stage4 ||
			tutorial_screen.tutorial_stage == TutorialStage::Stage5 ||
			tutorial_screen.tutorial_stage == TutorialStage::WeaponPractice ||
			tutorial_screen.tutorial_stage == TutorialStage::EnemyBehavior ||
			(tutorial_screen.tutorial_stage == TutorialStage::Stage6 &&
				registry.areaStates.has(player_robot) &&
				registry.areaStates.get(player_robot).current == AreaType::Overworld)) {

			const vec2 position = registry.motions.get(player_robot).position;

			const float min_y = TutorialSystem::playerMinY(tutorial_screen);

			if ((position.x <= 65.f && direction.x < 0.f) ||
				(position.x >= window_width_px - 65.f && direction.x > 0.f))
				direction.x = 0.f;

			if ((position.y <= min_y && direction.y < 0.f) ||
				(position.y >= window_height_px - 65.f && direction.y > 0.f))
				direction.y = 0.f;
		}


		// The enemy behavior shooting task keeps the player in place, so the group is alerted by the hit
		// alone and not by the player walking up to it.
		if (tutorial_screen.tutorial_stage == TutorialStage::EnemyBehavior &&
			(tutorial_screen.tutorial_task == TutorialTask::BehaviorShoot ||
				tutorial_screen.tutorial_task == TutorialTask::BehaviorShootDone))
			direction = { 0.f, 0.f };

		// Pressing two keys won't make the player faster than moving in one direction.
		if (glm::length(direction) > 0.f)
			direction = glm::normalize(direction);

		// Use the movement speed from the shared Stats so future upgrades can change the player's speed without changing the input code.
		registry.motions.get(player_robot).velocity =
			direction * registry.stats.get(player_robot).move_speed;
	}

	// Change the player's sprite based on whether they are moving.
	if (registry.motions.has(player_robot) &&
		registry.renderRequests.has(player_robot)) {

		const Motion& player_motion = registry.motions.get(player_robot);
		RenderRequest& sprite = registry.renderRequests.get(player_robot);

		// Play the running frames forward, then backward for a smooth loop.
		static constexpr std::array<TEXTURE_ASSET_ID, 12> run_frames = {
			TEXTURE_ASSET_ID::PLAYER_RUN_01,
			TEXTURE_ASSET_ID::PLAYER_RUN_02,
			TEXTURE_ASSET_ID::PLAYER_RUN_03,
			TEXTURE_ASSET_ID::PLAYER_RUN_04,
			TEXTURE_ASSET_ID::PLAYER_RUN_05,
			TEXTURE_ASSET_ID::PLAYER_RUN_06,
			TEXTURE_ASSET_ID::PLAYER_RUN_07,
			TEXTURE_ASSET_ID::PLAYER_RUN_06,
			TEXTURE_ASSET_ID::PLAYER_RUN_05,
			TEXTURE_ASSET_ID::PLAYER_RUN_04,
			TEXTURE_ASSET_ID::PLAYER_RUN_03,
			TEXTURE_ASSET_ID::PLAYER_RUN_02
		};

		if (glm::length(player_motion.velocity) > 0.1f) {

			// Compare where the robot is moving with where it is aiming.
			// If it moves away from the cursor, it should walk backward.
			const vec2 facing_direction = {
				std::cos(player_motion.angle),
				std::sin(player_motion.angle)
			};

			const vec2 movement_direction =
				glm::normalize(player_motion.velocity);

			const bool moving_backward =
				glm::dot(movement_direction, facing_direction) < -0.35f;

			// Start from opposite ends of the animation depending on direction.
			if (sprite.used_texture == TEXTURE_ASSET_ID::PLAYER) {
				player_run_frame = moving_backward ? 6 : 0;
				player_run_timer_ms = 0.f;
			}

			// Advance the animation every 70 ms
			player_run_timer_ms += elapsed_ms_since_last_update;

			while (player_run_timer_ms >= 70.f) {
				player_run_timer_ms -= 70.f;

				// Move backward or forward through the 12-frame sequence.
				// Adding 11 is equivalent to going back one frame.
				player_run_frame =
					(player_run_frame + (moving_backward ? 11 : 1)) % 12;
			}

			sprite.used_texture = run_frames[player_run_frame];

		}
		else {

			// Return to idle whenever the robot stops moving.
			sprite.used_texture = TEXTURE_ASSET_ID::PLAYER;
			player_run_timer_ms = 0.f;
			player_run_frame = 0;
		}
	}

	// Update the player's aim every frame, even when the mouse stays still.
	// This keeps the player facing the cursor while moving around the map.
	// Thanks Robin for implementing the mouse aiming part!
	if (registry.motions.has(player_robot)) {
		Motion& motion = registry.motions.get(player_robot);
		vec2 direction = mouse_world - motion.position;

		// Skip the update if the cursor is exactly at the player's centre.
		if (direction.x != 0.f || direction.y != 0.f) {
			motion.angle = std::atan2(direction.y, direction.x); // atan2 gives the angle to face the cursor.
		}

		// If wait_for_left_mouse_release is true, prevent hold to shoot until mouse is released
		const int left_mouse_state = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT);
		if (wait_for_left_mouse_release) {
			if (left_mouse_state == GLFW_RELEASE)
				wait_for_left_mouse_release = false;
		}
		else if (left_mouse_state == GLFW_PRESS) {
			ScreenState& tutorial_screen =
				registry.screenStates.components[0];

			if (tutorial_system.canPlayerShoot(tutorial_screen) &&
				weapon_system.fire(player_robot, direction));
		}
	}


	if (registry.motions.has(player_robot)) {
		const vec2 camera = renderer->getCameraPosition();

		// remove bullets when they leave the camera view
		// Has half a window buffer before removal
		// boundaries are purposely larger than window so bullets can still interact with slightly offscreen enemies
		float left = camera.x - window_width_px;
		float right = camera.x + window_width_px;
		float top = camera.y - window_height_px;
		float bottom = camera.y + window_height_px;

		for (int i = (int)registry.projectiles.entities.size() - 1; i >= 0; --i) {
			Entity bullet = registry.projectiles.entities[i];

			if (!registry.motions.has(bullet))
				continue;

			const Motion& motion = registry.motions.get(bullet);

			if (motion.position.x < left ||
				motion.position.x > right ||
				motion.position.y < top ||
				motion.position.y > bottom) {
				registry.remove_all_components_of(bullet);
			}
		}
	}

	// Gradually restore the player's health based on their regeneration stat.
	// Only heal living players, and capped by maximum health.
	if (registry.healths.has(player_robot) &&
		registry.stats.has(player_robot) &&
		!registry.deathTimers.has(player_robot)) {

		Health& health = registry.healths.get(player_robot);
		const Stats& stats = registry.stats.get(player_robot);

		constexpr float suppressed_regen_multiplier = 0.1f;
		const float suppressed_ms = std::min(health.regen_suppression_remaining_ms, elapsed_ms_since_last_update);
		health.regen_suppression_remaining_ms -= suppressed_ms;
		if (health.current_hp > 0.f && stats.health_regen_ratio > 0.f) {
			const float regen_ms = elapsed_ms_since_last_update - suppressed_ms +
				suppressed_ms * suppressed_regen_multiplier;
			const float regen_per_second = stats.max_health * stats.health_regen_ratio;
			const float recovered_hp = regen_per_second * regen_ms / 1000.f;

			health.current_hp = std::min(
				health.current_hp + recovered_hp,
				stats.max_health
			);
		}
	}

	// Update temporary damage flashes each frame.
	// Expired effects are removed so entities return to their normal colour.
	update_hit_flashes(elapsed_ms_since_last_update);


	// weapon cooldowns every frame
	weapon_system.step(elapsed_ms_since_last_update);

	return true;
}

void WorldSystem::begin_resume_countdown()
{
	ScreenState& screen = registry.screenStates.components[0];

	wait_for_left_mouse_release = true;

    // Do not show resume countdown during tutorial
    if (screen.tutorial_stage != TutorialStage::Inactive) {
        screen.resume_countdown_ms = 0.f;
        screen.active_menu = MenuState::None;
        return;
    }

	screen.resume_countdown_ms = 2000.f;
	screen.active_menu = MenuState::ResumeCountdown;

}

void WorldSystem::update_resume_countdown(float elapsed_ms)
{
	ScreenState& screen = registry.screenStates.components[0];
	if (screen.active_menu != MenuState::ResumeCountdown || is_player_dying())
		return;
	screen.resume_countdown_ms = std::max(0.f, screen.resume_countdown_ms - elapsed_ms);
	if (screen.resume_countdown_ms <= 0.f)
		screen.active_menu = MenuState::None;
}

// Reset the world state to its initial state
void WorldSystem::restart_game() {
	// fixed the bug for reset point when game restarts
	points = 0;
	win_fade_ms = -1.f;

	// Reset the player's running animation for a new game.
	player_run_timer_ms = 0.f;
	player_run_frame = 0;

	// Return to the Start Menu whenever a new run is created.
	// A new run starts with Robot 1 and no equipped ability.
	ScreenState& screen = registry.screenStates.components[0];
	screen.active_menu = MenuState::StartMenu;
	screen.resume_countdown_ms = 0.f;
	screen.darken_screen_factor = 0.f;

	// Reset tutorial state
	screen.tutorial_stage = TutorialStage::Inactive;
	screen.tutorial_task = TutorialTask::Inactive;
	screen.tutorial_move_count = 0;
	screen.tutorial_countdown_ms = 0.f;

	// Reset Stage 4 progress
	screen.tutorial_ability_used = false;

	// Reset Stage 4 ability use count
	screen.tutorial_stage4_ability_uses = 0;

	screen.tutorial_stage4_wave = 0;
	screen.tutorial_stage4_kills = 0;
	screen.tutorial_stage4_post_use_ms = 0.f;
	screen.tutorial_enemy_health_highlight_ms = 0.f;

	// Reset tutorial kills
	screen.tutorial_kills = 0;

	screen.tutorial_complete_ms = 0.f;

	screen.tutorial_behavior_popup_delay_ms = 0.f;
	screen.tutorial_behavior_seen_aware = false;
	screen.tutorial_behavior_hidden_ms = 0.f;

	screen.menu_before_restart = MenuState::None;

	// Clear preparation choices for every new run.
	screen.selected_robot = RobotType::Robot1;
	screen.selected_ability = AbilityChoice::None;
	screen.choosing_starting_loadout = false;
	screen.preview_ability = AbilityChoice::None;

	// Clear the previous reward offers before starting a new run.
	screen.ability_choices.fill(AbilityChoice::None);
	screen.stat_choices.fill(StatUpgradeType::COUNT);

	// Report component counts before restarting.
	printf("\n[Memory] Components before restart:\n");
	registry.list_all_components();

	// Reset enemy spawning and active encounters.
	enemy_spawner.reset();
	structure_enemy_spawner.reset();

	// Remove all gameplay components from the previous run.
	registry.clear_run_components();

	// Verify that only the persistent screen state remains.
	printf("\n[Memory] Components after cleanup:\n");
	registry.list_all_components();

	// Generate a fresh world.
	generate_world();
}

// Create the map and place the player at its centre.
void WorldSystem::generate_world()
{
	map_generation::generate();
	player_robot = createPlayer(map_generation::map_size() / 2.f);
	renderer->setCameraPosition(registry.motions.get(player_robot).position);
}

void WorldSystem::try_teleport_player()
{
	if (!registry.motions.has(player_robot) || !registry.colliders.has(player_robot))
		return;

	Motion& player_motion = registry.motions.get(player_robot);

	for (Entity teleporter_entity : registry.teleporters.entities) {
		Teleporter& teleporter = registry.teleporters.get(teleporter_entity);
		if (!teleporter.enabled)
			continue;

		if (!registry.motions.has(teleporter_entity) || !registry.colliders.has(teleporter_entity))
			continue;

		const Motion& teleporter_motion = registry.motions.get(teleporter_entity);
		const vec2 difference = player_motion.position - teleporter_motion.position;
		const vec2 distance = { std::abs(difference.x), std::abs(difference.y) };

		// M4 uses motion dimensions for teleporters and a shared player footprint.
		const vec2 teleporter_half = teleporter_motion.scale / 2.f;
		if (distance.x > PLAYER_HALF_EXTENTS.x + teleporter_half.x ||
			distance.y > PLAYER_HALF_EXTENTS.y + teleporter_half.y)
			continue;

		if (registry.areaStates.get(player_robot).current == AreaType::Overworld)
			map_generation::map_player_position = player_motion.position;
		else if (teleporter.destination_area == AreaType::Overworld)
			clear_enemies_outside_structure_and_reset_vision(teleporter);
		player_motion.position = teleporter.destination;
		player_motion.velocity = { 0.f, 0.f };
		registry.areaStates.get(player_robot).current = teleporter.destination_area;
		if (teleporter.destination_area != AreaType::Overworld)
			teleporter.enabled = false;
		AbilitySystem::clear_fire_zones();
		renderer->setCameraPosition(player_motion.position);
		return;
	}
}

// Should the game be over ?
bool WorldSystem::is_over() const {
	return bool(glfwWindowShouldClose(window));
}

void WorldSystem::on_key(int key, int, int action, int)
{
	// Settings handles keyboard capture before gameplay and global shortcuts.
	// This prevents a newly assigned key from activating an unrelated action.
	if (!registry.screenStates.components.empty()) {
		ScreenState& screen = registry.screenStates.components[0];
		GameSettings& options = game_settings();

		if (screen.active_menu == MenuState::Settings) {
			if (action != GLFW_PRESS)
				return;

			// Wait for the next key after the player selects a binding.
			if (options.awaiting_key >= 0) {
				if (key == GLFW_KEY_ESCAPE) {
					options.awaiting_key = -1;
					options.message = "CANCELLED";
				}
				else {
					// GameSettings rejects reserved or duplicate keys.
					options.bind(
						static_cast<std::size_t>(options.awaiting_key),
						key
					);
				}
				return;
			}

			// Escape returns to Settings Home, then to the previous menu.
			if (key == GLFW_KEY_ESCAPE) {
				if (options.page != SettingsPage::Home) {
					options.page = SettingsPage::Home;
					options.message.clear();
				}
				else {
					screen.active_menu = options.opened_from_pause
						? MenuState::Pause
						: MenuState::StartMenu;
				}
				return;
			}

			// Keep Steven's display shortcuts working inside Settings.
			if (key == GLFW_KEY_F)
				renderer->toggleFPSCounter();
			else if (key == GLFW_KEY_F11)
				renderer->toggleFullscreen();
			else if (key == GLFW_KEY_V)
				renderer->toggleVsync();

			return;
		}
	}

	if (key == GLFW_KEY_F && action == GLFW_PRESS) {
		renderer->toggleFPSCounter();
		return;
	}
	// Preserve M4 fullscreen and vsync shortcuts.
	if (key == GLFW_KEY_F11 && action == GLFW_PRESS) {
		renderer->toggleFullscreen();
		return;
	}
	if (key == GLFW_KEY_V && action == GLFW_PRESS) {
		renderer->toggleVsync();
		return;
	}

	// Make sure the screen state exists first.
	if (registry.screenStates.components.empty())
		return;

	// Handle death screen shortcuts before blocking gameplay input.
	if (registry.screenStates.components[0].active_menu ==
		MenuState::GameOver) {

		if (action == GLFW_PRESS) {

			if (key == GLFW_KEY_ENTER ||
				key == GLFW_KEY_KP_ENTER) {

				// Start another run through Preparation.
				restart_game();

				registry.screenStates.components[0].active_menu =
					MenuState::Preparation;

				wait_for_left_mouse_release = true;
			}
			else if (key == GLFW_KEY_ESCAPE) {

				// Return to the main menu.
				restart_game();
				wait_for_left_mouse_release = true;
			}
		}

		return;
	}

	// Prevent gameplay input during the death animation.
	if (is_player_dying())
		return;

	if (win_fade_ms >= 0.f)
		return;

	ScreenState& screen = registry.screenStates.components[0];

	if (screen.active_menu == MenuState::ResumeCountdown)
		return;

	// BOSS TESTING: Uncomment this block to warp to Structure 3 with F9 in Debug builds.
#ifndef NDEBUG
	if (key == GLFW_KEY_F9 && action == GLFW_PRESS &&
		screen.tutorial_stage == TutorialStage::Inactive &&
		screen.active_menu == MenuState::None &&
		registry.motions.has(player_robot) &&
		registry.areaStates.has(player_robot)) {

		// Save the overworld position for returning later.
		if (registry.areaStates.get(player_robot).current == AreaType::Overworld) {
			map_generation::map_player_position =
				registry.motions.get(player_robot).position;
		}

		// Stop any previous structure encounter.
		structure_enemy_spawner.reset();

		// Move the player into Structure 3.
		Motion& player_motion = registry.motions.get(player_robot);
		const vec2 boss_room = map_generation::structure_room_centers[2];

		player_motion.position = boss_room;
		player_motion.velocity = { 0.f, 0.f };

		// Remove leftover knockback.
		if (registry.knockbacks.has(player_robot)) {
			registry.knockbacks.get(player_robot).velocity = { 0.f, 0.f };
		}

		// Tell the game the player is inside Structure 3.
		registry.areaStates.get(player_robot).current = AreaType::Structure3;

		// Move the camera to the player.
		renderer->setCameraPosition(boss_room);

		// Print information for debugging.
		printf("DEBUG: F9 teleport successful.\n");
		printf("Boss room: %.1f, %.1f\n", boss_room.x, boss_room.y);
		printf("Player area: %d\n",
			(int)registry.areaStates.get(player_robot).current);

		return;
	}
#endif

	// Exit the Stage 5 upgrade menu
	if ((screen.tutorial_stage == TutorialStage::Stage5 ||
		screen.tutorial_stage == TutorialStage::Stage3) &&
		screen.active_menu == MenuState::LevelUp &&
		action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {

		restart_game();
		return;
	}

	// // Enter Preparation after completing Stage 2
	// if (screen.active_menu == MenuState::None &&
	// 	screen.tutorial_stage == TutorialStage::Stage2 &&
	// 	screen.tutorial_task == TutorialTask::Complete &&
	// 	action == GLFW_PRESS &&
	// 	(key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)) {

	// 	// Restore the normal world and reset tutorial state
	// 	restart_game();

	// 	registry.screenStates.components[0].active_menu =
	// 		MenuState::Preparation;

	// 	wait_for_left_mouse_release = true;
	// 	return;
	// }

	// Ignore gameplay keys while the completion popup is displayed
	if (screen.tutorial_stage == TutorialStage::Stage2 &&
		screen.tutorial_task == TutorialTask::Complete &&
		!(key == GLFW_KEY_SPACE && action == GLFW_PRESS))
		return;

	// Handle tutorial keyboard input
	if (tutorial_system.handleKey(
		screen, key, action, player_robot, *renderer)) {

		if (action == GLFW_PRESS && key == GLFW_KEY_SPACE)
        wait_for_left_mouse_release = true;

		// Restore the world when leaving an active tutorial
		if (screen.active_menu == MenuState::StartMenu &&
			screen.tutorial_stage != TutorialStage::Inactive) {

			restart_game();
			return;
		}

		return;
	}

	if (screen.active_menu == MenuState::Map) {
		if (action == GLFW_PRESS && (game_settings().matches(ControlAction::Map, key) || key == GLFW_KEY_ESCAPE)) {
			begin_resume_countdown();
		}
		return;
	}
	if (action == GLFW_PRESS &&
		game_settings().matches(ControlAction::Map, key) &&
		screen.active_menu == MenuState::None &&
		screen.tutorial_stage == TutorialStage::Inactive &&
		!is_player_dying()) {

		screen.active_menu = MenuState::Map;
		return;
	}

	// Handle keyboard input for Restart Confirmation.
	// ESC cancels and Enter confirms the restart.
	if (screen.active_menu == MenuState::RestartConfirm) {
		if (action == GLFW_PRESS &&
			(key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)) {

			restart_game();
		}
		else if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {

			// Return to gameplay or the previous menu.
			screen.active_menu = screen.menu_before_restart;
			screen.menu_before_restart = MenuState::None;
			if (screen.active_menu == MenuState::None)
				begin_resume_countdown();
		}

		return;
	}

	// Press ESC to return from the Preparation Screen to the Start Menu.
	// This does not restart the game or change the player's progress.
	if (screen.active_menu == MenuState::Preparation &&
		key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {

		screen.active_menu = MenuState::StartMenu;
		return;
	}

	// ESC leaves tutorial practice. Earned reward menus still require a choice.
	if (screen.active_menu == MenuState::TutorialAbilitySelection &&
		screen.tutorial_stage == TutorialStage::Stage4 &&
		key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
		restart_game();
		return;
	}

	// Press ESC during gameplay to pause.
	// Press ESC again to resume without losing progress.
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
		if (screen.active_menu == MenuState::None) {
			screen.active_menu = MenuState::Pause;
			return;
		}

		if (screen.active_menu == MenuState::Pause) {
			begin_resume_countdown();
			return;
		}
	}

	// Only open restart confirmation during gameplay or stat selection.
	// Ignore the restart binding inside Pause and other menus.
	if (action == GLFW_PRESS &&
		game_settings().matches(ControlAction::Restart, key) &&
		(screen.active_menu == MenuState::None ||
			screen.active_menu == MenuState::LevelUp)) {

		screen.menu_before_restart = screen.active_menu;
		screen.active_menu = MenuState::RestartConfirm;

		// Temporary instructionn
		// TODO: add proper HUD when the artwork is ready.
		glfwSetWindowTitle(window,
			"Robot Planet | Restart? ENTER = Yes, ESC = Cancel");
		return;
	}

	// Don't allow normal keyboard actions while another menu is open.
	if (screen.active_menu != MenuState::None)
		return;

	// E swaps weapons with a pickup in range, otherwise it uses a teleporter.
	if (action == GLFW_PRESS &&
		game_settings().matches(ControlAction::Interact, key)) {

		// Check whether the player is about to collect a second weapon
		const bool first_tutorial_pickup =
			screen.tutorial_stage == TutorialStage::WeaponPractice &&
			screen.tutorial_task == TutorialTask::WeaponCombat &&
			registry.weaponInventories.has(player_robot) &&
			registry.weaponInventories.get(player_robot).slots.size() == 1;

		if (weapon_system.trySwapPickup(player_robot)) {

			// Show the guide only after successfully obtaining a second weapon
			if (first_tutorial_pickup &&
				registry.weaponInventories.get(player_robot).slots.size() == 2) {

				screen.active_menu = MenuState::TutorialWeaponSwapGuide;
				wait_for_left_mouse_release = true;
			}
		}
		else {
			try_teleport_player();
		}
	}

	// Switch between carried weapons using the configured key.
	if (action == GLFW_PRESS &&
		game_settings().matches(ControlAction::SwapWeapon, key)) {

		weapon_system.cycleWeapon(player_robot);
	}
}

void WorldSystem::on_mouse_button(int button, int action, int mods)
{
	// Only respond when a mouse button is first pressed.
	if (action != GLFW_PRESS || registry.screenStates.components.empty())
		return;

	// Allow death screen buttons before blocking dead-player input.
	if (registry.screenStates.components[0].active_menu ==
		MenuState::GameOver) {

		if (button == GLFW_MOUSE_BUTTON_LEFT) {
			double mouse_x, mouse_y;
			get_game_cursor_pos(window, &mouse_x, &mouse_y);

			if (dialog_ui::containsButton(0, mouse_x, mouse_y)) {

				// Try Again: reset the run and open Preparation.
				restart_game();

				registry.screenStates.components[0].active_menu =
					MenuState::Preparation;

				wait_for_left_mouse_release = true;
			}
			else if (dialog_ui::containsButton(1, mouse_x, mouse_y)) {

				// Return to the main menu.
				restart_game();
				wait_for_left_mouse_release = true;
			}
		}

		return;
	}

	// Ignore gameplay input while the player is dying.
	if (is_player_dying())
		return;

	if (win_fade_ms >= 0.f)
		return;

	ScreenState& screen = registry.screenStates.components[0];

	// Right-click activates the equipped ability during gameplay.
	if (screen.active_menu == MenuState::ResumeCountdown)
		return;

	if (button == GLFW_MOUSE_BUTTON_RIGHT) {
		if (screen.active_menu != MenuState::None)
			return;

		// Allow the first ability use during Stage 4
		if (screen.tutorial_stage == TutorialStage::Stage4) {
			if (screen.tutorial_task == TutorialTask::UseAbility &&
				!screen.tutorial_ability_used &&
				ability_system.activate_ability(player_robot, window, renderer)) {

				screen.tutorial_ability_used = true;
				// Count the first successful ability use
				screen.tutorial_stage4_ability_uses++;
				screen.tutorial_stage4_post_use_ms = 5000.f;
				screen.tutorial_task = TutorialTask::AfterFirstUse;
			}

			// Allow repeated ability use until all enemies are defeated
			else if ((screen.tutorial_task == TutorialTask::UseAbilityAgain ||
				screen.tutorial_task == TutorialTask::ClearWave2) &&
				ability_system.activate_ability(player_robot, window, renderer)) {
				if (screen.tutorial_stage4_ability_uses < 2)
					screen.tutorial_stage4_ability_uses++;

				screen.tutorial_task = TutorialTask::ClearWave2;
			}
		}

		if (screen.tutorial_stage == TutorialStage::Stage6 &&
			screen.tutorial_task == TutorialTask::Stage6AbilityCombat) {

			if (ability_system.activate_ability(player_robot, window, renderer)) {
				screen.tutorial_ability_used = true;
			}

			return;
		}

		if (screen.tutorial_stage != TutorialStage::Inactive)
			return;

		const bool alternate_cast = (mods & GLFW_MOD_SHIFT) != 0;

		ability_system.activate_ability(
			player_robot,
			window,
			renderer,
			alternate_cast
		);
		return;
	}

	// Left-click is still used for all the existing menu buttons.
	if (button != GLFW_MOUSE_BUTTON_LEFT)
		return;

	// Handle Settings clicks before tutorial or gameplay click handling.
	// Settings can be opened from either Main Menu or Pause.
	if (screen.active_menu == MenuState::Settings) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		GameSettings& options = game_settings();

		// While rebinding, keyboard input finishes or cancels the operation.
		if (options.awaiting_key >= 0)
			return;

		// SETTINGS HOME
		if (options.page == SettingsPage::Home) {
			if (settings_ui::homeClick(0, mouse_x, mouse_y)) {
				options.page = SettingsPage::Display;
			}
			else if (settings_ui::homeClick(1, mouse_x, mouse_y)) {
				options.page = SettingsPage::Controls;
				options.control_page = 0;
				options.message.clear();
			}
			else if (settings_ui::homeClick(2, mouse_x, mouse_y)) {
				// Return to the menu that opened Settings.
				screen.active_menu = options.opened_from_pause
					? MenuState::Pause
					: MenuState::StartMenu;

				wait_for_left_mouse_release = true;
			}
			return;
		}

		// DISPLAY OPTIONS
		if (options.page == SettingsPage::Display) {
			if (settings_ui::valueClick(0, mouse_x, mouse_y)) {
				renderer->toggleFullscreen();
			}
			else if (settings_ui::valueClick(1, mouse_x, mouse_y)) {
				renderer->toggleVsync();
			}
			else if (settings_ui::valueClick(2, mouse_x, mouse_y)) {
				options.cycleFpsLimit();
			}
			else if (settings_ui::valueClick(3, mouse_x, mouse_y)) {
				renderer->toggleFPSCounter();
			}
			else if (settings_ui::backClick(mouse_x, mouse_y)) {
				options.page = SettingsPage::Home;
			}
			return;
		}

		// CUSTOM KEY BINDINGS
		if (options.page == SettingsPage::Controls) {
			for (int i = 0; i < 4; ++i) {
				const int index = options.control_page * 4 + i;

				if (index >= (int)GameSettings::action_count)
					break;

				if (settings_ui::valueClick(i, mouse_x, mouse_y)) {
					// The next key press will update this action.
					options.awaiting_key = index;
					options.message = "PRESS A KEY";
					return;
				}
			}

			if (settings_ui::footerClick(0, mouse_x, mouse_y)) {
				options.control_page = 0;
				options.message.clear();
			}
			else if (settings_ui::footerClick(1, mouse_x, mouse_y)) {
				options.control_page = 1;
				options.message.clear();
			}
			else if (settings_ui::footerClick(2, mouse_x, mouse_y)) {
				options.resetKeys();
			}
			else if (settings_ui::footerClick(3, mouse_x, mouse_y)) {
				options.page = SettingsPage::Home;
				options.message.clear();
			}

			return;
		}
	}

	// Handle tutorial mouse clicks
	double tutorial_mouse_x, tutorial_mouse_y;

	get_game_cursor_pos(
		window,
		&tutorial_mouse_x,
		&tutorial_mouse_y
	);

	if (tutorial_system.handleMouseClick(
		screen,
		tutorial_mouse_x,
		tutorial_mouse_y,
		player_robot,
		*renderer)) {

		// Reset score when entering Stage 6
		if (screen.tutorial_stage == TutorialStage::Stage6 &&
			screen.active_menu == MenuState::TutorialStage6Intro)
			points = 0;

		// Clean up the tutorial when returning to the main menu
		if (screen.active_menu == MenuState::StartMenu &&
			screen.tutorial_stage != TutorialStage::Inactive) {
			restart_game();
			wait_for_left_mouse_release = true;
			return;
		}
		// Skipping from a tutorial prompt starts a fresh normal world before
		// showing Preparation, so Begin Run cannot inherit the tutorial stage.
		if (screen.active_menu == MenuState::Preparation &&
			screen.tutorial_stage != TutorialStage::Inactive) {
			restart_game();
			registry.screenStates.components[0].active_menu =
				MenuState::Preparation;
		}

		wait_for_left_mouse_release = true;
		return;
	}

	// Handle Start Menu buttons using the active theme's layout.
	if (screen.active_menu == MenuState::StartMenu) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Only the Start Menu can change the theme.
		if (start_menu_ui::containsThemeIcon(mouse_x, mouse_y)) {
			visual_theme::toggle();
			restart_game();
			wait_for_left_mouse_release = true;
			return;
		}

		if (start_menu_ui::containsButton(0, mouse_x, mouse_y)) {
			// Start opens the existing tutorial choice.
			screen.active_menu = MenuState::TutorialChoice;
		}
		else if (start_menu_ui::containsButton(1, mouse_x, mouse_y)) {
			// Open Settings from the Main Menu.
			game_settings().open(false);
			screen.active_menu = MenuState::Settings;
			wait_for_left_mouse_release = true;
		}
		else if (start_menu_ui::containsButton(2, mouse_x, mouse_y)) {
			// Quit closes the application.
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}

		return;
	}

	if (screen.active_menu == MenuState::Preparation) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Begin Run uses the same position and size as its illustrated button.
		if (preparation_ui::containsBeginRun(mouse_x, mouse_y)) {

			if (!registry.players.has(player_robot))
				return;

			screen.active_menu = MenuState::None;

			// BOSS TESTING: Uncomment this block to choose an ability and upgrade at startup.
			/*
			registry.players.get(player_robot).pending_ability_pick = true;
			screen.choosing_starting_loadout = true;
			screen.ability_choices = { AbilityChoice::Shield, AbilityChoice::Rage, AbilityChoice::BigBullet };
			screen.active_menu = MenuState::AbilitySelection;
			*/

			wait_for_left_mouse_release = true;

			return;
		}

		return;
	}

	// Stage 4 keeps the full ability browser for practice.
	// This selector does not spend a structure reward or unlock exits.
	if (screen.active_menu == MenuState::TutorialAbilitySelection) {
		if (screen.tutorial_stage != TutorialStage::Stage4 ||
			!registry.players.has(player_robot) ||
			!registry.healths.has(player_robot) ||
			!registry.stats.has(player_robot) ||
			!registry.motions.has(player_robot))
			return;

		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Preview any of the four abilities using the shared button layout.
		for (std::size_t i = 0; i < ability_ui::base_choices.size(); ++i) {
			if (ability_ui::contains(
				ability_ui::tutorialChoiceCenter(i),
				ability_ui::tutorialChoiceSize(),
				mouse_x, mouse_y)) {

				screen.preview_ability = ability_ui::base_choices[i];
				return;
			}
		}

		// Equip the selected ability using the illustrated Equip button.
		if (screen.preview_ability != AbilityChoice::None &&
			ability_ui::contains(
				ability_ui::tutorialEquipCenter(),
				ability_ui::tutorialEquipSize(),
				mouse_x, mouse_y)) {

			if (ability_system.attach_ability(
				player_robot, screen.preview_ability, true)) {

				screen.selected_ability = screen.preview_ability;
				screen.tutorial_task = TutorialTask::InspectCooldown;
				screen.tutorial_ability_used = false;
				screen.active_menu = MenuState::None;
				wait_for_left_mouse_release = true;
			}

			return;
		}

		return;
	}

	// Normal rewards offer three abilities; the tutorial offers all five.
	// Clicking a card equips that offered ability immediately, like a stat reward.
	if (screen.active_menu == MenuState::AbilitySelection) {
		const bool trial = screen.is_tutorial_ability_trial();

		if (!registry.players.has(player_robot) ||
			(!trial && !registry.players.get(player_robot).pending_ability_pick) ||
			!registry.healths.has(player_robot) ||
			!registry.stats.has(player_robot) ||
			!registry.motions.has(player_robot))
			return;

		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		const bool tutorial_choices =
			screen.uses_tutorial_ability_choices();

		for (size_t i = 0; i < screen.ability_offer_count(); ++i) {

			// Match the clickable area to the active theme's card layout.
			const bool food_theme = visual_theme::isFoodPlanet();

			const bool clicked = tutorial_choices
				? ability_ui::contains(
					ability_ui::tutorialOfferCenter(
						screen, i, food_theme
					),
					ability_ui::tutorialOfferSize(
						screen, food_theme
					),
					mouse_x,
					mouse_y)
				: ability_ui::rewardClick(
					i,
					screen.ability_offer_count(),
					mouse_x,
					mouse_y);

			if (!clicked)
				continue;

			const AbilityChoice choice = screen.ability_offer_at(i);

			if (ability_system.attach_ability(player_robot, choice, trial)) {
				if (trial) {
					screen.selected_ability = choice;

					tutorial_system.resetStage6AbilityTrial(
						screen,
						player_robot,
						*renderer
					);

					wait_for_left_mouse_release = true;
					return;
				}
				Player& player = registry.players.get(player_robot);
				player.pending_ability_pick = false;

				screen.selected_ability = choice;
				screen.ability_choices.fill(AbilityChoice::None);

				if (screen.choosing_starting_loadout) {
					player.pending_ability_upgrade = true;
					screen.active_menu = MenuState::AbilityUpgradeSelection;
					wait_for_left_mouse_release = true;
					return;
				}

				// Confirming this reward opens its exits and the next entrance.
				if (registry.areaStates.has(player_robot)) {
					unlock_structure_progress(
						registry.areaStates.get(player_robot).current);
				}

				// Move to the exit after claiming the Stage 6 reward
				if (screen.tutorial_stage == TutorialStage::Stage6 &&
					screen.tutorial_task == TutorialTask::Stage6CollectReward)
					screen.tutorial_task = TutorialTask::Stage6FindExit;
				screen.active_menu = player.pending_stat_upgrades > 0
					? MenuState::LevelUp
					: MenuState::None;
				if (screen.active_menu == MenuState::None)
					begin_resume_countdown();

				wait_for_left_mouse_release = true;
			}

			return;
		}

		return;
	}

	// One collected upgrade reward lets the player choose one of these three cards.
	if (screen.active_menu == MenuState::AbilityUpgradeSelection) {
		if (!registry.players.has(player_robot) ||
			!registry.players.get(player_robot).pending_ability_upgrade)
			return;

		const auto choices =
			ability_system.get_available_upgrades(player_robot);

		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Use the same illustrated card and button hit areas as base abilities.
		for (size_t i = 0; i < choices.size() && i < 3; ++i) {
			if (!ability_ui::rewardClick(
				i,
				choices.size(),
				mouse_x,
				mouse_y))
				continue;

			if (ability_system.apply_upgrade(player_robot, choices[i])) {
				Player& player = registry.players.get(player_robot);
				player.pending_ability_upgrade = false;

				// Confirming this upgrade opens its exits and the next entrance.
				if (!screen.choosing_starting_loadout && registry.areaStates.has(player_robot)) {
					unlock_structure_progress(
						registry.areaStates.get(player_robot).current);
				}
				screen.choosing_starting_loadout = false;

				screen.active_menu = player.pending_stat_upgrades > 0
					? MenuState::LevelUp
					: MenuState::None;
				if (screen.active_menu == MenuState::None)
					begin_resume_countdown();

				wait_for_left_mouse_release = true;
			}

			return;
		}

		return;
	}

	if (screen.active_menu == MenuState::GameEnded) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		if (dialog_ui::containsButton(0, mouse_x, mouse_y)) {
			restart_game();
			wait_for_left_mouse_release = true;
		}
		else if (dialog_ui::containsButton(1, mouse_x, mouse_y)) {
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
		return;
	}

	// Pause now offers Resume, Settings, and Main Menu.
	if (screen.active_menu == MenuState::Pause) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		if (pause_ui::containsButton(0, mouse_x, mouse_y)) {
			// Resume the current run.
			begin_resume_countdown();
		}
		else if (pause_ui::containsButton(1, mouse_x, mouse_y)) {
			// Open Settings without discarding gameplay progress.
			game_settings().open(true);
			screen.active_menu = MenuState::Settings;
		}
		else if (pause_ui::containsButton(2, mouse_x, mouse_y)) {
			// Main Menu ends the current run.
			restart_game();
			wait_for_left_mouse_release = true;
		}

		return;
	}

	// Restart Confirmation retains its original two-button behaviour.
	if (screen.active_menu == MenuState::RestartConfirm) {
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		if (dialog_ui::containsButton(0, mouse_x, mouse_y)) {
			// Cancel and return to the previous menu or gameplay.
			screen.active_menu = screen.menu_before_restart;
			screen.menu_before_restart = MenuState::None;

			if (screen.active_menu == MenuState::None)
				begin_resume_countdown();
		}
		else if (dialog_ui::containsButton(1, mouse_x, mouse_y)) {
			// Confirm the restart.
			restart_game();
			wait_for_left_mouse_release = true;
		}

		return;
	}

	// Only process stat upgrades when the level-up menu is open.
	if (screen.active_menu != MenuState::LevelUp)
		return;

	if (!registry.players.has(player_robot) || !registry.stats.has(player_robot))
		return;

	Player& player = registry.players.get(player_robot);
	if (player.pending_stat_upgrades <= 0)
		return;

	// Get the mouse position in window coordinates.
	double mouse_x, mouse_y;
	get_game_cursor_pos(window, &mouse_x, &mouse_y);

	// Find which upgrade card was clicked.
	// Clicking outside the cards ignores the click and doesn't consume an upgrade.
	const int card = StatUpgradeSystem::getCardAt(
		(float)mouse_x, (float)mouse_y, screen.stat_offer_count());
	if (card < 0)
		return;

	const StatUpgradeType chosen_upgrade = screen.stat_choices[card];

	// An empty card (fewer upgrades available than cards) can't be chosen.
	if (chosen_upgrade == StatUpgradeType::COUNT)
		return;

	const StatUpgradeResult result =
		stat_upgrade_system.apply(player_robot, chosen_upgrade);

	// Use one earned upgrade. Resume gameplay when none remain.
	player.pending_stat_upgrades--;

	// Clear the offer so the next level-up (if any are left) rolls a new one.
	screen.stat_choices.fill(StatUpgradeType::COUNT);

	// If that was the last stat to max out, the remaining upgrades have
	// nothing to spend on, so discard them.
	if (stat_upgrade_system.allMaxed(player_robot))
		player.pending_stat_upgrades = 0;

	// Complete the combined combat and level-up stage
	if (screen.tutorial_stage == TutorialStage::Stage3) {

		screen.tutorial_stage5_choice = chosen_upgrade;
		screen.tutorial_stage5_before = result.before;
		screen.tutorial_stage5_after = result.after;

		screen.tutorial_task = TutorialTask::Complete;
		screen.active_menu = MenuState::TutorialCombatComplete;

		return;
	}

	// Show the real stat change in Stage 5
	if (screen.tutorial_stage == TutorialStage::Stage5) {
		screen.tutorial_stage5_choice = chosen_upgrade;
		screen.tutorial_stage5_before = result.before;
		screen.tutorial_stage5_after = result.after;

		screen.tutorial_task = TutorialTask::Stage5Review;
		screen.active_menu = MenuState::None;
		return;
	}

	if (player.pending_stat_upgrades == 0)
		begin_resume_countdown();
}
