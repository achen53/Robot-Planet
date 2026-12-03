#include "tutorial_system.hpp"
#include "render_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "enemy_init.hpp"
#include "ability_system.hpp"
#include "world_init.hpp"
#include "weapon_system.hpp"
#include "map_generation_system.hpp"
#include "spatial_grid.hpp"
#include "visual_theme.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <glm/common.hpp>

vec2 TutorialSystem::practiceCenter()
{
	return { window_width_px / 2.f, window_height_px / 2.f };
}

vec2 TutorialSystem::movementTarget()
{
	return practiceCenter() + vec2(-200.f, 50.f);
}

// Weapon selection card positions
vec2 TutorialSystem::weaponCardCenter(int index)
{
    const vec2 center = practiceCenter();

    return center + vec2(
        (index % 3 - 1) * 370.f,
        index < 3 ? -100.f : 85.f
    );
}

// Equip button position
vec2 TutorialSystem::weaponEquipCenter()
{
    return practiceCenter() + vec2(0.f, 240.f);
}

// Reset the player to one default weapon for tutorial practice
static void resetPracticeWeapon(Entity player)
{
    if (registry.weaponInventories.has(player)) {

        WeaponInventory& inventory =
            registry.weaponInventories.get(player);

        // Remove extra weapons collected during practice
        while (inventory.slots.size() > 1) {
            const Entity extra_weapon = inventory.slots.back();

            inventory.slots.pop_back();
            registry.remove_all_components_of(extra_weapon);
        }

        inventory.active = 0;
        inventory.swap_cooldown_ms = 0.f;
    }

    if (Weapon* active_weapon = weapon_system.getActiveWeapon(player)) {
        active_weapon->type = WeaponType::Gun;
        active_weapon->cooldown_ms = 0.f;
    }
}

// The Stage 3 arena centre, snapped to the middle of a spatial grid cell so each 50x50 wall (placed at
// multiples of 50 from the centre) occupies exactly one cell.
static vec2 snappedPracticeCenter()
{
	const float cell = map_generation::tile_size;
	const vec2 raw_center = TutorialSystem::practiceCenter();
	return {
		std::floor(raw_center.x / cell) * cell + cell / 2.f,
		std::floor(raw_center.y / cell) * cell + cell / 2.f
	};
}

// Bracket-shaped walls of the Stage 3 arena (also used by the enemy behavior hide task).
static void createBracketArenaWalls(vec2 center)
{
	for (int row = -4; row <= 4; ++row) {
		const float y = row * 50.f;

		// Left outer wall
		createWall(center + vec2(-450.f, y), { 50.f, 50.f });

		// Right outer wall
		createWall(center + vec2(450.f, y), { 50.f, 50.f });

		// Top and bottom horizontal parts
		if (row == -4 || row == 4) {
			createWall(center + vec2(-400.f, y), { 50.f, 50.f });
			createWall(center + vec2(-350.f, y), { 50.f, 50.f });
			createWall(center + vec2(-300.f, y), { 50.f, 50.f });
			createWall(center + vec2(-250.f, y), { 50.f, 50.f });
			createWall(center + vec2(-200.f, y), { 50.f, 50.f });

			createWall(center + vec2(200.f, y), { 50.f, 50.f });
			createWall(center + vec2(250.f, y), { 50.f, 50.f });
			createWall(center + vec2(300.f, y), { 50.f, 50.f });
			createWall(center + vec2(350.f, y), { 50.f, 50.f });
			createWall(center + vec2(400.f, y), { 50.f, 50.f });
		}
	}
}

// A harmless, sturdy enemy for the enemy behavior tutorial. It stands still until it notices the player
// (see TutorialSystem::updateEnemyBehavior).
static Entity createBehaviorEnemy(vec2 position)
{
	Entity enemy = createBasicEnemy(position);

	Stats& stats = registry.stats.get(enemy);
	stats.contact_damage = 0.f;
	stats.max_health = 1000.f;
	stats.move_speed = 0.f;
	registry.healths.get(enemy).current_hp = stats.max_health;
	registry.enemies.get(enemy).xp_reward = 0;

	return enemy;
}

// How fast an aware tutorial enemy chases the player (slower than the player).
static constexpr float behavior_chase_speed = 80.f;

// Keep the skip button below the FPS counter in both themes.
vec2 TutorialSystem::skipButtonCenter()
{
    return { window_width_px - 125.f, 140.f };
}

vec2 TutorialSystem::skipButtonSize()
{
    return { 220.f, 40.f };
}

bool TutorialSystem::canSkip(const ScreenState& screen)
{
    if (screen.active_menu == MenuState::TutorialChoice)
        return false;

    if (screen.active_menu == MenuState::TutorialIntro)
        return true;

    return screen.tutorial_stage != TutorialStage::Inactive &&
        screen.active_menu != MenuState::StartMenu &&
        screen.active_menu != MenuState::Preparation &&
        screen.active_menu != MenuState::Pause &&
        screen.active_menu != MenuState::Settings &&
        screen.active_menu != MenuState::GameOver &&
        screen.active_menu != MenuState::RestartConfirm &&
        screen.active_menu != MenuState::GameEnded &&
        screen.active_menu != MenuState::ResumeCountdown &&
        screen.active_menu != MenuState::TutorialStage6Complete;
}

// Skip only the current tutorial stage
void TutorialSystem::skipCurrentStage(
    ScreenState& screen,
    Entity player,
    RenderSystem& renderer)
{

    if (!registry.players.has(player) ||
        !registry.motions.has(player))
        return;

    // Clear pending rewards from the skipped stage
    Player& progress = registry.players.get(player);

    progress.pending_stat_upgrades = 0;
    progress.pending_ability_pick = false;
    progress.pending_ability_upgrade = false;

    screen.stat_choices.fill(StatUpgradeType::COUNT);
    screen.ability_choices.fill(AbilityChoice::None);

    registry.collisions.clear();

    // Skip combat and level-up practice
    if (screen.active_menu == MenuState::TutorialIntro ||
        screen.tutorial_stage == TutorialStage::Stage1 ||
        screen.tutorial_stage == TutorialStage::Stage2 ||
        screen.tutorial_stage == TutorialStage::Stage3 ||
        screen.tutorial_stage == TutorialStage::Stage5) {

        // The legacy Stage 5 goes straight to the map. The combat stages lead into enemy behavior.
        const bool legacy_stage5 = screen.tutorial_stage == TutorialStage::Stage5;

        if (!legacy_stage5) {
            startEnemyBehavior(screen, player, renderer);
        }
        else {
            startStage1(screen, player, renderer);

            screen.tutorial_stage = TutorialStage::MapPractice;
            screen.tutorial_task = TutorialTask::Inactive;
            screen.active_menu = MenuState::TutorialMapIntro;
        }
    }

    // Skip enemy behavior practice
    else if (screen.tutorial_stage == TutorialStage::EnemyBehavior) {

        startStage1(screen, player, renderer);

        screen.tutorial_stage = TutorialStage::MapPractice;
        screen.tutorial_task = TutorialTask::Inactive;
        screen.active_menu = MenuState::TutorialMapIntro;
    }

    // Skip map practice
    else if (screen.tutorial_stage == TutorialStage::MapPractice) {

        startWeaponPractice(screen, player, renderer);
    }

    // Skip weapon practice
    else if (screen.tutorial_stage == TutorialStage::WeaponPractice) {

        finishWeaponPractice(screen, player, renderer);
    }

    // Support the previous standalone ability stage
    else if (screen.tutorial_stage == TutorialStage::Stage4) {

        startStage6(screen, player, renderer);
    }

    // Skip the current structure
    else if (screen.tutorial_stage == TutorialStage::Stage6) {

        const bool first_structure =
            screen.active_menu == MenuState::TutorialStage6Intro ||
            screen.tutorial_task == TutorialTask::Stage6FindEntrance ||
            screen.tutorial_task == TutorialTask::Stage6ClearRoom ||
            screen.tutorial_task == TutorialTask::Stage6CollectReward ||
            screen.tutorial_task == TutorialTask::Stage6FindExit;

        if (first_structure) {
            startStage6NextStructure(screen, player, renderer);
        }
        else {
            screen.active_menu = MenuState::TutorialStage6Complete;
        }
    }
}

bool TutorialSystem::handleMouseClick(
    ScreenState& screen,
    double x,
    double y,
	Entity player,
	RenderSystem& renderer
)
{
    // Handle the shared skip button before other tutorial clicks
    if (canSkip(screen)) {

        const vec2 center = skipButtonCenter();
        const vec2 size = skipButtonSize();

        if (std::abs(x - center.x) <= size.x / 2.f &&
            std::abs(y - center.y) <= size.y / 2.f) {

            skipCurrentStage(screen, player, renderer);
            return true;
        }
    }

    // Continue to enemy behavior practice by clicking anywhere after combat practice
    if (screen.active_menu == MenuState::TutorialCombatComplete) {
        startEnemyBehavior(screen, player, renderer);

        return true;
    }

    // Continue from the full map by clicking anywhere
    if (screen.tutorial_stage == TutorialStage::MapPractice &&
        screen.active_menu == MenuState::Map) {

        startWeaponPractice(screen, player, renderer);

        return true;
    }

    // Resume weapon practice after the swap guide
    if (screen.active_menu == MenuState::TutorialWeaponSwapGuide) {
        screen.active_menu = MenuState::None;
        return true;
    }

    if (screen.active_menu == MenuState::None) {

        // Allow repeating or skipping the ability trial
        if (screen.is_tutorial_ability_trial() &&
            y >= 159.f && y <= 201.f) {

            const float cx = window_width_px / 2.f;

            const bool trial_cleared =
                screen.tutorial_ability_used &&
                registry.enemies.entities.empty();

            const float retry_x =
                trial_cleared ? cx - 155.f : cx;

            if (std::abs(x - retry_x) <= 140.f) {
                screen.active_menu = MenuState::AbilitySelection;
                return true;
            }

            if (trial_cleared &&
                std::abs(x - (cx + 155.f)) <= 140.f) {
                screen.active_menu = MenuState::TutorialStage6Complete;
                return true;
            }
        }

        // Basic combat: HP and score guides
        if (screen.tutorial_stage == TutorialStage::Stage3 &&
            (screen.tutorial_task == TutorialTask::Stage3InspectHP ||
            screen.tutorial_task == TutorialTask::Stage3InspectScore ||
            screen.tutorial_task == TutorialTask::Stage3ContactHit ||
            screen.tutorial_task == TutorialTask::Stage3BulletHit)) {

            screen.tutorial_task = TutorialTask::Stage3Combat;
            return true;
        }

        // Ability cooldown guides
        if (screen.tutorial_stage == TutorialStage::Stage4) {

            if (screen.tutorial_task == TutorialTask::InspectCooldown) {
                screen.tutorial_task = TutorialTask::UseAbility;
                return true;
            }

            if (screen.tutorial_task == TutorialTask::CooldownStarted) {
                screen.tutorial_task = TutorialTask::WaitCooldown;
                return true;
            }

            if (screen.tutorial_task == TutorialTask::CooldownReady) {
                screen.tutorial_task = TutorialTask::UseAbilityAgain;
                return true;
            }
        }

        // XP and level-up guides
        if (screen.tutorial_stage == TutorialStage::Stage5) {

            if (screen.tutorial_task == TutorialTask::Stage5InspectXP) {
                screen.tutorial_task = TutorialTask::Stage5EarnXP;
                return true;
            }

            if (screen.tutorial_task == TutorialTask::Stage5FirstKill) {
                screen.tutorial_task = TutorialTask::Stage5EarnXP;

                if (registry.players.has(player)) {
                    const Player& progress = registry.players.get(player);

                    if (progress.current_xp >= progress.xp_to_next_level)
                        screen.tutorial_task = TutorialTask::Stage5XPFull;
                }

                return true;
            }

            if (screen.tutorial_task == TutorialTask::Stage5XPFull) {

                if (registry.players.has(player)) {
                    Player& progress = registry.players.get(player);

                    if (progress.current_xp >= progress.xp_to_next_level) {
                        progress.current_xp -= progress.xp_to_next_level;
                        progress.level++;
                        progress.pending_stat_upgrades++;
                        progress.xp_to_next_level += 50;

                        screen.tutorial_task = TutorialTask::Stage5EarnXP;
                        screen.active_menu = MenuState::LevelUp;
                    }
                }

                return true;
            }

            if (screen.tutorial_task == TutorialTask::Stage5Review) {
                screen.tutorial_task = TutorialTask::Stage5PostUpgradeXP;
                return true;
            }

            if (screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP &&
                screen.tutorial_stage5_choice == StatUpgradeType::Health) {

                screen.tutorial_task = TutorialTask::Stage5PostUpgradeHP;
                return true;
            }

            if (screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ||
                screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP) {

                while (!registry.enemies.entities.empty())
                    registry.remove_all_components_of(
                        registry.enemies.entities.back());

                while (!registry.projectiles.entities.empty())
                    registry.remove_all_components_of(
                        registry.projectiles.entities.back());

                screen.tutorial_task = TutorialTask::Complete;
                screen.active_menu = MenuState::TutorialStage5Complete;

                return true;
            }
        }
    }

    // Structure unlock guide
    if (screen.active_menu == MenuState::TutorialStage6UnlockGuide) {

        for (Teleporter& gate : registry.teleporters.components) {
            if (gate.destination_area == AreaType::Structure2)
                gate.enabled = true;
        }

        screen.tutorial_task = TutorialTask::Stage6FindNextEntrance;
        screen.active_menu = MenuState::TutorialStage6EntranceGuide;

        return true;
    }

    // Structure entrance guide
    if (screen.active_menu == MenuState::TutorialStage6EntranceGuide) {
        screen.active_menu = MenuState::None;
        return true;
    }
    // Weapon selection controls
    if (screen.active_menu == MenuState::TutorialWeaponSelection) {

        for (int i = 0; i < static_cast<int>(WeaponType::COUNT); ++i) {
            const vec2 c = weaponCardCenter(i);

            if (std::abs(x - c.x) <= 170.f &&
                std::abs(y - c.y) <= 70.f) {

                screen.tutorial_weapon_preview =
                    static_cast<WeaponType>(i);

                return true;
            }
        }

        const vec2 equip = weaponEquipCenter();

        if (std::abs(x - equip.x) <= 150.f &&
            std::abs(y - equip.y) <= 35.f) {

            equipPracticeWeapon(screen, player);
        }

        return true;
    }
    if (screen.active_menu != MenuState::TutorialChoice &&
        screen.active_menu != MenuState::TutorialIntro &&
        screen.active_menu != MenuState::TutorialShootIntro &&
        screen.active_menu != MenuState::TutorialEnemyIntro &&
        screen.active_menu != MenuState::TutorialStage3Choice &&
        screen.active_menu != MenuState::TutorialStage3Retry &&
        screen.active_menu != MenuState::TutorialCombatComplete &&
        screen.active_menu != MenuState::TutorialStage4Intro &&
        screen.active_menu != MenuState::TutorialStage4Complete &&
        screen.active_menu != MenuState::TutorialStage5Intro &&
        screen.active_menu != MenuState::TutorialStage5Complete &&
        screen.active_menu != MenuState::TutorialStage6Intro &&
        screen.active_menu != MenuState::TutorialStage6Complete &&
        screen.active_menu != MenuState::TutorialBehaviorIntro &&
        screen.active_menu != MenuState::TutorialBehaviorResult)
        return false;

    const float cx = window_width_px / 2.f;
    const float cy = window_height_px / 2.f;

    // The tutorial choice buttons sit slightly higher than the instruction buttons.
    const float button_top = cy +
        ((screen.active_menu == MenuState::TutorialChoice ||
            screen.active_menu == MenuState::TutorialStage3Choice ||
            screen.active_menu == MenuState::TutorialStage3Retry ||
            screen.active_menu == MenuState::TutorialStage4Complete ||
            screen.active_menu == MenuState::TutorialStage5Complete) ? 20.f : 40.f);
    if (y < button_top || y > button_top + 80.f)
        return true;

    const bool start_button =
        x >= cx - 320.f && x <= cx - 20.f;

    const bool skip_button =
        x >= cx + 20.f && x <= cx + 320.f;

    const bool centered_start_button =
        x >= cx - 150.f && x <= cx + 150.f;

    // Stage 4 completion buttons
    if (screen.active_menu == MenuState::TutorialStage4Complete) {
        if (start_button) {
            screen.tutorial_stage = TutorialStage::Stage6;
            screen.tutorial_task = TutorialTask::Inactive;
            screen.active_menu = MenuState::TutorialStage6Intro;
        }
        else if (skip_button) {
            startStage4(screen, player, renderer);
        }

        return true;
    }

    // Enemy behavior intro starts the first task, the completion dialog continues to the map
    if (screen.active_menu == MenuState::TutorialBehaviorIntro) {
        if (centered_start_button)
            screen.active_menu = MenuState::None;

        return true;
    }

    if (screen.active_menu == MenuState::TutorialBehaviorResult) {
        if (centered_start_button)
            advanceBehaviorResult(screen, player, renderer);

        return true;
    }

    // Start Stage 5 XP instructions
    if (screen.active_menu == MenuState::TutorialStage5Intro) {
        if (centered_start_button) {
            screen.tutorial_task = TutorialTask::Stage5InspectXP;
            screen.active_menu = MenuState::None;
        }

        return true;
    }

    // Stage 5 completion buttons
    if (screen.active_menu == MenuState::TutorialStage5Complete) {
        if (start_button) {
            screen.tutorial_stage = TutorialStage::MapPractice;
            screen.tutorial_task = TutorialTask::Inactive;
            screen.active_menu = MenuState::TutorialMapIntro;
        }
        else if (skip_button) {
            startStage5(screen, player, renderer);
        }

        return true;
    }

    // Return from the Stage 6 placeholder
    if (screen.active_menu == MenuState::TutorialStage6Intro) {
        if (centered_start_button)
            startStage6(screen, player, renderer);

        return true;
    }

    // Continue to Preparation after finishing Stage 6
    if (screen.active_menu == MenuState::TutorialStage6Complete) {
        if (centered_start_button) {
            screen.tutorial_task = TutorialTask::Complete;
            screen.active_menu = MenuState::None;
        }

        return true;
    }

    // Start Stage 4
    if (screen.active_menu == MenuState::TutorialStage4Intro) {
        if (centered_start_button)
            screen.active_menu = MenuState::TutorialAbilitySelection;

        return true;
    }

    if (screen.active_menu == MenuState::TutorialShootIntro) {
        if (centered_start_button)
            screen.active_menu = MenuState::None;

        return true;
    }

    if (screen.active_menu == MenuState::TutorialEnemyIntro) {
        if (start_button)
            screen.active_menu = MenuState::None;
        else if (skip_button)
            startStage1(screen, player, renderer);

        return true;
    }

    if (screen.active_menu == MenuState::TutorialStage3Choice ||
    screen.active_menu == MenuState::TutorialStage3Retry) {
        if (start_button)
            startStage3(screen, player, renderer);
        else if (skip_button)
            screen.active_menu = MenuState::StartMenu;

        return true;
    }

    if (screen.active_menu == MenuState::TutorialChoice) {

        // YES opens the Stage 1 introduction
        if (start_button)
            screen.active_menu = MenuState::TutorialIntro;

        // SKIP proceeds to preparation
        else if (skip_button)
            screen.active_menu = MenuState::Preparation;
    }
    else if (screen.active_menu == MenuState::TutorialIntro) {

        // Combined combat and level-up practice
        if (centered_start_button)
            startStage3(screen, player, renderer);
    }

    return true;
}

// Handle tutorial keyboard input
bool TutorialSystem::handleKey(
    ScreenState& screen,
    int key,
    int action,
	Entity player,
	RenderSystem& renderer
)
{
    // SPACE skips the current tutorial stage once per key press
    if (action == GLFW_PRESS &&
        key == GLFW_KEY_SPACE &&
        canSkip(screen)) {

        skipCurrentStage(screen, player, renderer);
        return true;
    }

    // Map practice uses the existing full map menu
    if (screen.tutorial_stage == TutorialStage::MapPractice) {
        if (action == GLFW_PRESS) {
            if (screen.active_menu == MenuState::TutorialMapIntro) {
                if (key == GLFW_KEY_M)
                    screen.active_menu = MenuState::Map;
                else if (key == GLFW_KEY_ESCAPE)
                    screen.active_menu = MenuState::StartMenu;
            }
            else if (screen.active_menu == MenuState::Map &&
                    (key == GLFW_KEY_M || key == GLFW_KEY_ESCAPE)) {
                startWeaponPractice(screen, player, renderer);
            }
        }

        return true;
    }

    // Continue from combat completion
    if (screen.active_menu == MenuState::TutorialCombatComplete) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER ||
                key == GLFW_KEY_KP_ENTER) {

                startEnemyBehavior(screen, player, renderer);
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    // Enemy behavior intro and completion dialogs
    if (screen.active_menu == MenuState::TutorialBehaviorIntro ||
        screen.active_menu == MenuState::TutorialBehaviorResult) {

        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
                if (screen.active_menu == MenuState::TutorialBehaviorIntro) {
                    screen.active_menu = MenuState::None;
                }
                else {
                    advanceBehaviorResult(screen, player, renderer);
                }
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    // Handle controls while the weapon swap guide is open
    if (screen.active_menu == MenuState::TutorialWeaponSwapGuide) {

        if (action == GLFW_PRESS) {

            if (key == GLFW_KEY_Q) {
                weapon_system.cycleWeapon(player);
                screen.active_menu = MenuState::None;
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    // Allow the player to skip weapon practice
    if (screen.tutorial_stage == TutorialStage::WeaponPractice &&
        (screen.active_menu == MenuState::TutorialWeaponSelection ||
        screen.active_menu == MenuState::None)) {

        if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {

            screen.active_menu = MenuState::StartMenu;

            return true;
        }

        // Block gameplay keys while selecting a weapon
        if (screen.active_menu == MenuState::TutorialWeaponSelection)
            return true;
    }

    // Continue Stage 3 after each HP explanation
    // Block gameplay keyboard input during tutorial explanations
    const bool stage3_guide =
        screen.tutorial_stage == TutorialStage::Stage3 &&
        (screen.tutorial_task == TutorialTask::Stage3InspectHP ||
        screen.tutorial_task == TutorialTask::Stage3InspectScore ||
        screen.tutorial_task == TutorialTask::Stage3ContactHit ||
        screen.tutorial_task == TutorialTask::Stage3BulletHit);

    const bool stage4_guide =
        screen.tutorial_stage == TutorialStage::Stage4 &&
        (screen.tutorial_task == TutorialTask::InspectCooldown ||
        screen.tutorial_task == TutorialTask::CooldownStarted ||
        screen.tutorial_task == TutorialTask::CooldownReady);

    const bool stage5_guide =
        screen.tutorial_stage == TutorialStage::Stage5 &&
        (screen.tutorial_task == TutorialTask::Stage5InspectXP ||
        screen.tutorial_task == TutorialTask::Stage5FirstKill ||
        screen.tutorial_task == TutorialTask::Stage5XPFull ||
        screen.tutorial_task == TutorialTask::Stage5Review ||
        screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ||
        screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP ||
        screen.tutorial_task == TutorialTask::Stage5SecondWave);

    if (screen.active_menu == MenuState::None &&
        (stage3_guide || stage4_guide || stage5_guide)) {

        if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE)
            screen.active_menu = MenuState::StartMenu;

        return true;
    }

    // Leave Stage 5 gameplay with ESC
    if (screen.tutorial_stage == TutorialStage::Stage5 &&
        screen.tutorial_task == TutorialTask::Stage5EarnXP &&
        screen.active_menu == MenuState::None &&
        action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {

        screen.active_menu = MenuState::StartMenu;
        return true;
    }

    if (screen.active_menu == MenuState::TutorialStage3Choice ||
        screen.active_menu == MenuState::TutorialStage3Retry) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)
                startStage3(screen, player, renderer);
            else if (key == GLFW_KEY_ESCAPE) {
                // for stage 2 exit
                // screen.tutorial_stage = TutorialStage::Inactive;
                // screen.tutorial_task = TutorialTask::Inactive;
                // screen.tutorial_kills = 0;
                // screen.tutorial_countdown_ms = 0.f;
                // screen.tutorial_complete_ms = 0.f;
                screen.active_menu = MenuState::StartMenu;
            }
        }
        return true;
    }
    
    if (screen.active_menu == MenuState::TutorialChoice) {

        // Return to Start Menu
        if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {
            screen.active_menu = MenuState::StartMenu;
        }

        return true;
    }

    if (screen.active_menu == MenuState::TutorialIntro) {

        if (action == GLFW_PRESS) {

            // Return to tutorial choice
            if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::TutorialChoice;
            }

            // Start tutorial gameplay
            else if (key == GLFW_KEY_ENTER ||
                    key == GLFW_KEY_KP_ENTER) {
                startStage3(screen, player, renderer);
            }
        }

        return true;
    }

    // Stage 4 intro controls
    if (screen.active_menu == MenuState::TutorialStage4Intro) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)
                screen.active_menu = MenuState::TutorialAbilitySelection;
            else if (key == GLFW_KEY_ESCAPE)
                screen.active_menu = MenuState::StartMenu;
        }

        return true;
    }

    // Start Stage 5 from the intro
    if (screen.active_menu == MenuState::TutorialStage5Intro) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER) {
                screen.tutorial_task = TutorialTask::Stage5InspectXP;
                screen.active_menu = MenuState::None;
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    // Unlock Structure 2 after the explanation
    if (screen.active_menu == MenuState::TutorialStage6UnlockGuide) {

        if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE)
            screen.active_menu = MenuState::StartMenu;

        return true;
    }

    // Finish all tutorials
    if (screen.active_menu == MenuState::TutorialStage6Complete) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER) {
                screen.tutorial_task = TutorialTask::Complete;
                screen.active_menu = MenuState::None;
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    // Stage 6 intro and entrance guide
    if (screen.active_menu == MenuState::TutorialStage6Intro ||
        screen.active_menu == MenuState::TutorialStage6EntranceGuide) {

        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::StartMenu;
            }
            else if (screen.active_menu == MenuState::TutorialStage6Intro &&
                (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)){   
                startStage6(screen, player, renderer);
            }

        }
        return true;
    }

    // Exit Stage 4 completion or Stage 5 intro
    if (screen.active_menu == MenuState::TutorialStage4Complete ||
        screen.active_menu == MenuState::TutorialStage5Intro ||
        screen.active_menu == MenuState::TutorialStage5Complete) {

        if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE)
            screen.active_menu = MenuState::StartMenu;

        return true;
    }

    // Handle shooting tutorial popup
    if (screen.active_menu == MenuState::TutorialShootIntro) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER ||
                key == GLFW_KEY_KP_ENTER) {
                screen.active_menu = MenuState::None;
            }
            else if (key == GLFW_KEY_ESCAPE) {
                screen.active_menu = MenuState::TutorialIntro;
            }
        }

        return true;
    }

    if (screen.active_menu == MenuState::TutorialEnemyIntro) {
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_ENTER ||
                key == GLFW_KEY_KP_ENTER) {
                screen.active_menu = MenuState::None;
            }
            else if (key == GLFW_KEY_ESCAPE) {
                // fix stage 1 exit
                // screen.tutorial_stage = TutorialStage::Inactive;
                // screen.tutorial_task = TutorialTask::Inactive;
                // screen.tutorial_kills = 0;
                // screen.tutorial_countdown_ms = 0.f;
                // screen.tutorial_complete_ms = 0.f;
                screen.active_menu = MenuState::StartMenu;
            }
        }

        return true;
    }

    return false;
}

bool TutorialSystem::canPlayerShoot(const ScreenState& screen) const
{
	// Enemy behavior practice only lets the player shoot in the shooting task.
	if (screen.tutorial_stage == TutorialStage::EnemyBehavior)
		return screen.tutorial_task == TutorialTask::BehaviorShoot ||
			screen.tutorial_task == TutorialTask::BehaviorShootDone;

	return screen.tutorial_stage != TutorialStage::Stage1 ||
		screen.tutorial_task == TutorialTask::Shoot;
}

float TutorialSystem::playerMinY(const ScreenState& screen)
{
	// Stage 1 and 2 and the empty enemy behavior arenas have an instruction panel across the top.
	const bool empty_behavior_arena =
		screen.tutorial_stage == TutorialStage::EnemyBehavior &&
		screen.tutorial_task != TutorialTask::BehaviorHide &&
		screen.tutorial_task != TutorialTask::BehaviorHideDone;

	return (screen.tutorial_stage == TutorialStage::Stage1 ||
		screen.tutorial_stage == TutorialStage::Stage2 ||
		empty_behavior_arena) ? 160.f : 65.f;
}


TutorialUpdateResult TutorialSystem::step(
	ScreenState& screen,
	Entity player,
	RenderSystem& renderer,
	float elapsed_ms
)
{
    // Complete weapon practice after defeating three enemies
    if (screen.tutorial_stage == TutorialStage::WeaponPractice &&
        screen.tutorial_task == TutorialTask::WeaponCombat &&
        screen.tutorial_weapon_kills >= 3) {

        finishWeaponPractice(screen, player, renderer);

        return TutorialUpdateResult::CompletionInProgress;
    }

    // Return to Preparation after completing Stage 6
    if (screen.tutorial_stage == TutorialStage::Stage6 &&
        screen.tutorial_task == TutorialTask::Complete) {
        return TutorialUpdateResult::Finished;
        }

	if (screen.tutorial_stage == TutorialStage::Stage2 &&
        screen.tutorial_task == TutorialTask::Complete) {
		screen.tutorial_complete_ms = std::max(
			0.f,
			screen.tutorial_complete_ms - elapsed_ms
		);
		if (screen.tutorial_complete_ms <= 0.f) {
            screen.tutorial_task = TutorialTask::Inactive;
            screen.active_menu = MenuState::TutorialStage3Choice;
        }

		return TutorialUpdateResult::CompletionInProgress;
	}

	updatePracticeArena(screen, player);

	if (screen.tutorial_stage == TutorialStage::EnemyBehavior) {
		updateEnemyBehavior(screen, player, renderer, elapsed_ms);
		return TutorialUpdateResult::Running;
	}

    // Replace the outside area with a small Structure 1 battle
    if (screen.tutorial_stage == TutorialStage::Stage6 &&
        registry.areaStates.has(player) &&
        ((screen.tutorial_task == TutorialTask::Stage6FindEntrance &&
        registry.areaStates.get(player).current == AreaType::Structure1) ||
        (screen.tutorial_task == TutorialTask::Stage6FindNextEntrance &&
        registry.areaStates.get(player).current == AreaType::Structure2))) {

        const bool second_room =
            registry.areaStates.get(player).current == AreaType::Structure2;

		const Entity blaster = registry.players.get(player).blaster_sprite;

		for (int i = (int)registry.motions.entities.size() - 1; i >= 0; --i) {
			const Entity entity = registry.motions.entities[i];

			if (entity != player && entity != blaster)
				registry.remove_all_components_of(entity);
		}

		Motion& motion = registry.motions.get(player);
		motion.position = practiceCenter();
		motion.velocity = { 0.f, 0.f };
		renderer.setCameraPosition(motion.position);

        // Remove leftover weapon recoil when entering the room
        if (registry.knockbacks.has(player))
            registry.knockbacks.get(player).velocity = vec2(0.f);

        // Rebuild collision grid for the practice room
        spatial_grid.clear();
        spatial_grid.registerEntity(player, EntityType::Dynamic);

		// Create the Structure 1 practice room
		const vec2 center = practiceCenter();

		// Match the normal Structure 1 room
		const float room_size = map_generation::structure_room_size;
		const float wall_thickness = 1000.f;
		const float wall_offset = room_size / 2.f + wall_thickness / 2.f;
		const float wall_length = room_size + 2.f * wall_thickness;

		// Use the same theme-dependent structure floor as normal gameplay.
		createTiledFloor(
			center,
			{ room_size, room_size },
			TEXTURE_ASSET_ID::FLOOR_STEEL
		);

        // Create room boundaries without changing collision geometry.
        const auto createRoomBoundary = [&](
            vec2 position, vec2 size)
            {
                const Entity wall = createWall(position, size);

                // Match the Food Planet environment's warm palette.
                if (visual_theme::isFoodPlanet()) {

                    registry.colors.get(wall) =
                        vec3(0.24f, 0.17f, 0.11f);
                }
            };

        createRoomBoundary(
            { center.x, center.y - wall_offset },
            { wall_length, wall_thickness }
        );

        createRoomBoundary(
            { center.x, center.y + wall_offset },
            { wall_length, wall_thickness }
        );

        createRoomBoundary(
            { center.x - wall_offset, center.y },
            { wall_thickness, wall_length }
        );

        createRoomBoundary(
            { center.x + wall_offset, center.y },
            { wall_thickness, wall_length }
        );

        // Create the exit using the active visual theme.
        if (visual_theme::isFoodPlanet()) {

            Entity exit = createTeleportBlock(
                center,
                {
                    map_generation::tile_size * 2.f,
                    map_generation::tile_size
                },
                center + (second_room
                    ? vec2(220.f, 205.f)
                    : vec2(170.f, 195.f)),
                AreaType::Overworld,
                false
            );

            registry.teleporters.get(exit).source_area =
                second_room
                ? AreaType::Structure2
                : AreaType::Structure1;
        }
        else {

            // Classic retains its original two exit tiles.
            for (float offset : {
                -map_generation::tile_size / 2.f,
                    map_generation::tile_size / 2.f
            }) {

                Entity exit = createTeleportBlock(
                    center + vec2(offset, 0.f),
                    vec2(map_generation::tile_size),
                    center + (second_room
                        ? vec2(220.f, 205.f)
                        : vec2(170.f, 195.f)),
                    AreaType::Overworld,
                    false
                );

                registry.teleporters.get(exit).source_area =
                    second_room
                    ? AreaType::Structure2
                    : AreaType::Structure1;
            }
        }

        if (second_room) {
            screen.tutorial_task = TutorialTask::Stage6AbilityCombat;
            screen.tutorial_ability_used = false;
            screen.active_menu = MenuState::AbilitySelection;

            return TutorialUpdateResult::CompletionInProgress;
        }
        else {

            Entity enemy = createBasicEnemy(center + vec2(0.f, -200.f));

            Stats& enemy_stats = registry.stats.get(enemy);
            enemy_stats.max_health = 10.f;
            enemy_stats.move_speed = 0.f;
            enemy_stats.contact_damage = 0.f;

            registry.healths.get(enemy).current_hp = 10.f;

            screen.tutorial_task = TutorialTask::Stage6ClearRoom;
        }
    }

    // Spawn reward after the enemy are defeated
    if (screen.tutorial_stage == TutorialStage::Stage6 &&
        screen.tutorial_task == TutorialTask::Stage6ClearRoom &&
        registry.enemies.entities.empty()) {

		createUpgradeDrop(
			practiceCenter() + vec2(0.f, -140.f),
			UpgradeDropType::Ability
		);

		screen.tutorial_task = TutorialTask::Stage6CollectReward;
	}


    // Unlock the Structure 2 exits after completing the ability trial
    if (screen.is_tutorial_ability_trial() &&
        registry.areaStates.has(player)) {

        const AreaType current_area =
            registry.areaStates.get(player).current;

        const bool trial_cleared =
            screen.tutorial_ability_used &&
            registry.enemies.entities.empty();

        if (trial_cleared) {

            // The player has used the green exit
            if (current_area == AreaType::Overworld) {
                screen.active_menu = MenuState::TutorialStage6Complete;
                return TutorialUpdateResult::CompletionInProgress;
            }

            // Unlock only the exits belonging to Structure 2
            if (current_area == AreaType::Structure2) {
                for (Teleporter& gate : registry.teleporters.components) {
                    if (gate.source_area == AreaType::Structure2 &&
                        gate.destination_area == AreaType::Overworld) {

                        gate.enabled = true;
                    }
                }
            }
        }
    }

    // Rebuild the outside area after leaving Structure 1
    if (screen.tutorial_stage == TutorialStage::Stage6 &&
        screen.tutorial_task == TutorialTask::Stage6FindExit &&
        registry.areaStates.has(player) &&
        registry.areaStates.get(player).current == AreaType::Overworld) {

		startStage6NextStructure(screen, player, renderer);
		return TutorialUpdateResult::Running;
	}

    if (screen.tutorial_stage == TutorialStage::Stage4 &&
        screen.tutorial_enemy_health_highlight_ms > 0.f) {
        screen.tutorial_enemy_health_highlight_ms = std::max(
            0.f,
            screen.tutorial_enemy_health_highlight_ms - elapsed_ms
        );
    }

	// Update each enemy's HP highlight timer
	if (screen.tutorial_stage == TutorialStage::Stage4) {
		for (Entity enemy : registry.enemies.entities) {
			Enemy& enemy_data = registry.enemies.get(enemy);

			enemy_data.tutorial_hp_highlight_ms = std::max(
				0.f,
				enemy_data.tutorial_hp_highlight_ms - elapsed_ms
			);
		}
	}

	// Start wave 2 as soon as all 10 enemies in wave 1 are defeated
	if (screen.tutorial_stage == TutorialStage::Stage4 &&
		screen.tutorial_stage4_wave == 1 &&
		screen.tutorial_stage4_kills >= 10) {

		spawnStage4Wave();
		screen.tutorial_stage4_wave = 2;
	}

	// Show cooldown instructions 5 seconds after the first use
	if (screen.tutorial_stage == TutorialStage::Stage4 &&
		screen.tutorial_task == TutorialTask::AfterFirstUse) {

		screen.tutorial_stage4_post_use_ms = std::max(
			0.f,
			screen.tutorial_stage4_post_use_ms - elapsed_ms
		);

		if (screen.tutorial_stage4_post_use_ms <= 0.f) {
			// Continue cooldown automatically if all enemies are defeated
			screen.tutorial_task =
				screen.tutorial_stage4_kills >= 20
				? TutorialTask::WaitCooldown
				: TutorialTask::CooldownStarted;
		}
	}

	// Finish after two ability uses and 20 enemy kills
	if (screen.tutorial_stage == TutorialStage::Stage4 &&
		screen.tutorial_task == TutorialTask::ClearWave2 &&
		screen.tutorial_stage4_wave == 2 &&
		screen.tutorial_stage4_kills >= 20 &&
		screen.tutorial_stage4_ability_uses >= 2) {

		// Clear effects before showing the completion menu
		while (!registry.projectiles.entities.empty())
			registry.remove_all_components_of(
				registry.projectiles.entities.back());

		while (!registry.shockwaves.entities.empty())
			registry.remove_all_components_of(
				registry.shockwaves.entities.back());
		while (!registry.fireZones.entities.empty())
			registry.remove_all_components_of(
				registry.fireZones.entities.back());

		screen.tutorial_task = TutorialTask::Complete;
		screen.active_menu = MenuState::TutorialStage4Complete;
	}

	// Wait until the selected ability is ready again
	if (screen.tutorial_stage == TutorialStage::Stage4 &&
		screen.tutorial_task == TutorialTask::WaitCooldown) {

		const Ability* ability = nullptr;

		if (registry.shieldAbilities.has(player))
			ability = &registry.shieldAbilities.get(player);
		else if (registry.rageAbilities.has(player))
			ability = &registry.rageAbilities.get(player);
		else if (registry.bigBulletAbilities.has(player))
			ability = &registry.bigBulletAbilities.get(player);
		else if (registry.shockwaveAbilities.has(player))
			ability = &registry.shockwaveAbilities.get(player);
		else if (registry.fireZoneAbilities.has(player))
			ability = &registry.fireZoneAbilities.get(player);

		if (ability && ability->cooldown_remaining_ms <= 0.f)
			screen.tutorial_task = TutorialTask::CooldownReady;
	}

	if (screen.tutorial_stage == TutorialStage::Stage1 &&
		screen.tutorial_task == TutorialTask::Countdown) {
		startStage3(screen, player, renderer);
	}

	return TutorialUpdateResult::Running;
}

// Start Stage 1
void TutorialSystem::startStage1(
	ScreenState& screen,
	Entity player,
	RenderSystem& renderer
)
{
	if (!registry.motions.has(player) || !registry.players.has(player))
		return;


	const Entity blaster = registry.players.get(player).blaster_sprite;

	for (int i = (int)registry.motions.entities.size() - 1;
		i >= 0; --i) {

		Entity entity = registry.motions.entities[i];

		if (entity != player && entity != blaster)
			registry.remove_all_components_of(entity);
	}

	// Reset player position
	Motion& motion = registry.motions.get(player);
	motion.position = {
		window_width_px / 2.f,
		window_height_px / 2.f
	};
	motion.velocity = { 0.f, 0.f };
	motion.angle = 0.f;

	renderer.setCameraPosition(motion.position);

	// Clear collision data from the previous arena
	spatial_grid.clear();
	spatial_grid.registerEntity(player, EntityType::Dynamic);

	// Reset tutorial progress
	movement_done = { false, false, false, false };
	aim_start = { 0.f, 0.f };

	screen.tutorial_stage = TutorialStage::Stage1;
	screen.tutorial_task = TutorialTask::Move;
	screen.tutorial_move_count = 0;
	screen.tutorial_countdown_ms = 0.f;
	screen.tutorial_complete_ms = 0.f;
	screen.active_menu = MenuState::None;

    // Make practice bullets easier to see
    // Back to normal bullets size
    if (registry.stats.has(player))
    //  registry.stats.get(player).bullet_size = 20.f;
        registry.stats.get(player).bullet_size = 12.f;
	if (Weapon* active_weapon = weapon_system.getActiveWeapon(player))
		active_weapon->cooldown_ms = 0.f;
	if (registry.healths.has(player))
		registry.healths.get(player).regen_suppression_remaining_ms = 0.f;
}

// Keep the player inside the tutorial arena and update Stage 1 tasks.
void TutorialSystem::updatePracticeArena(ScreenState& screen, Entity player)
{
	// Limit Stage 6 only when outside the structure
	const bool stage6_outside =
		screen.tutorial_stage == TutorialStage::Stage6 &&
		registry.areaStates.has(player) &&
		registry.areaStates.get(player).current == AreaType::Overworld;

    if ((screen.tutorial_stage != TutorialStage::Stage1 &&
         screen.tutorial_stage != TutorialStage::Stage2 &&
         screen.tutorial_stage != TutorialStage::Stage3 &&
         screen.tutorial_stage != TutorialStage::Stage4 &&
         screen.tutorial_stage != TutorialStage::Stage5 &&
         screen.tutorial_stage != TutorialStage::WeaponPractice &&
         screen.tutorial_stage != TutorialStage::EnemyBehavior &&
        !stage6_outside) ||
        !registry.motions.has(player))
        return;

	Motion& motion = registry.motions.get(player);

	// Keep the player inside the practice room
	motion.position.x = glm::clamp(
		motion.position.x, 65.f, window_width_px - 65.f
	);

	// motion.position.y = glm::clamp(
	//     motion.position.y, 160.f, window_height_px - 65.f
	// );

	// Expand the player moving area
	motion.position.y = glm::clamp(
		motion.position.y,
		playerMinY(screen),
		window_height_px - 65.f
	);

    // Keep Stage 3 enemies inside the same arena bounds
    if (screen.tutorial_stage == TutorialStage::Stage3 ||
        screen.tutorial_stage == TutorialStage::Stage4 ||
        screen.tutorial_stage == TutorialStage::Stage5 ||
        screen.tutorial_stage == TutorialStage::WeaponPractice ||
        screen.tutorial_stage == TutorialStage::EnemyBehavior) {
        for (Entity enemy : registry.enemies.entities) {
            if (!registry.motions.has(enemy))
                continue;

			Motion& enemy_motion = registry.motions.get(enemy);
			enemy_motion.position.x = glm::clamp(
				enemy_motion.position.x, 65.f, window_width_px - 65.f);
			enemy_motion.position.y = glm::clamp(
				enemy_motion.position.y, 65.f, window_height_px - 65.f);
		}
	}


	// Stage 2 shares Stage 1's arena bounds but has no movement objectives.
	if (screen.tutorial_stage != TutorialStage::Stage1)
		return;

	if (screen.tutorial_task == TutorialTask::Move &&
		glm::distance(motion.position, movementTarget()) <= 43.f) {

		screen.tutorial_move_count = 1;
		motion.velocity = { 0.f, 0.f };

		// Spawn one stationary enemy for continuous shooting practice
		Entity enemy = createBasicEnemy(
			practiceCenter() + vec2(100.f, -30.f)
		);

		Stats& enemy_stats = registry.stats.get(enemy);
		enemy_stats.move_speed = 0.f;
		enemy_stats.contact_damage = 0.f;
		enemy_stats.max_health = 30.f;

		registry.healths.get(enemy).current_hp = 30.f;
		registry.enemies.get(enemy).xp_reward = 0;

		screen.tutorial_task = TutorialTask::Shoot;
		screen.active_menu = MenuState::TutorialShootIntro;
	}
}

// Start Stage 2
void TutorialSystem::startStage2(
	ScreenState& screen,
	Entity player,
	RenderSystem& renderer
)
{
	if (!registry.motions.has(player) ||
		!registry.healths.has(player) ||
		!registry.stats.has(player))
		return;

	// Clear old enemies
	while (!registry.enemies.entities.empty()) {
		Entity enemy = registry.enemies.entities.back();
		registry.remove_all_components_of(enemy);
	}

	// Clear old bullets
	while (!registry.projectiles.entities.empty()) {
		Entity bullet = registry.projectiles.entities.back();
		registry.remove_all_components_of(bullet);
	}

	// Clear tutorial walls
	while (!registry.walls.entities.empty())
		registry.remove_all_components_of(registry.walls.entities.back());

	// Removed walls stay registered in the grid, so rebuild it.
	spatial_grid.clear();

	// Reset player position
	const vec2 center = {
		window_width_px / 2.f,
		window_height_px / 2.f
	};

	Motion& motion = registry.motions.get(player);
	motion.position = center;
	motion.velocity = { 0.f, 0.f };
	motion.angle = 0.f;
	spatial_grid.registerEntity(player, EntityType::Dynamic);

	renderer.setCameraPosition(center);

	// Restore player health
	registry.healths.get(player).current_hp =
		registry.stats.get(player).max_health;

	// Reset the equipped weapon's cooldown.
	if (Weapon* active_weapon = weapon_system.getActiveWeapon(player)) {
		active_weapon->cooldown_ms = 0.f;
	}

	// Reset tutorial progress
	screen.tutorial_stage = TutorialStage::Stage2;
	screen.tutorial_task = TutorialTask::Inactive;
	screen.tutorial_kills = 0;
	screen.tutorial_countdown_ms = 0.f;
	screen.tutorial_complete_ms = 0.f;
	// screen.active_menu = MenuState::None;
	screen.active_menu = MenuState::TutorialEnemyIntro;

	// Restore normal bullet size
	registry.stats.get(player).bullet_size = 12.f;

	// Set enemy positions
	const vec2 offsets[3] = {
		{ -220.f, -125.f },
		{ 230.f, -40.f },
		{ 0.f, 185.f }
	};

	// Spawn three training enemies
	for (const vec2& offset : offsets) {
		Entity enemy = createBasicEnemy(center + offset);

		Stats& stats = registry.stats.get(enemy);

		// Keep enemies stationary
		stats.move_speed = 0.f;

		// Disable enemy damage
		stats.contact_damage = 0.f;
	}
}

// Start Stage 3 combat practice
void TutorialSystem::startStage3(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
    if (!registry.motions.has(player) ||
        !registry.healths.has(player) || 
        !registry.stats.has(player) ||
        !registry.players.has(player))
        return;

    startStage1(screen, player, renderer);

    // Reset XP and level-up progress
    Player& progress = registry.players.get(player);
    progress.level = 1;
    progress.current_xp = 0;
    progress.xp_to_next_level = 100;
    progress.pending_stat_upgrades = 0;

    screen.stat_choices.fill(StatUpgradeType::COUNT);
    screen.tutorial_stage5_choice = StatUpgradeType::COUNT;

    if (registry.knockbacks.has(player))
        registry.knockbacks.get(player).velocity = vec2(0.f);

	// Snap the arena centre to the middle of the nearest spatial grid cell so each 50x50 wall
	// (placed at multiples of 50 from the centre) occupies exactly one cell.
	const float cell = map_generation::tile_size;
	const vec2 raw_center = practiceCenter();
	const vec2 center = {
		std::floor(raw_center.x / cell) * cell + cell / 2.f,
		std::floor(raw_center.y / cell) * cell + cell / 2.f
	};

	Motion& motion = registry.motions.get(player);
	motion.position = center;
	motion.velocity = { 0.f, 0.f };
	motion.angle = 0.f;
	spatial_grid.clear();
	spatial_grid.registerEntity(player, EntityType::Dynamic);
	renderer.setCameraPosition(center);

	registry.healths.get(player).current_hp =
		registry.stats.get(player).max_health;

	// Reset the equipped weapon's cooldown using the weapon inventory.
	if (Weapon* active_weapon = weapon_system.getActiveWeapon(player))
		active_weapon->cooldown_ms = 0.f;

	screen.tutorial_stage = TutorialStage::Stage3;
	screen.tutorial_task = TutorialTask::Stage3InspectHP;

	screen.tutorial_stage3_contact_seen = false;
	screen.tutorial_stage3_bullet_seen = false;
	screen.tutorial_stage3_lost_hp = 0.f;
	screen.tutorial_kills = 0;
	screen.tutorial_complete_ms = 0.f;
	screen.active_menu = MenuState::None;

    // Create bracket-shaped walls for the Stage 3 arena
    createBracketArenaWalls(center);

    // Spawn two enemies with 50 XP each
    Entity basic = createBasicEnemy(
        center + vec2(-260.f, -40.f)
    );

    Entity ranged = createRangedEnemy(
        center + vec2(260.f, -40.f)
    );

    for (Entity enemy : {basic, ranged}) {
        Enemy& data = registry.enemies.get(enemy);
        data.xp_reward = 50;
    }
}

// Spawn one wave of 10 moving enemies
void TutorialSystem::spawnStage4Wave()
{
	const vec2 center = practiceCenter();
	const vec2 offsets[10] = {
		{ -450.f, -200.f },
		{ -225.f, -200.f },
		{ 0.f, -200.f },
		{ 225.f, -200.f },
		{ 450.f, -200.f },

		{ -450.f, 200.f },
		{ -225.f, 200.f },
		{ 0.f, 200.f },
		{ 225.f, 200.f },
		{ 450.f, 200.f }
	};

	for (const vec2& offset : offsets) {
		Entity enemy = createBasicEnemy(center + offset);

		Stats& stats = registry.stats.get(enemy);
		stats.move_speed = 90.f;
		stats.contact_damage = 2.f;
		stats.max_health = 30.f;

		registry.healths.get(enemy).current_hp = 30.f;
	}
}

// Start Stage 4
// ability practice
void TutorialSystem::startStage4(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	if (!registry.motions.has(player) ||
		!registry.healths.has(player) || !registry.stats.has(player))
		return;

	// Clear enemies and bullets
	while (!registry.enemies.entities.empty())
		registry.remove_all_components_of(registry.enemies.entities.back());

	while (!registry.projectiles.entities.empty())
		registry.remove_all_components_of(registry.projectiles.entities.back());

	// Clear Stage 3 walls
	while (!registry.walls.entities.empty())
		registry.remove_all_components_of(registry.walls.entities.back());

	// Removed walls stay registered in the grid, so rebuild it.
	spatial_grid.clear();

	// Reset player position
	const vec2 center = practiceCenter();
	Motion& motion = registry.motions.get(player);
	motion.position = center;
	motion.velocity = { 0.f, 0.f };
	motion.angle = 0.f;
	spatial_grid.registerEntity(player, EntityType::Dynamic);

	renderer.setCameraPosition(center);

	// Restore player health
	registry.healths.get(player).current_hp =
		registry.stats.get(player).max_health;

	registry.stats.get(player).bullet_size = 12.f;

	// Reset the equipped weapon's cooldown.
	if (Weapon* active_weapon = weapon_system.getActiveWeapon(player))
		active_weapon->cooldown_ms = 0.f;

	// Spawn the first enemy wave
	spawnStage4Wave();

	// Reset Stage 4 progress
	screen.tutorial_stage = TutorialStage::Stage4;
	screen.tutorial_task = TutorialTask::Inactive;
	screen.tutorial_ability_index = 0;
	screen.tutorial_ability_used = false;

	// Reset successful ability uses
	screen.tutorial_stage4_ability_uses = 0;

	// Reset both enemy waves
	screen.tutorial_stage4_wave = 1;
	screen.tutorial_stage4_kills = 0;
	screen.tutorial_stage4_post_use_ms = 0.f;
	screen.tutorial_kills = 0;
	screen.tutorial_countdown_ms = 0.f;
	screen.tutorial_enemy_health_highlight_ms = 0.f;
	screen.tutorial_complete_ms = 0.f;

	// Open the existing ability selection menu
	screen.selected_ability = AbilityChoice::None;
	screen.preview_ability = AbilityChoice::None;
	screen.active_menu = MenuState::TutorialStage4Intro;
}

// Spawn 5 enemies for Stage 5 practice
void TutorialSystem::spawnStage5Wave(bool second_wave)
{
	// Clear leftover bullets before the second wave
	if (second_wave) {
		while (!registry.projectiles.entities.empty())
			registry.remove_all_components_of(
				registry.projectiles.entities.back());
	}

	const vec2 center = practiceCenter();

    const vec2 offsets[2] = {
        { -220.f, -120.f },
        { 220.f, -120.f }
    };

	for (const vec2& offset : offsets) {
		Entity enemy = createBasicEnemy(center + offset);

		Stats& enemy_stats = registry.stats.get(enemy);
		enemy_stats.move_speed = 80.f;

		// Let the second wave test upgraded health and damage
		enemy_stats.contact_damage = 2.f;
		enemy_stats.max_health = second_wave ? 24.f : 30.f;

        registry.healths.get(enemy).current_hp = enemy_stats.max_health;
        registry.enemies.get(enemy).xp_reward = 50;
    }
}

// Start weapon practice
void TutorialSystem::startWeaponPractice(
    ScreenState& screen, Entity player, RenderSystem& renderer)
{
    if (!registry.players.has(player) ||
        !registry.motions.has(player) ||
        !registry.stats.has(player) ||
        !registry.healths.has(player) ||
        weapon_system.getActiveWeapon(player) == nullptr)
        return;

    // Clear the previous practice arena
    startStage1(screen, player, renderer);

    // Restore player health
    registry.healths.get(player).current_hp =
        registry.stats.get(player).max_health;

    if (registry.knockbacks.has(player))
        registry.knockbacks.get(player).velocity = vec2(0.f);

    resetPracticeWeapon(player);

    screen.tutorial_stage = TutorialStage::WeaponPractice;
    screen.tutorial_task = TutorialTask::Inactive;

    screen.tutorial_weapon_preview = WeaponType::Gun;
    screen.tutorial_weapon_kills = 0;

    screen.active_menu = MenuState::TutorialWeaponSelection;
}


// Equip the selected weapon and begin combat
void TutorialSystem::equipPracticeWeapon(
    ScreenState& screen, Entity player)
{
    Weapon* active_weapon = weapon_system.getActiveWeapon(player);

    if (active_weapon == nullptr)
        return;

    Weapon& weapon = *active_weapon;
    weapon.type = screen.tutorial_weapon_preview;
    weapon.cooldown_ms = 0.f;

    const vec2 center = practiceCenter();

    // Spawn the other five weapons
    int slot = 0;

    for (int i = 0; i < static_cast<int>(WeaponType::COUNT); ++i) {

        const auto type = static_cast<WeaponType>(i);

        if (type == weapon.type)
            continue;

        createWeaponPickup(
            center + vec2((slot - 2) * 180.f, 230.f),
            type
        );

        ++slot;
    }

    // Spawn three practice enemies
    const vec2 offsets[] = {
        {-280.f, -200.f},
        {0.f, -240.f},
        {280.f, -200.f}
    };

    for (const vec2& offset : offsets) {

        const Entity enemy =
            createBasicEnemy(center + offset);

        registry.enemies.get(enemy).xp_reward = 0;

        Stats& stats = registry.stats.get(enemy);

        stats.move_speed = 65.f;
        stats.contact_damage = 2.f;
        stats.max_health = 30.f;

        registry.healths.get(enemy).current_hp =
            stats.max_health;
    }

    screen.tutorial_weapon_kills = 0;
    screen.tutorial_task = TutorialTask::WeaponCombat;
    screen.active_menu = MenuState::None;
}


// Complete or skip weapon practice
void TutorialSystem::finishWeaponPractice(
    ScreenState& screen, Entity player, RenderSystem& renderer)
{
    // Clear enemies, weapon pickups and bullets
    startStage1(screen, player, renderer);

    // Restore the default weapon
    resetPracticeWeapon(player);

    if (registry.knockbacks.has(player))
        registry.knockbacks.get(player).velocity = vec2(0.f);

    // Continue to ability practice
    startStage6(screen, player, renderer);
}

// Start Stage 5 XP and level-up practice
void TutorialSystem::startStage5(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	if (!registry.players.has(player) ||
		!registry.stats.has(player) ||
		!registry.healths.has(player) ||
		!registry.motions.has(player))
		return;

	// Clear the previous tutorial arena
	startStage1(screen, player, renderer);

	// Remove the equipped ability before starting Stage 5.
	registry.shieldAbilities.remove(player);
	registry.rageAbilities.remove(player);
	registry.bigBulletAbilities.remove(player);
	registry.shockwaveAbilities.remove(player);
	registry.fireZoneAbilities.remove(player);

	// Clear any remaining Fire Zone effects.
	while (!registry.fireZones.entities.empty())
		registry.remove_all_components_of(
			registry.fireZones.entities.back());

	// Restore starting player stats
	Stats& stats = registry.stats.get(player);
	stats = Stats{};
	stats.contact_damage = 0.f;
	stats.health_regen_ratio = Player::passive_health_regen_ratio;

	// The stats are back to their start values, so clear the level-up counts too.
	registry.players.get(player).upgrades.level.fill(0);

	registry.healths.get(player).current_hp = stats.max_health;

	// Reset XP and level-up progress
	Player& progress = registry.players.get(player);
	progress.level = 1;
	progress.current_xp = 0;
	progress.xp_to_next_level = 100;
	progress.pending_stat_upgrades = 0;

	screen.tutorial_stage = TutorialStage::Stage5;
	screen.tutorial_task = TutorialTask::Stage5InspectXP;
	screen.tutorial_stage5_choice = StatUpgradeType::COUNT;
	screen.stat_choices.fill(StatUpgradeType::COUNT);
	screen.tutorial_stage5_before = 0.f;
	screen.tutorial_stage5_after = 0.f;
	screen.selected_ability = AbilityChoice::None;
	screen.active_menu = MenuState::TutorialStage5Intro;

	// Spawn the first Stage 5 enemy wave
	spawnStage5Wave(false);
}

// Start Stage 6 with only Structure 1 visible
void TutorialSystem::startStage6(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	if (!registry.motions.has(player) ||
		!registry.players.has(player) ||
		!registry.areaStates.has(player))
		return;

	// Clear the previous practice arena
	startStage1(screen, player, renderer);

    // Remove the ability from the previous practice stage
    registry.shieldAbilities.remove(player);
    registry.rageAbilities.remove(player);
    registry.bigBulletAbilities.remove(player);
    registry.shockwaveAbilities.remove(player);
    registry.fireZoneAbilities.remove(player);

    screen.selected_ability = AbilityChoice::None;
    screen.preview_ability = AbilityChoice::None;

    // Reset upgrade counts together with player stats
    registry.players.get(player).upgrades.level.fill(0);

    // Reset player stats for Stage 6
    if (registry.stats.has(player) && registry.healths.has(player)) {
        Stats& stats = registry.stats.get(player);
        stats = Stats{};
        stats.contact_damage = 0.f;
        stats.health_regen_ratio = Player::passive_health_regen_ratio;

		registry.healths.get(player).current_hp = stats.max_health;
	}

	// Reset level and XP
	Player& progress = registry.players.get(player);
	progress.level = 1;
	progress.current_xp = 0;
	progress.xp_to_next_level = 100;
	progress.pending_stat_upgrades = 0;

    const vec2 center = practiceCenter();
    Motion& motion = registry.motions.get(player);
    motion.position = center + vec2(-160.f, 280.f);
    motion.velocity = { 0.f, 0.f };
    renderer.setCameraPosition(center);

	// Start Stage 6 outside the structure
	registry.areaStates.get(player).current = AreaType::Overworld;

    // Use the normal Structure 1 layout
    const vec2 structure_center = center + vec2(170.f, -30.f);

	// Food Structure 1 creates its own fitted collision mesh.
	if (!visual_theme::isFoodPlanet()) {
		for (int row = 0; row < 8; ++row) {
			for (int col = 0; col < 8; ++col) {
				createWall(
					structure_center +
					vec2((col - 3.5f) * 50.f,
						(row - 3.5f) * 50.f),
					{ 50.f, 50.f }
				);
			}
		}
	}

	// Use the normal structure sprite size
	createStructure1Sprite(
		structure_center,
		{ 400.f, 400.f },
		TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER
	);

	// Green entrance below Structure 1
	createTeleportBlock(
		structure_center + vec2(0.f, 225.f),
		{ 100.f, 50.f },
		center,
		AreaType::Structure1,
		true
	);

	screen.tutorial_stage = TutorialStage::Stage6;
	screen.tutorial_task = TutorialTask::Stage6FindEntrance;
	screen.active_menu = MenuState::TutorialStage6EntranceGuide;
}

// Reset the ability practice encounter without rebuilding the room
void TutorialSystem::resetStage6AbilityTrial(
    ScreenState& screen, Entity player, RenderSystem& renderer)
{

    // Lock the exits again before starting another ability trial
    for (Teleporter& gate : registry.teleporters.components) {
        if (gate.source_area == AreaType::Structure2 &&
            gate.destination_area == AreaType::Overworld) {

            gate.enabled = false;
        }
    }

    // Clear previous enemies and ability effects
    while (!registry.enemies.entities.empty())
        registry.remove_all_components_of(
            registry.enemies.entities.back());

    while (!registry.projectiles.entities.empty())
        registry.remove_all_components_of(
            registry.projectiles.entities.back());

    while (!registry.shockwaves.entities.empty())
        registry.remove_all_components_of(
            registry.shockwaves.entities.back());

    AbilitySystem::clear_fire_zones();
    registry.collisions.clear();

    // Reset the player's position
    const vec2 center = practiceCenter();

    Motion& motion = registry.motions.get(player);
    motion.position = center;
    motion.velocity = vec2(0.f);

    renderer.setCameraPosition(center);

    if (registry.knockbacks.has(player))
        registry.knockbacks.get(player).velocity = vec2(0.f);

    // Restore player health
    registry.healths.get(player).current_hp =
        registry.stats.get(player).max_health;

    // Reset weapon cooldown
    if (Weapon* weapon = weapon_system.getActiveWeapon(player))
        weapon->cooldown_ms = 0.f;

    spatial_grid.updateDynamicEntities();

    // Spawn two practice enemies
    for (const vec2& offset : {
        vec2(-90.f, -120.f),
        vec2(90.f, -120.f)
    }) {
        Entity enemy = createBasicEnemy(center + offset);

        registry.enemies.get(enemy).xp_reward = 0;

        Stats& stats = registry.stats.get(enemy);

        stats.max_health = 30.f;
        stats.move_speed = 65.f;
        stats.contact_damage = 2.f;

        registry.healths.get(enemy).current_hp =
            stats.max_health;
    }

    screen.tutorial_ability_used = false;
    screen.tutorial_task = TutorialTask::Stage6AbilityCombat;
    screen.active_menu = MenuState::None;
}

// Show Structure 2 after leaving Structure 1
void TutorialSystem::startStage6NextStructure(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	if (!registry.motions.has(player) ||
		!registry.players.has(player) ||
		!registry.areaStates.has(player))
		return;

	// Clear the Structure 1 room
	startStage1(screen, player, renderer);

    const vec2 center = practiceCenter();
    const vec2 positions[2] = {
        center + vec2(-230.f, -20.f),
        center + vec2(220.f, -20.f)
    };

	// Create both structures using the active visual theme.
	for (int i = 0; i < 2; ++i) {
		const vec2& structure_center = positions[i];

        // Food structures supply their own fitted collision meshes.
        // Classic retains the original square wall colliders.
        if (!visual_theme::isFoodPlanet()) {
            for (int row = 0; row < 8; ++row) {
                for (int col = 0; col < 8; ++col) {
                    createWall(
                        structure_center +
                        vec2(
                            (col - 3.5f) * 50.f,
                            (row - 3.5f) * 50.f
                        ),
                        { 50.f, 50.f }
                    );
                }
            }
        }

		// Create the structure artwork and its theme-specific geometry.
		createStructure1Sprite(
			structure_center,
			{ 400.f, 400.f },
			i == 0
			? TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER
			: TEXTURE_ASSET_ID::STRUCTURE_REACTOR_HUB
		);
	}

	// Structure 2 starts with a locked red entrance
	createTeleportBlock(
		positions[1] + vec2(0.f, 225.f),
		{ 100.f, 50.f },
		center,
		AreaType::Structure2,
		false
	);

	// Place the player outside Structure 1
	Motion& motion = registry.motions.get(player);
	motion.position = center + vec2(-150.f, 270.f);
	motion.velocity = { 0.f, 0.f };
	renderer.setCameraPosition(center);

	registry.areaStates.get(player).current = AreaType::Overworld;

	screen.tutorial_stage = TutorialStage::Stage6;
	screen.tutorial_task = TutorialTask::Stage6UnlockNext;
	screen.active_menu = MenuState::TutorialStage6UnlockGuide;
}

// Put the player at a start position and re-register it in the (just cleared) spatial grid.
static void placeBehaviorPlayer(Entity player, vec2 position)
{
	Motion& motion = registry.motions.get(player);
	motion.position = position;
	motion.velocity = { 0.f, 0.f };

	if (registry.knockbacks.has(player))
		registry.knockbacks.get(player).velocity = vec2(0.f);

	registry.healths.get(player).current_hp = registry.stats.get(player).max_health;

	spatial_grid.clear();
	spatial_grid.registerEntity(player, EntityType::Dynamic);
}

// Start enemy behavior practice: an intro dialog, then the first task.
void TutorialSystem::startEnemyBehavior(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	if (!registry.motions.has(player) ||
		!registry.players.has(player) ||
		!registry.healths.has(player) ||
		!registry.stats.has(player))
		return;

	startBehaviorSight(screen, player, renderer);
	screen.active_menu = MenuState::TutorialBehaviorIntro;
}

// Task 1: a lone enemy stands on the far side of a wall. The player has to move to where it can see them.
void TutorialSystem::startBehaviorSight(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	// Clear the arena, so it is empty apart from what this task adds
	startStage1(screen, player, renderer);

	const vec2 center = snappedPracticeCenter();
	placeBehaviorPlayer(player, center + vec2(-300.f, 0.f));

	// A wall of five tiles between the player and the enemy
	for (int row = -2; row <= 2; ++row)
		createWall(center + vec2(0.f, row * 50.f), { 50.f, 50.f });

	createBehaviorEnemy(center + vec2(300.f, 0.f));

	screen.tutorial_stage = TutorialStage::EnemyBehavior;
	screen.tutorial_task = TutorialTask::BehaviorSight;
	screen.tutorial_behavior_seen_aware = false;
	screen.tutorial_behavior_hidden_ms = 0.f;
	screen.active_menu = MenuState::None;
}

// Task 2: the player cannot move and shoots one enemy of a group, which alerts the rest.
void TutorialSystem::startBehaviorShoot(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	startStage1(screen, player, renderer);

	const vec2 center = snappedPracticeCenter();
	placeBehaviorPlayer(player, center + vec2(-300.f, 0.f));

	// A tight group, all within the alert radius of each other and out of sight of the player
	const vec2 group_center = center + vec2(300.f, 0.f);
	const vec2 offsets[5] = {
		{ 0.f, 0.f },
		{ 90.f, 0.f },
		{ -90.f, 0.f },
		{ 0.f, 90.f },
		{ 0.f, -90.f }
	};
	for (const vec2& offset : offsets)
		createBehaviorEnemy(group_center + offset);

	screen.tutorial_stage = TutorialStage::EnemyBehavior;
	screen.tutorial_task = TutorialTask::BehaviorShoot;
	screen.tutorial_behavior_seen_aware = false;
	screen.tutorial_behavior_hidden_ms = 0.f;
	screen.active_menu = MenuState::None;
}

// Task 3: the Stage 3 arena, with the player and one enemy that already sees them. The player has to
// get out of its sight and stay out for 3 seconds.
void TutorialSystem::startBehaviorHide(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	startStage1(screen, player, renderer);

	const vec2 center = snappedPracticeCenter();
	placeBehaviorPlayer(player, center + vec2(-150.f, 0.f));

	createBracketArenaWalls(center);
	createBehaviorEnemy(center + vec2(150.f, 0.f));

	screen.tutorial_stage = TutorialStage::EnemyBehavior;
	screen.tutorial_task = TutorialTask::BehaviorHide;
	screen.tutorial_behavior_seen_aware = false;
	screen.tutorial_behavior_hidden_ms = 0.f;
	screen.active_menu = MenuState::None;
}

// How long a finished task keeps running before its popup opens, so the player can see the alert icon.
static constexpr float behavior_popup_delay_ms = 1500.f;

// Advance the enemy behavior tasks.
void TutorialSystem::updateEnemyBehavior(
	ScreenState& screen, Entity player, RenderSystem& renderer, float elapsed_ms)
{
	// The intro and completion dialogs pause the practice.
	if (screen.active_menu != MenuState::None)
		return;

	// Enemies hold still until they are aware of the player, then chase at a speed the player can outrun.
	bool any_aware = false;
	bool all_aware = !registry.enemies.entities.empty();
	for (Entity enemy : registry.enemies.entities) {
		const bool aware = registry.enemies.get(enemy).has_player_vision_ms > 0.f;
		any_aware = any_aware || aware;
		all_aware = all_aware && aware;

		if (registry.stats.has(enemy))
			registry.stats.get(enemy).move_speed = aware ? behavior_chase_speed : 0.f;
	}

	// Finishing a task opens a popup explaining what just happened. Its button (see
	// advanceBehaviorResult) starts the next task.
	switch (screen.tutorial_task) {
	case TutorialTask::BehaviorSight:
		// An enemy that was killed or lost would leave nothing to do, so rebuild the task.
		if (registry.enemies.entities.empty())
			startBehaviorSight(screen, player, renderer);
		else if (any_aware) {
			screen.tutorial_task = TutorialTask::BehaviorSightDone;
			screen.tutorial_behavior_popup_delay_ms = behavior_popup_delay_ms;
		}
		break;

	case TutorialTask::BehaviorShoot:
		if (registry.enemies.entities.empty())
			startBehaviorShoot(screen, player, renderer);
		else if (all_aware) {
			screen.tutorial_task = TutorialTask::BehaviorShootDone;
			screen.tutorial_behavior_popup_delay_ms = behavior_popup_delay_ms;
		}
		break;

	case TutorialTask::BehaviorHide:
		if (registry.enemies.entities.empty()) {
			startBehaviorHide(screen, player, renderer);
			break;
		}

		if (any_aware) {
			screen.tutorial_behavior_seen_aware = true;

			// While the enemy can see the player its memory stays full. Out of sight it drains.
			const float memory = registry.enemies.get(registry.enemies.entities.front()).has_player_vision_ms;
			screen.tutorial_behavior_hidden_ms =
				std::max(0.f, Enemy::player_vision_memory_ms - memory);
		}
		else if (screen.tutorial_behavior_seen_aware) {
			// It was aware and has now lost track of the player.
			screen.tutorial_behavior_hidden_ms = Enemy::player_vision_memory_ms;
			screen.tutorial_task = TutorialTask::BehaviorHideDone;
			screen.tutorial_behavior_popup_delay_ms = behavior_popup_delay_ms;
		}
		break;

	case TutorialTask::BehaviorSightDone:
	case TutorialTask::BehaviorShootDone:
	case TutorialTask::BehaviorHideDone:
		// Let the alert icon show for a moment before the popup covers it.
		screen.tutorial_behavior_popup_delay_ms -= elapsed_ms;
		if (screen.tutorial_behavior_popup_delay_ms <= 0.f)
			screen.active_menu = MenuState::TutorialBehaviorResult;
		break;

	default:
		break;
	}
}

// The popup after a task: continue with the next task, or on to the map after the last one.
void TutorialSystem::advanceBehaviorResult(
	ScreenState& screen, Entity player, RenderSystem& renderer)
{
	switch (screen.tutorial_task) {
	case TutorialTask::BehaviorSightDone:
		startBehaviorShoot(screen, player, renderer);
		break;

	case TutorialTask::BehaviorShootDone:
		startBehaviorHide(screen, player, renderer);
		break;

	default:
		startStage1(screen, player, renderer);

		screen.tutorial_stage = TutorialStage::MapPractice;
		screen.tutorial_task = TutorialTask::Inactive;
		screen.active_menu = MenuState::TutorialMapIntro;
		break;
	}
}

// Count Stage 2 kills
void TutorialSystem::onTutorialEnemyKilled(
	ScreenState& screen
) const
{
	// Complete Stage 1 only when the training enemy is defeated.
	if (screen.tutorial_stage == TutorialStage::Stage1 &&
		screen.tutorial_task == TutorialTask::Shoot) {

		screen.tutorial_task = TutorialTask::Countdown;
		return;
	}

    if (screen.tutorial_stage != TutorialStage::Stage2 ||
        screen.tutorial_task == TutorialTask::Complete)
        return;

	if (screen.tutorial_kills < 3)
		screen.tutorial_kills++;

    if (screen.tutorial_kills == 3) {
        screen.tutorial_task = TutorialTask::Complete;
        screen.tutorial_complete_ms = 3000.f;
    }
}
