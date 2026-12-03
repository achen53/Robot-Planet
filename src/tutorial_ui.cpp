#include "render_system.hpp"
#include "tiny_ecs_registry.hpp"
#include "tutorial_system.hpp"
#include "stat_upgrade_system.hpp"
#include "weapon_system.hpp"
#include "map_generation_system.hpp"
#include <algorithm>
#include <cmath>
#include "game_settings.hpp"
#include "visual_theme.hpp"
#include "player_weapon_art.hpp"
#include <sstream>

// Preserve decimal values in tutorial upgrade results
static std::string formatTutorialStatValue(float value)
{
    std::ostringstream out;
    out << value;
    return out.str();
}


// Draw the tutorial practice ground and the Stage 1 movement marker.
void RenderSystem::drawTutorialArena(
	const mat3& world_projection)
{
	if (registry.screenStates.components.empty())
		return;

	const ScreenState& screen =
		registry.screenStates.components[0];

	if (screen.tutorial_stage != TutorialStage::Stage1 &&
		screen.tutorial_stage != TutorialStage::Stage2 &&
		screen.tutorial_stage != TutorialStage::Stage3 &&
		screen.tutorial_stage != TutorialStage::Stage4 &&
		screen.tutorial_stage != TutorialStage::Stage5 &&
		screen.tutorial_stage != TutorialStage::Stage6 &&
		screen.tutorial_stage != TutorialStage::MapPractice &&
		screen.tutorial_stage != TutorialStage::WeaponPractice &&
		screen.tutorial_stage != TutorialStage::EnemyBehavior)
		return;

	const vec2 center = TutorialSystem::practiceCenter();

	// Extend the practice floor beyond the camera's visible area.
	// Both themes use the same tutorial arena dimensions.
	const vec2 floor_size = {
		float(window_width_px) + 100.f,
		float(window_height_px) + 100.f
	};

	if (visual_theme::isFoodPlanet()) {
		// Food Planet uses the repeating cheese artwork.
		drawUISprite(
			TEXTURE_ASSET_ID::FLOOR_SAND,
			center,
			floor_size,
			world_projection,
			vec3(map_generation::ground_texture_brightness),
			floor_size / map_generation::ground_texture_world_size
		);
	}
	else {
		// Restore M4's original beige tutorial arena.
		drawUIRectangle(
			center,
			floor_size,
			{ 0.89f, 0.83f, 0.72f },
			world_projection
		);
	}

	// Show the movement marker only during the Stage 1 movement objective.
	if (screen.tutorial_stage != TutorialStage::Stage1 ||
		screen.tutorial_task != TutorialTask::Move)
		return;

	const vec2 target = TutorialSystem::movementTarget();

	drawUIRectangle(
		target,
		{ 64.f, 64.f },
		{ 0.25f, 0.70f, 0.40f },
		world_projection
	);

	drawMenuLabel(
		"MARKER",
		target,
		world_projection,
		2.f
	);
}

// tutorial menus
void RenderSystem::drawTutorialUI(const mat3& ui_projection)
{
	if (registry.screenStates.components.empty())
		return;

	const ScreenState& screen =
		registry.screenStates.components[0];

	const MenuState menu = screen.active_menu;

	// Use the active theme for tutorial instruction panels.
	const bool food_tutorial = visual_theme::isFoodPlanet();

	auto drawTutorialInstructionPanel = [&](vec2 center, vec2 size) {
		if (food_tutorial) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_HUD_PANEL,
				center,
				size,
				ui_projection
			);
		}
		else {
			drawUIRectangle(
				center,
				size,
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);
		}
		};

	// Keep tutorial text readable against both panel styles.
	auto drawTutorialInstructionLabel = [&](
		const std::string& text,
		vec2 center,
		float scale
		) {
			drawMenuLabel(
				text,
				center,
				ui_projection,
				scale,
				food_tutorial
				? visual_theme::panelInk()
				: vec3(1.f)
			);
		};

	// Draw a centered tutorial dialog using the active theme.
	auto drawTutorialDialogPanel = [&](vec2 center, vec2 size) {
		if (food_tutorial) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
				center,
				{ size.x * 1.2f, size.y * 1.3f },
				ui_projection
			);
		}
		else {
			drawUIRectangle(
				center,
				size,
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);
		}
		};

	// Draw a themed Continue button without changing its clickable area.
	auto drawTutorialContinueButton = [&](vec2 center, vec2 size) {
		if (food_tutorial) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				center,
				size,
				ui_projection
			);

			drawMenuLabel(
				"LEFT CLICK TO CONTINUE",
				center + vec2(0.f, 5.f),
				ui_projection,
				2.5f,
				visual_theme::buttonInk()
			);
		}
		else {
			drawUIRectangle(
				center,
				size,
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"LEFT CLICK TO CONTINUE",
				center,
				ui_projection,
				2.5f
			);
		}
		};

	// Draw a semi-transparent tutorial instruction panel
	// So players and enemy are visible under the panel
	const float top_cx = window_width_px / 2.f;

	auto drawTopPanel = [&](float y, float width, float height) {
		glBlendColor(0.f, 0.f, 0.f, 0.72f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			{ top_cx, y },
			{ width, height },
			{ 0.12f, 0.16f, 0.22f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		};

	// Draw themed instruction panels while preserving Classic transparency.
	auto drawThemedTopPanel = [&](float y, float width, float height) {
		if (food_tutorial) {
			drawTutorialInstructionPanel(
				{ top_cx, y },
				{ width, height }
			);
		}
		else {
			drawTopPanel(y, width, height);
		}
		};

	// Draw an orange background behind player control instructions
	// Used ChatGPT for this Lambda function to hilight tutorial control prompts
	auto drawActionHint = [&](
		const std::string& text,
		vec2 center,
		const mat3& projection,
		float scale
		) {
			const float width =
				(text.size() * 6.f - 1.f) * scale + 24.f;

			const float height = 7.f * scale + 8.f;

			drawUIRectangle(
				center,
				{ width, height },
				visual_theme::isFoodPlanet()
				? vec3(0.92f, 0.80f, 0.55f)
				: vec3(0.70f, 0.42f, 0.30f),
				projection
			);

			drawMenuLabel(
				text,
				center,
				projection,
				scale,
				visual_theme::isFoodPlanet()
				? visual_theme::panelInk()
				: vec3(1.f)
			);
		};

	// Draw the structure overview during the outdoor tutorial
	auto drawStructureOverview = [&]() {

		const float x = 185.f;

		const bool first_structure =
			screen.tutorial_task == TutorialTask::Stage6FindEntrance;

		const bool second_open =
			screen.tutorial_task == TutorialTask::Stage6FindNextEntrance;

		const vec3 green = { 0.25f, 0.55f, 0.40f };
		const vec3 red = { 0.65f, 0.25f, 0.25f };
		const vec3 blue = { 0.26f, 0.40f, 0.68f };

		// Draw the structure overview using the active visual theme.
		drawUIRectangle(
			{ x, 400.f },
			{ 350.f, 550.f },
			food_tutorial
			? vec3(0.60f, 0.44f, 0.28f)
			: vec3(0.22f, 0.22f, 0.22f),
			ui_projection
		);

		drawMenuLabel(
			"3 STRUCTURES",
			{ x, 155.f }, ui_projection, 3.f
		);

		// Display structure names according to the active theme.
		const char* names[] = {
			food_tutorial ? "S1 FAST FOOD BASE" : "S1 DEFENSE BUNKER",
			food_tutorial ? "S2 ASIAN FOOD BASE" : "S2 REACTOR HUB",
			food_tutorial ? "S3 DESSERT BASE" : "S3 COMMAND CORE"
		};

		const char* descriptions[] = {
			"CLEAR ENEMY WAVES",
			"CLEAR ENEMY WAVES",
			"BOSS FIGHT"
		};

		const char* rewards[] = {
			"REWARD: ABILITY",
			"REWARD: ABILITY UPGRADE",
			"DEFEAT BOSS TO WIN"
		};

		const char* statuses[] = {
			first_structure ? "OPEN" : "COMPLETE",
			second_open ? "OPEN" : "LOCKED",
			"LOCKED"
		};

		const vec3 colors[] = {
			first_structure ? green : blue,
			second_open ? green : red,
			red
		};

		// Draw the three structure cards using the active theme.
		for (int i = 0; i < 3; ++i) {

			const float y = 255.f + i * 150.f;

			// Draw a warm border around Food Planet cards.
			if (food_tutorial) {
				drawUIRectangle(
					{ x, y },
					{ 326.f, 140.f },
					{ 0.42f, 0.29f, 0.18f },
					ui_projection
				);
			}

			// Draw the card background.
			drawUIRectangle(
				{ x, y },
				food_tutorial
				? vec2(318.f, 132.f)
				: vec2(326.f, 140.f),
				food_tutorial
				? vec3(0.96f, 0.92f, 0.82f)
				: vec3(0.32f, 0.32f, 0.32f),
				ui_projection
			);

			// Draw the structure information.
			drawTutorialInstructionLabel(
				names[i],
				{ x, y - 47.f },
				2.8f
			);

			drawTutorialInstructionLabel(
				descriptions[i],
				{ x, y - 15.f },
				2.f
			);

			drawTutorialInstructionLabel(
				rewards[i],
				{ x, y + 17.f },
				2.f
			);

			// Preserve the original structure status colours.
			drawUIRectangle(
				{ x, y + 48.f },
				{ 150.f, 28.f },
				colors[i],
				ui_projection
			);

			// Keep white text readable on the coloured status indicator.
			drawMenuLabel(
				statuses[i],
				{ x, y + 48.f },
				ui_projection, 2.f
			);
		}

		drawMenuLabel(
			"1 AND 2: +5 LEVEL CAP",
			{ x, 650.f }, ui_projection, 2.f
		);
		};

	// Highlight the structure interaction key using the active theme.
	auto drawStructureKeyHint = [&](vec2 position, bool entering) {

		const std::string text = entering
			? "PRESS  E  TO ENTER"
			: "PRESS  E  TO EXIT";

		const float scale = 3.f;

		const float text_width =
			(text.size() * 6.f - 1.f) * scale;

		const float key_x =
			position.x - text_width / 2.f +
			(7.f * 6.f + 2.5f) * scale;

		// Select the key highlight colours for the active theme.
		const vec3 key_border = food_tutorial
			? vec3(0.65f, 0.42f, 0.19f)
			: vec3(1.f, 0.85f, 0.25f);

		const vec3 key_background = food_tutorial
			? vec3(0.92f, 0.80f, 0.55f)
			: vec3(0.70f, 0.42f, 0.30f);

		// Draw the key border.
		drawUIRectangle(
			{ key_x, position.y },
			{ 42.f, 38.f },
			key_border,
			ui_projection
		);

		// Draw the key background.
		drawUIRectangle(
			{ key_x, position.y },
			{ 36.f, 32.f },
			key_background,
			ui_projection
		);

		drawTutorialInstructionLabel(
			text,
			position,
			scale
		);
		};

	// Stage 2: map practice instructions
	if (screen.tutorial_stage == TutorialStage::MapPractice) {

		if (menu == MenuState::TutorialMapIntro) {

			const float cx = window_width_px / 2.f;
			const float cy = window_height_px / 2.f;

			// Draw the map introduction using the active visual theme.
			drawTutorialDialogPanel(
				{ cx, cy },
				{ 800.f, 340.f }
			);

			drawTutorialInstructionLabel(
				"STAGE 2 - MAP",
				{ cx, cy - 110.f },
				3.f
			);

			drawTutorialInstructionLabel(
				"WATCH THE MINIMAP AT BOTTOM RIGHT",
				{ cx, cy - 25.f },
				2.5f
			);

			// Draw a large yellow arrow pointing to the minimap
			const float arrow_x = window_width_px - 110.f;
			const float arrow_y = window_height_px - 330.f;

			const vec3 arrow_color = { 1.f, 0.85f, 0.25f };

			const float head_length = 70.f;
			const float head_thickness = 16.f;
			const float head_angle = 0.7853981634f;
			const float head_offset =
				(head_length - head_thickness) / (2.f * std::sqrt(2.f));

			// Arrow shaft
			drawUIRectangle(
				{ arrow_x, arrow_y + 5.f },
				{ 18.f, 130.f },
				arrow_color,
				ui_projection
			);

			// Left side of the arrowhead
			drawUIRectangle(
				{ arrow_x - head_offset, arrow_y + 52.f },
				{ head_length, head_thickness },
				arrow_color,
				ui_projection,
				head_angle
			);

			// Right side of the arrowhead
			drawUIRectangle(
				{ arrow_x + head_offset, arrow_y + 52.f },
				{ head_length, head_thickness },
				arrow_color,
				ui_projection,
				-head_angle
			);


			// Use theme-dependent colours for the map control hint.
			const vec3 map_hint_color = food_tutorial
				? vec3(0.92f, 0.80f, 0.55f)
				: vec3(0.70f, 0.42f, 0.30f);

			const vec3 map_key_border = food_tutorial
				? vec3(0.65f, 0.42f, 0.19f)
				: vec3(1.f, 0.85f, 0.25f);

			const vec3 map_key_background = food_tutorial
				? vec3(0.98f, 0.92f, 0.76f)
				: vec3(0.12f, 0.16f, 0.22f);

			// Draw the keyboard instruction background.
			drawUIRectangle(
				{ cx, cy + 85.f },
				{ 480.f, 60.f },
				map_hint_color,
				ui_projection
			);

			// Highlight the M key.
			drawUIRectangle(
				{ cx - 82.5f, cy + 85.f },
				{ 38.f, 40.f },
				map_key_border,
				ui_projection
			);

			drawUIRectangle(
				{ cx - 82.5f, cy + 85.f },
				{ 32.f, 34.f },
				map_key_background,
				ui_projection
			);

			drawTutorialInstructionLabel(
				"PRESS  M  TO OPEN FULL MAP",
				{ cx, cy + 85.f },
				2.5f
			);
		}

		return;
	}

	// Weapon tutorial UI
	if (screen.tutorial_stage == TutorialStage::WeaponPractice) {

		// Weapon selection menu
		if (menu == MenuState::TutorialWeaponSelection) {

			const vec2 center = TutorialSystem::practiceCenter();

			// Darken the background
			glBlendColor(0.f, 0.f, 0.f, 0.8f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				center,
				{ float(window_width_px), float(window_height_px) },
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Draw the weapon selection panel using the active theme.
			if (food_tutorial) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
					center,
					{ 1480.f, 820.f },
					ui_projection
				);
			}
			else {
				drawUIRectangle(
					center,
					{ 1180.f, 700.f },
					{ 0.12f, 0.16f, 0.22f },
					ui_projection
				);
			}

			drawTutorialInstructionLabel(
				"WEAPON PRACTICE",
				center + vec2(0.f, -305.f),
				3.5f
			);

			drawTutorialInstructionLabel(
				"SELECT A WEAPON TO TRY",
				center + vec2(0.f, -260.f),
				2.4f
			);

			drawTutorialInstructionLabel(
				"YOU CAN SWITCH WEAPONS DURING PRACTICE",
				center + vec2(0.f, -220.f),
				1.9f
			);

			// Weapon descriptions
			const char* line1[] = {
				"BALANCED SINGLE SHOT",
				"FAST FIRE RATE",
				"6 PELLETS PER SHOT",
				"FAST PIERCING SHOT",
				"LARGE PIERCING SHOT",
				"7 SHOTS IN A WIDE FAN"
			};

			const char* line2[] = {
				"STANDARD DAMAGE",
				"LOWER DAMAGE PER SHOT",
				"BEST AT CLOSE RANGE",
				"HIGH DAMAGE",
				"SLOW FIRE RATE",
				"WIDE AREA COVERAGE"
			};

			// Draw all six weapon cards
			for (int i = 0;
				i < static_cast<int>(WeaponType::COUNT);
				++i) {

				const auto type = static_cast<WeaponType>(i);

				const WeaponInfo& info =
					WeaponSystem::getInfo(type);

				const vec2 c =
					TutorialSystem::weaponCardCenter(i);

				const bool selected =
					screen.tutorial_weapon_preview == type;

				const vec3 color(
					info.color[0],
					info.color[1],
					info.color[2]
				);

				// Use warm card colours for Food Planet.
				const vec3 card_border = food_tutorial
					? (selected
						? vec3(0.85f, 0.45f, 0.15f)
						: vec3(0.60f, 0.44f, 0.28f))
					: (selected
						? vec3(0.95f, 0.15f, 0.15f)
						: color);

				const vec3 card_background = food_tutorial
					? (selected
						? vec3(1.f, 0.91f, 0.70f)
						: vec3(0.96f, 0.92f, 0.82f))
					: vec3(0.19f, 0.24f, 0.30f);

				// Draw the weapon card border.
				drawUIRectangle(
					c,
					{ 340.f, 140.f },
					card_border,
					ui_projection
				);

				// Draw the card interior.
				drawUIRectangle(
					c,
					selected ? vec2(316.f, 116.f) : vec2(332.f, 132.f),
					card_background,
					ui_projection
				);

				// Display the weapon artwork in Food Planet.
				if (food_tutorial) {
					const TEXTURE_ASSET_ID icon =
						player_weapon_art::pickup(type);

					if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT) {

						// All weapon pickup icons share the same square dimensions.
						const vec2 icon_size = { 52.f, 52.f };

						drawUISprite(
							icon,
							c + vec2(-125.f, -34.f),
							icon_size,
							ui_projection
						);
					}
				}
				else {
					// Preserve the Classic weapon colour indicator.
					drawUIRectangle(
						c + vec2(-140.f, -39.f),
						{ 20.f, 20.f },
						color,
						ui_projection
					);
				}

				// Draw the weapon name and descriptions.
				drawTutorialInstructionLabel(
					info.name,
					c + vec2(food_tutorial ? 24.f : 10.f, -39.f),
					2.8f
				);

				drawTutorialInstructionLabel(
					line1[i],
					c + vec2(0.f, 3.f),
					2.f
				);

				drawTutorialInstructionLabel(
					line2[i],
					c + vec2(0.f, 35.f),
					2.f
				);
			}

			// Draw the Equip button using the active visual theme.
			const vec2 equip =
				TutorialSystem::weaponEquipCenter();

			if (food_tutorial) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					equip,
					{ 300.f, 70.f },
					ui_projection
				);

				drawMenuLabel(
					"EQUIP",
					equip + vec2(0.f, 5.f),
					ui_projection,
					3.f,
					visual_theme::buttonInk()
				);
			}
			else {
				drawUIRectangle(
					equip,
					{ 300.f, 70.f },
					{ 0.25f, 0.55f, 0.40f },
					ui_projection
				);

				drawMenuLabel(
					"EQUIP",
					equip,
					ui_projection, 3.f
				);
			}

			return;
		}

		// Pause and highlight the weapon HUD after the first pickup
		if (menu == MenuState::TutorialWeaponSwapGuide) {

			const float w = window_width_px;
			const float h = window_height_px;
			const float cx = w / 2.f;
			const float cy = h / 2.f;

			const bool food_theme = visual_theme::isFoodPlanet();

			const float left = food_theme ? 10.f : 15.f;
			const float right = food_theme ? 190.f : 185.f;

			const float top = h - (food_theme ? 208.f : 180.f);
			const float bottom = h - (food_theme ? 131.f : 125.f);

			const vec3 dim = { 0.02f, 0.03f, 0.06f };
			const vec3 yellow = { 1.f, 0.85f, 0.25f };

			// Darken the screen except for the two weapon strips
			glBlendColor(0.f, 0.f, 0.f, 0.88f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ cx, top / 2.f },
				{ w, top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ cx, (bottom + h) / 2.f },
				{ w, h - bottom },
				dim, ui_projection
			);

			drawUIRectangle(
				{ left / 2.f, (top + bottom) / 2.f },
				{ left, bottom - top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ (right + w) / 2.f, (top + bottom) / 2.f },
				{ w - right, bottom - top },
				dim, ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Yellow border around the equipped and spare weapons
			drawUIRectangle(
				{ 100.f, top - 2.f },
				{ right - left + 8.f, 4.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ 100.f, bottom + 2.f },
				{ right - left + 8.f, 4.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ left - 2.f, (top + bottom) / 2.f },
				{ 4.f, bottom - top + 8.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ right + 2.f, (top + bottom) / 2.f },
				{ 4.f, bottom - top + 8.f },
				yellow, ui_projection
			);

			// Point to the weapon HUD
			drawUIRectangle(
				{ 100.f, top - 55.f },
				{ 10.f, 60.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ 89.f, top - 25.f },
				{ 34.f, 8.f },
				yellow, ui_projection, 0.7854f
			);

			drawUIRectangle(
				{ 111.f, top - 25.f },
				{ 34.f, 8.f },
				yellow, ui_projection, -0.7854f
			);

			// Draw the weapon swap guide using the active visual theme.
			drawTutorialDialogPanel(
				{ cx, cy },
				{ 800.f, 300.f }
			);

			drawTutorialInstructionLabel(
				"TWO WEAPONS EQUIPPED",
				{ cx, cy - 100.f },
				3.f
			);

			drawTutorialInstructionLabel(
				"CHECK YOUR WEAPONS AT BOTTOM LEFT",
				{ cx, cy - 50.f },
				2.5f
			);

			// Match the keyboard highlight to the active theme.
			const vec3 key_border = food_tutorial
				? vec3(0.65f, 0.42f, 0.19f)
				: vec3(1.f, 0.85f, 0.25f);

			const vec3 key_background = food_tutorial
				? vec3(0.92f, 0.80f, 0.55f)
				: vec3(0.70f, 0.42f, 0.30f);

			// Highlight the Q key separately.
			drawUIRectangle(
				{ cx - 108.f, cy + 15.f },
				{ 42.f, 38.f },
				key_border,
				ui_projection
			);

			drawUIRectangle(
				{ cx - 108.f, cy + 15.f },
				{ 36.f, 32.f },
				key_background,
				ui_projection
			);

			drawTutorialInstructionLabel(
				"PRESS  Q  TO SWITCH WEAPONS",
				{ cx, cy + 15.f },
				3.f
			);

			// Draw the themed Continue button.
			drawTutorialContinueButton(
				{ cx, cy + 90.f },
				{ 400.f, 60.f }
			);

			return;
		}

		// Draw weapon combat instructions using the active visual theme.
		if (menu == MenuState::None) {

			drawThemedTopPanel(87.f, 720.f, 164.f);

			drawTutorialInstructionLabel(
				"WEAPON PRACTICE",
				{ top_cx, 35.f },
				3.f
			);

			drawTutorialInstructionLabel(
				"DEFEAT ENEMIES " +
				std::to_string(screen.tutorial_weapon_kills) + "/3",
				{ top_cx, 75.f },
				2.5f
			);

			// Use brighter Food Planet colours for the pickup key.
			const vec3 key_border = food_tutorial
				? vec3(0.78f, 0.52f, 0.22f)
				: vec3(1.f, 0.85f, 0.25f);

			const vec3 key_background = food_tutorial
				? vec3(0.98f, 0.90f, 0.62f)
				: vec3(0.70f, 0.42f, 0.30f);

			// Highlight the E key in the weapon pickup instruction.
			drawUIRectangle(
				{ top_cx + 126.f, 110.f },
				{ 30.f, 28.f },
				key_border,
				ui_projection
			);

			drawUIRectangle(
				{ top_cx + 126.f, 110.f },
				{ 24.f, 22.f },
				key_background,
				ui_projection
			);

			drawTutorialInstructionLabel(
				"MOVE NEAR A WEAPON AND PRESS  E  TO SWAP",
				{ top_cx, 110.f },
				2.f
			);

			drawTutorialInstructionLabel(
				"LEFT CLICK TO SHOOT",
				{ top_cx, 142.f },
				2.f
			);
		}

		return;
	}

	// Enemy behavior practice: the intro and completion dialogs, and the objective of each task.
	if (screen.tutorial_stage == TutorialStage::EnemyBehavior) {

		const float cx = window_width_px / 2.f;
		const float cy = window_height_px / 2.f;

		// Seconds with one decimal, e.g. 1.5.
		const auto seconds_text = [](float ms) {
			const int tenths = (int)(std::max(0.f, ms) / 100.f);
			return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
		};

		if (menu == MenuState::TutorialBehaviorIntro ||
			menu == MenuState::TutorialBehaviorResult) {

			const bool intro = menu == MenuState::TutorialBehaviorIntro;

			// Darken the arena behind the dialog
			glBlendColor(0.f, 0.f, 0.f, 0.8f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ cx, cy },
				{ (float)window_width_px, (float)window_height_px },
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			drawTutorialDialogPanel({ cx, cy }, { 800.f, 340.f });

			// The intro summarizes the stage. Each result popup explains the task that was just done.
			const TutorialTask result_task = screen.tutorial_task;

			std::string heading = "ENEMY BEHAVIOR";
			std::string line_1 = "AN ENEMY IS ALERTED WHEN IT SEES YOU CLOSE UP";
			std::string line_2 = "OR WHEN YOU SHOOT IT. IT THEN ALERTS ITS NEIGHBORS.";
			std::string line_3 = "HIDE FOR 3 SECONDS AND IT LOSES TRACK OF YOU";
			std::string button_text = "START";

			if (!intro && result_task == TutorialTask::BehaviorSightDone) {
				heading = "ENEMY ALERTED!";
				line_1 = "YOU WERE CLOSE AND NOTHING BLOCKED ITS VIEW";
				line_2 = "THE ! MEANS IT NOTICED YOU, AND IT NOW CHASES YOU";
				line_3 = "WALLS BLOCK ITS VIEW. ITS SIGHT RANGE IS 8 TILES";
				button_text = "CONTINUE";
			}
			else if (!intro && result_task == TutorialTask::BehaviorShootDone) {
				heading = "GROUP ALERTED!";
				line_1 = "GETTING SHOT ALERTS AN ENEMY, EVEN FROM FAR AWAY";
				line_2 = "IT THEN ALERTS ENEMIES WITHIN ABOUT 4 TILES OF IT";
				line_3 = "DON'T SHOOT A GROUP UNLESS YOU ARE READY TO FIGHT IT";
				button_text = "CONTINUE";
			}
			else if (!intro) {
				heading = "ENEMY LOST TRACK!";
				line_1 = "IT KEEPS TRACKING YOU FOR 3 SECONDS AFTER LOSING SIGHT";
				line_2 = "THE ? MEANS IT GAVE UP, UNTIL IT SEES YOU OR GETS SHOT";
				line_3 = "BREAK LINE OF SIGHT TO ESCAPE A FIGHT";
				button_text = "GO TO MAP";
			}

			drawTutorialInstructionLabel(
				heading,
				{ cx, cy - 115.f },
				3.5f
			);

			drawTutorialInstructionLabel(line_1, { cx, cy - 55.f }, 2.f);
			drawTutorialInstructionLabel(line_2, { cx, cy - 20.f }, 2.f);
			drawTutorialInstructionLabel(line_3, { cx, cy + 15.f }, 2.f);

			// The button sits where handleMouseClick expects the centred button.
			if (food_tutorial) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					{ cx, cy + 80.f },
					{ 300.f, 80.f },
					ui_projection
				);

				drawMenuLabel(
					button_text,
					{ cx, cy + 85.f },
					ui_projection, 3.f,
					visual_theme::buttonInk()
				);
			}
			else {
				drawUIRectangle(
					{ cx, cy + 80.f },
					{ 300.f, 80.f },
					{ 0.25f, 0.55f, 0.40f },
					ui_projection
				);

				drawMenuLabel(
					button_text,
					{ cx, cy + 80.f },
					ui_projection, 3.f
				);
			}

			drawTutorialInstructionLabel(
				"ESC TO MAIN MENU",
				{ cx, cy + 145.f },
				2.f
			);

			return;
		}

		if (menu != MenuState::None)
			return;

		const TutorialTask task = screen.tutorial_task;

		std::string title;
		std::string objective;
		std::string hint_1;
		std::string hint_2;

		if (task == TutorialTask::BehaviorSight) {
			title = "ENEMY BEHAVIOR 1/3 - LINE OF SIGHT";
			objective = "GET THE ENEMY TO SEE YOU";
			hint_1 = "WASD TO MOVE. WALLS BLOCK AN ENEMY'S VIEW";
			hint_2 = "IT SEES YOU WITHIN 8 TILES WITH NOTHING IN BETWEEN";
		}
		else if (task == TutorialTask::BehaviorShoot) {
			title = "ENEMY BEHAVIOR 2/3 - SHOOTING";
			objective = "SHOOT ONE ENEMY OF THE GROUP";
			hint_1 = "YOU CANNOT MOVE. AIM WITH THE MOUSE AND LEFT CLICK";
			hint_2 = "THEY ARE TOO FAR TO SEE YOU, BUT A HIT ALERTS THEM";
		}
		else if (task == TutorialTask::BehaviorHide) {
			title = "ENEMY BEHAVIOR 3/3 - LOSING TRACK";
			objective = "MAKE THE ENEMY LOSE TRACK OF YOU";
			hint_1 = "GET OUT OF ITS SIGHT, BEHIND A WALL OR FAR AWAY";
			hint_2 = screen.tutorial_behavior_seen_aware
				? "OUT OF SIGHT " +
				seconds_text(screen.tutorial_behavior_hidden_ms) + " / " +
				seconds_text(Enemy::player_vision_memory_ms) + " SEC"
				: "WAITING FOR THE ENEMY TO NOTICE YOU";
		}
		else {
			return;
		}

		drawThemedTopPanel(80.f, 840.f, 150.f);

		drawTutorialInstructionLabel(title, { cx, 30.f }, 2.5f);

		drawActionHint(objective, { cx, 66.f }, ui_projection, 2.5f);

		drawTutorialInstructionLabel(hint_1, { cx, 102.f }, 1.8f);
		drawTutorialInstructionLabel(hint_2, { cx, 128.f }, 1.8f);

		// Show how close the enemy is to losing track of the player.
		if (task == TutorialTask::BehaviorHide) {

			const float bar_width = 420.f;
			const float fraction = glm::clamp(
				screen.tutorial_behavior_hidden_ms / Enemy::player_vision_memory_ms,
				0.f, 1.f);

			drawUIRectangle(
				{ cx, 172.f },
				{ bar_width + 8.f, 22.f },
				{ 0.08f, 0.10f, 0.14f },
				ui_projection
			);

			if (fraction > 0.f) {
				drawUIRectangle(
					{ cx - bar_width / 2.f + bar_width * fraction / 2.f, 172.f },
					{ bar_width * fraction, 14.f },
					{ 0.25f, 0.70f, 0.40f },
					ui_projection
				);
			}
		}

		return;
	}

	if (menu != MenuState::TutorialChoice &&
		menu != MenuState::TutorialIntro &&
		menu != MenuState::TutorialShootIntro &&
		menu != MenuState::TutorialEnemyIntro &&
		menu != MenuState::TutorialStage3Choice &&
		menu != MenuState::TutorialStage3Retry &&
		menu != MenuState::TutorialCombatComplete &&
		menu != MenuState::TutorialStage4Intro &&
		menu != MenuState::TutorialStage4Complete &&
		menu != MenuState::TutorialStage5Intro &&
		menu != MenuState::TutorialStage5Complete &&
		menu != MenuState::TutorialStage6Intro &&
		menu != MenuState::TutorialStage6EntranceGuide &&
		menu != MenuState::TutorialStage6UnlockGuide &&
		menu != MenuState::TutorialStage6Complete &&
		!(menu == MenuState::None &&
			(screen.tutorial_stage == TutorialStage::Stage1 ||
				screen.tutorial_stage == TutorialStage::Stage2 ||
				screen.tutorial_stage == TutorialStage::Stage3 ||
				screen.tutorial_stage == TutorialStage::Stage4 ||
				screen.tutorial_stage == TutorialStage::Stage5 ||
				screen.tutorial_stage == TutorialStage::Stage6)))
		return;

	// Highlight the current Structure entrance
	if (menu == MenuState::TutorialStage6EntranceGuide ||
		menu == MenuState::TutorialStage6UnlockGuide) {

		const float cx = window_width_px / 2.f;
		const float cy = window_height_px / 2.f;

		const bool locked =
			menu == MenuState::TutorialStage6UnlockGuide;

		const AreaType target_area =
			screen.tutorial_task == TutorialTask::Stage6FindEntrance
			? AreaType::Structure1
			: AreaType::Structure2;

		// Introduce structures before the first entrance
		if (target_area == AreaType::Structure1) {

			// Darken the entire screen without highlighting the entrance
			glBlendColor(0.f, 0.f, 0.f, 0.88f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ cx, cy },
				{ (float)window_width_px, (float)window_height_px },
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Show the structure overview
			drawStructureOverview();

			// Offset the Food Planet dialog to avoid overlapping the overview.
			const float guide_x = cx + (food_tutorial ? 85.f : 0.f);

			// Draw the structure introduction using the active visual theme.
			drawTutorialDialogPanel(
				{ guide_x, cy - 35.f },
				{ 850.f, 320.f }
			);

			drawTutorialInstructionLabel(
				"STRUCTURES",
				{ guide_x, cy - 135.f },
				4.f
			);

			drawTutorialInstructionLabel(
				"CLEAR TO UNLOCK NEXT",
				{ guide_x, cy - 35.f },
				3.f
			);

			// Draw the themed Continue button.
			drawTutorialContinueButton(
				{ guide_x, cy + 75.f },
				{ 400.f, 60.f }
			);

			return;
		}

		// Find the entrance position on screen
		vec2 entrance = { cx + 260.f, cy + 245.f };

		for (Entity entity : registry.teleporters.entities) {
			if (registry.teleporters.get(entity).destination_area == target_area &&
				registry.motions.has(entity)) {

				entrance = registry.motions.get(entity).position -
					getCameraPosition() + vec2(cx, cy);

				break;
			}
		}

		// Fit the highlight around the active theme's entrance artwork.
		const float half_width = 55.f;
		const float half_height = food_tutorial ? 45.f : 30.f;

		const float left = entrance.x - half_width;
		const float right = entrance.x + half_width;
		const float top = entrance.y - half_height;
		const float bottom = entrance.y + half_height;

		const vec3 dim = { 0.02f, 0.03f, 0.06f };
		const vec3 yellow = { 1.f, 0.85f, 0.25f };

		// Darken everything except the entrance
		glBlendColor(0.f, 0.f, 0.f, 0.88f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			{ cx, top / 2.f },
			{ (float)window_width_px, top },
			dim, ui_projection
		);

		drawUIRectangle(
			{ cx, (bottom + window_height_px) / 2.f },
			{ (float)window_width_px, window_height_px - bottom },
			dim, ui_projection
		);

		drawUIRectangle(
			{ left / 2.f, (top + bottom) / 2.f },
			{ left, bottom - top },
			dim, ui_projection
		);

		drawUIRectangle(
			{ (right + window_width_px) / 2.f,
			(top + bottom) / 2.f },
			{ window_width_px - right, bottom - top },
			dim, ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// Yellow border around the entrance
		drawUIRectangle(
			{ (left + right) / 2.f, top },
			{ right - left, 4.f },
			yellow, ui_projection
		);

		drawUIRectangle(
			{ (left + right) / 2.f, bottom },
			{ right - left, 4.f },
			yellow, ui_projection
		);

		drawUIRectangle(
			{ left, (top + bottom) / 2.f },
			{ 4.f, bottom - top },
			yellow, ui_projection
		);

		drawUIRectangle(
			{ right, (top + bottom) / 2.f },
			{ 4.f, bottom - top },
			yellow, ui_projection
		);

		// Show all three structures beside the entrance guide
		drawStructureOverview();

		// Offset the Food Planet dialog to avoid overlapping the overview.
		const float guide_x = cx + (food_tutorial ? 85.f : 0.f);

		// Draw the structure entrance guide using the active visual theme.
		drawTutorialDialogPanel(
			{ guide_x, cy - 45.f },
			{ 850.f, 350.f }
		);

		drawTutorialInstructionLabel(
			"STRUCTURE 2 OF 3",
			{ guide_x, cy - 175.f },
			3.5f
		);

		// Explain the current entrance status.
		if (locked) {

			drawTutorialInstructionLabel(
				food_tutorial
				? "KETCHUP: LOCKED"
				: "RED: LOCKED",
				{ guide_x, cy - 105.f },
				3.f
			);

			drawTutorialInstructionLabel(
				"CLEAR S1 TO UNLOCK S2",
				{ guide_x, cy - 45.f },
				2.7f
			);
		}
		else {

			drawTutorialInstructionLabel(
				food_tutorial
				? "CHEESE: OPEN"
				: "GREEN: OPEN",
				{ guide_x, cy - 105.f },
				3.f
			);

			drawStructureKeyHint(
				{ guide_x, cy - 45.f },
				true
			);
		}

		// Draw the themed Continue button.
		drawTutorialContinueButton(
			{ guide_x, cy + 75.f },
			{ 400.f, 60.f }
		);

		return;
	}

	// Show completion after entering Structure 2
	if (menu == MenuState::TutorialStage6Complete) {
		const float cx = window_width_px / 2.f;
		const float cy = window_height_px / 2.f;

		// Darken the background
		glBlendColor(0.f, 0.f, 0.f, 0.85f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			{ cx, cy },
			{ (float)window_width_px, (float)window_height_px },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// Draw the tutorial completion screen using the active theme.
		drawTutorialDialogPanel(
			{ cx, cy },
			{ 800.f, 310.f }
		);

		drawTutorialInstructionLabel(
			"TUTORIAL COMPLETE",
			{ cx, cy - 80.f },
			3.f
		);

		// Draw the final Continue button using the active theme.
		if (food_tutorial) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				"FINISH",
				{ cx, cy + 85.f },
				ui_projection,
				2.5f,
				visual_theme::buttonInk()
			);
		}
		else {
			drawUIRectangle(
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"FINISH",
				{ cx, cy + 80.f },
				ui_projection, 2.5f
			);
		}

		return;
	}

	// Stage 6 gameplay instructions
	if (screen.tutorial_stage == TutorialStage::Stage6 &&
		menu == MenuState::None) {

		const float cx = window_width_px / 2.f;

		const bool ability_combat =
			screen.tutorial_task == TutorialTask::Stage6AbilityCombat;

		const bool trial_cleared =
			ability_combat &&
			screen.tutorial_ability_used &&
			registry.enemies.entities.empty();

		// Draw themed structure entrance, combat, reward and exit instructions.
		if (!ability_combat) {

			const bool entering =
				screen.tutorial_task == TutorialTask::Stage6FindEntrance ||
				screen.tutorial_task == TutorialTask::Stage6FindNextEntrance;

			const bool exiting =
				screen.tutorial_task == TutorialTask::Stage6FindExit;

			const bool second_structure =
				screen.tutorial_task == TutorialTask::Stage6FindNextEntrance;

			// Draw the instruction panel using the active theme.
			drawThemedTopPanel(95.f, 820.f, 180.f);

			drawTutorialInstructionLabel(
				second_structure ? "STRUCTURE 2" : "STRUCTURE 1",
				{ cx, 35.f },
				3.5f
			);

			if (entering || exiting) {

				// Guide the player toward the active theme's entrance or exit.
				drawTutorialInstructionLabel(
					food_tutorial
					? (entering
						? "WALK TO CHEESE ENTRANCE"
						: "WALK TO CHEESE EXIT")
					: (entering
						? "GO TO GREEN ENTRANCE"
						: "GO TO GREEN EXIT"),
					{ cx, 85.f },
					3.f
				);

				drawStructureKeyHint(
					{ cx, 135.f },
					entering
				);
			}
			else {

				// Display combat and themed reward collection objectives.
				drawTutorialInstructionLabel(
					screen.tutorial_task == TutorialTask::Stage6ClearRoom
					? "DEFEAT THE ENEMY TO GET AN ABILITY"
					: (food_tutorial
						? "COLLECT THE SUSHI REWARD"
						: "COLLECT THE PURPLE REWARD"),
					{ cx, 105.f },
					2.5f
				);
			}

			// Keep the overview visible outside the structures.
			if (entering)
				drawStructureOverview();

			return;
		}

		// Draw the ability trial panel using the active visual theme.
		drawThemedTopPanel(110.f, 680.f, 210.f);

		drawTutorialInstructionLabel(
			"ABILITY TRIAL",
			{ cx, 35.f },
			2.5f
		);

		if (trial_cleared) {
			drawTutorialInstructionLabel(
				"TRIAL COMPLETE",
				{ cx, 85.f },
				3.f
			);
		}
		else {

			// Match the control highlight to the active theme.
			const vec3 hint_border = food_tutorial
				? vec3(0.65f, 0.42f, 0.19f)
				: vec3(1.f, 0.85f, 0.25f);

			const vec3 hint_background = food_tutorial
				? vec3(0.92f, 0.80f, 0.55f)
				: vec3(0.70f, 0.42f, 0.30f);

			drawUIRectangle(
				{ cx - 132.f, 85.f },
				{ 224.f, 38.f },
				hint_border,
				ui_projection
			);

			drawUIRectangle(
				{ cx - 132.f, 85.f },
				{ 218.f, 32.f },
				hint_background,
				ui_projection
			);

			drawTutorialInstructionLabel(
				"RIGHT CLICK",
				{ cx - 132.f, 85.f },
				3.f
			);

			drawTutorialInstructionLabel(
				"TO USE ABILITY",
				{ cx + 125.f, 85.f },
				3.f
			);
		}

		if (ability_combat) {

			if (trial_cleared) {

				// Highlight the exit key using the active theme.
				drawUIRectangle(
					{ cx + 210.f, 126.f },
					{ 36.f, 32.f },
					food_tutorial
					? vec3(0.65f, 0.42f, 0.19f)
					: vec3(1.f, 0.85f, 0.25f),
					ui_projection
				);

				drawUIRectangle(
					{ cx + 210.f, 126.f },
					{ 30.f, 26.f },
					food_tutorial
					? vec3(0.92f, 0.80f, 0.55f)
					: vec3(0.70f, 0.42f, 0.30f),
					ui_projection
				);

				drawTutorialInstructionLabel(
					food_tutorial
					? "WALK TO CHEESE EXIT AND PRESS  E"
					: "GO TO GREEN EXIT AND PRESS  E",
					{ cx, 126.f },
					2.5f
				);
			}
			else {

				drawTutorialInstructionLabel(
					"CHECK THE COOLDOWN HUD AT BOTTOM LEFT",
					{ cx, 120.f },
					2.f
				);
			}

			const float hud_x = 270.f;
			const float hud_y = window_height_px - 76.f;

			const vec3 yellow = { 1.f, 0.85f, 0.25f };

			// Top border
			drawUIRectangle(
				{ hud_x, window_height_px - 148.f },
				{ 158.f, 4.f },
				yellow,
				ui_projection
			);

			// Bottom border
			drawUIRectangle(
				{ hud_x, window_height_px - 4.f },
				{ 158.f, 4.f },
				yellow,
				ui_projection
			);

			// Left border
			drawUIRectangle(
				{ hud_x - 77.f, hud_y },
				{ 4.f, 148.f },
				yellow,
				ui_projection
			);

			// Right border
			drawUIRectangle(
				{ hud_x + 77.f, hud_y },
				{ 4.f, 148.f },
				yellow,
				ui_projection
			);

			// Draw the ability cooldown heading using the active theme.
			drawUIRectangle(
				{ hud_x, window_height_px - 177.f },
				{ 150.f, 46.f },
				food_tutorial
				? vec3(0.92f, 0.80f, 0.55f)
				: vec3(0.70f, 0.42f, 0.30f),
				ui_projection
			);

			drawTutorialInstructionLabel(
				"ABILITY",
				{ hud_x, window_height_px - 188.f },
				2.3f
			);

			drawTutorialInstructionLabel(
				"COOLDOWN",
				{ hud_x, window_height_px - 166.f },
				2.3f
			);

			// Center the retry button until the trial is complete.
			const float retry_x =
				trial_cleared ? cx - 155.f : cx;

			// Draw the retry button using the active theme.
			if (food_tutorial) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					{ retry_x, 180.f },
					{ 280.f, 42.f },
					ui_projection
				);

				drawMenuLabel(
					"TRY ANOTHER ABILITY",
					{ retry_x, 183.f },
					ui_projection, 2.f,
					visual_theme::buttonInk()
				);
			}
			else {
				drawUIRectangle(
					{ retry_x, 180.f },
					{ 280.f, 42.f },
					{ 0.26f, 0.40f, 0.68f },
					ui_projection
				);

				drawMenuLabel(
					"TRY ANOTHER ABILITY",
					{ retry_x, 180.f },
					ui_projection, 2.f
				);
			}

			// Show the Finish button after completing the trial.
			if (trial_cleared) {

				if (food_tutorial) {
					drawUISprite(
						TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
						{ cx + 155.f, 180.f },
						{ 280.f, 42.f },
						ui_projection
					);

					drawMenuLabel(
						"CONTINUE",
						{ cx + 155.f, 183.f },
						ui_projection, 2.f,
						visual_theme::buttonInk()
					);
				}
				else {
					drawUIRectangle(
						{ cx + 155.f, 180.f },
						{ 280.f, 42.f },
						{ 0.25f, 0.55f, 0.40f },
						ui_projection
					);

					drawMenuLabel(
						"CONTINUE",
						{ cx + 155.f, 180.f },
						ui_projection, 2.f
					);
				}
			}
		}
		return;
	}

	// Stage 1 tasks
	if (screen.tutorial_stage == TutorialStage::Stage1 &&
		menu == MenuState::None) {

		const float cx = window_width_px / 2.f;

		const bool expanded_help =
			screen.tutorial_task == TutorialTask::Shoot ||
			screen.tutorial_task == TutorialTask::Countdown;

		// Draw the movement and combat panel using the active theme.
		drawTutorialInstructionPanel(
			{ cx, expanded_help ? 95.f : 65.f },
			{ 650.f, expanded_help ? 175.f : 120.f }
		);

		drawTutorialInstructionLabel(
			"STAGE 1 - BASIC COMBAT",
			{ cx, 32.f },
			2.5f
		);

		if (screen.tutorial_task == TutorialTask::Move) {

			drawActionHint(
				"WASD TO MOVE",
				{ cx, 62.f },
				ui_projection,
				2.5f
			);

			drawTutorialInstructionLabel(
				"GO TO GREEN MARKER",
				{ cx, 96.f },
				2.5f
			);
		}
		// else if (screen.tutorial_task == TutorialTask::Aim) {

		//     drawMenuLabel(
		//         "MOVE MOUSE TO AIM",
		//         { cx, 75.f },
		//         ui_projection,
		//         2.5f
		//     );
		// }
		// else if (screen.tutorial_task == TutorialTask::Complete) {

		//     drawMenuLabel(
		//         "STAGE 1 COMPLETE",
		//         { cx, 65.f },
		//         ui_projection,
		//         2.5f
		//     );

		//     drawMenuLabel(
		//         "ENTER TO START STAGE 2",
		//         { cx, 96.f },
		//         ui_projection,
		//         2.f
		//     );
		// }

		else if (screen.tutorial_task == TutorialTask::Shoot) {

			// Show shooting instructions
			drawActionHint(
				"MOVE MOUSE TO AIM",
				{ cx, 62.f },
				ui_projection,
				2.5f
			);

			drawActionHint(
				"LEFT CLICK TO SHOOT THE ENEMY",
				{ cx, 94.f },
				ui_projection,
				2.f
			);

			drawActionHint(
				"HOLD LEFT CLICK TO KEEP SHOOT",
				{ cx, 126.f },
				ui_projection,
				2.5f
			);
		}
		else if (screen.tutorial_task == TutorialTask::Countdown) {

			// Display completion text using the active theme.
			drawTutorialInstructionLabel(
				"SHOOTING COMPLETE",
				{ cx, 78.f },
				2.5f
			);
		}

		return;
	}

	// Stage 2 and Stage 3 tasks
	if ((screen.tutorial_stage == TutorialStage::Stage2 ||
		screen.tutorial_stage == TutorialStage::Stage3) &&
		menu == MenuState::None) {

		const bool stage3 =
			screen.tutorial_stage == TutorialStage::Stage3;

		const float cx = window_width_px / 2.f;
		const float cy = window_height_px / 2.f;

		// Pause and highlight score after the first combat kill.
		if (stage3 &&
			screen.tutorial_task == TutorialTask::Stage3InspectScore) {

			// Darken the entire game screen.
			glBlendColor(0.f, 0.f, 0.f, 0.88f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ cx, window_height_px / 2.f },
				{ (float)window_width_px, (float)window_height_px },
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Highlight the actual score HUD
			drawScoreHUD(ui_projection, true);

			// Show the themed score explanation above the darkened game.
			drawThemedTopPanel(115.f, 780.f, 195.f);

			drawTutorialInstructionLabel(
				"WATCH YOUR SCORE",
				{ cx, 50.f },
				2.6f
			);

			drawTutorialInstructionLabel(
				"LOOK AT THE TOP LEFT OF WINDOW",
				{ cx, 90.f },
				2.f
			);

			drawTutorialInstructionLabel(
				"EACH ENEMY KILL ADDS 1 POINT",
				{ cx, 130.f },
				2.f
			);

			drawTutorialInstructionLabel(
				"LEFT CLICK TO CONTINUE",
				{ cx, 170.f },
				2.f
			);

			return;
		}

		// // Draw objective panel
		// drawUIRectangle(
		//     { cx, 65.f },
		//     { 550.f, 115.f },
		//     { 0.12f, 0.16f, 0.22f },
		//     ui_projection
		// );

		// Highlight player HP during Stage 3 guides
		if (stage3 &&
			(screen.tutorial_task == TutorialTask::Stage3InspectHP ||
				screen.tutorial_task == TutorialTask::Stage3ContactHit ||
				screen.tutorial_task == TutorialTask::Stage3BulletHit)) {

			const float left = food_tutorial ? 10.f : 15.f;
			const float right = food_tutorial ? 190.f : 185.f;

			const bool combined_guide =
				screen.tutorial_task == TutorialTask::Stage3InspectHP;

			const float top = window_height_px -
				(food_tutorial ? 128.f : 125.f);

			const float bottom = window_height_px -
				(food_tutorial
					? (combined_guide ? 6.f : 70.f)
					: (combined_guide ? 14.f : 72.f));

			// Darken everything except the HP display
			glBlendColor(0.f, 0.f, 0.f, 0.88f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			const vec3 dim = { 0.02f, 0.03f, 0.06f };

			drawUIRectangle(
				{ cx, top / 2.f },
				{ (float)window_width_px, top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ cx, (bottom + window_height_px) / 2.f },
				{ (float)window_width_px, window_height_px - bottom },
				dim, ui_projection
			);

			drawUIRectangle(
				{ left / 2.f, (top + bottom) / 2.f },
				{ left, bottom - top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ (right + window_width_px) / 2.f,
				(top + bottom) / 2.f },
				{ window_width_px - right, bottom - top },
				dim, ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Draw the yellow border around the active HUD layout.
			const vec3 yellow = { 1.f, 0.85f, 0.25f };

			drawUIRectangle(
				{ (left + right) / 2.f, top - 2.f },
				{ right - left + 6.f, 4.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ (left + right) / 2.f, bottom + 2.f },
				{ right - left + 6.f, 4.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ left - 3.f, (top + bottom) / 2.f },
				{ 4.f, bottom - top + 4.f },
				yellow, ui_projection
			);

			drawUIRectangle(
				{ right + 3.f, (top + bottom) / 2.f },
				{ 4.f, bottom - top + 4.f },
				yellow, ui_projection
			);

			// Point to the HP display
			drawUIRectangle(
				{ 100.f, top - 43.f },
				{ 5.f, 26.f },
				yellow, ui_projection
			);

			drawMenuLabel(
				"V", { 100.f, top - 17.f }, ui_projection, 2.5f
			);

			// Explain the current HP event
			const bool contact =
				screen.tutorial_task == TutorialTask::Stage3ContactHit;

			const bool bullet =
				screen.tutorial_task == TutorialTask::Stage3BulletHit;

			const char* title =
				contact ? "CONTACT DAMAGE" :
				bullet ? "RANGED BULLET DAMAGE" :
				"HP";

			std::string detail =
				contact ? "TOUCHING AN ENEMY COSTS " +
				std::to_string(
					(int)std::round(screen.tutorial_stage3_lost_hp)) +
				" HP"
				: bullet ? "GETTING HIT BY A BULLET COSTS " +
				std::to_string(
					(int)std::round(screen.tutorial_stage3_lost_hp)) +
				" HP"
				: "ENEMIES CAN DAMAGE YOUR HP";

			// Introduce HP, XP and score using the active visual theme.
			if (combined_guide) {

				drawTutorialDialogPanel(
					{ cx, cy },
					{ 850.f, 420.f }
				);

				drawTutorialInstructionLabel(
					"HP / XP / SCORE",
					{ cx, cy - 165.f },
					3.5f
				);

				drawTutorialInstructionLabel(
					"0 HP MEANS DEATH",
					{ cx, cy - 112.f },
					2.5f
				);

				drawTutorialInstructionLabel(
					"HP REGEN: 4% MAX HP/SEC",
					{ cx, cy - 76.f },
					2.5f
				);

				drawTutorialInstructionLabel(
					"HITS CUT REGEN 90% FOR 5 SEC",
					{ cx, cy - 40.f },
					2.5f
				);

				// The blue colour keeps its meaning on both panel styles.
				drawMenuLabel(
					"BLUE ENEMY HP BAR: INVULNERABLE",
					{ cx, cy + 2.f },
					ui_projection,
					2.5f,
					{ 0.45f, 0.70f, 1.f }
				);

				drawTutorialInstructionLabel(
					"NO DAMAGE TAKEN / MAY HAVE NO COLLISION",
					{ cx, cy + 34.f },
					2.f
				);

				drawTutorialInstructionLabel(
					"TRAINING KILL: 50 XP + 1 POINT",
					{ cx, cy + 78.f },
					2.5f
				);

				drawTutorialInstructionLabel(
					"FIRST LEVEL UP: 100 XP",
					{ cx, cy + 114.f },
					2.5f
				);

				drawTutorialContinueButton(
					{ cx, cy + 165.f },
					{ 400.f, 60.f }
				);

				return;
			}

			// Display damage and health instructions using the active theme.
			drawTutorialDialogPanel(
				{ cx, cy },
				{ 800.f, 340.f }
			);

			drawTutorialInstructionLabel(
				title,
				{ cx, cy - 120.f },
				3.f
			);

			drawTutorialInstructionLabel(
				detail,
				{ cx, cy - 65.f },
				2.5f
			);

			drawTutorialInstructionLabel(
				"HP 0 MEANS DEATH",
				{ cx, cy - 15.f },
				2.f
			);

			drawTutorialInstructionLabel(
				"4% MAX HP/SEC. HITS CUT REGEN BY 90% FOR 5 SEC",
				{ cx, cy + 30.f },
				2.f
			);

			drawTutorialContinueButton(
				{ cx, cy + 105.f },
				{ 400.f, 60.f }
			);

			return;
		}

		// Draw the combat and level-up objective using the active theme.
		drawThemedTopPanel(65.f, 650.f, 115.f);

		drawTutorialInstructionLabel(
			stage3 ? "STAGE 1 - COMBAT AND LEVEL UP" : "STAGE 2",
			{ cx, 32.f },
			2.5f
		);

		if (screen.tutorial_task != TutorialTask::Complete) {

			drawActionHint(
				stage3 ? "DEFEAT 2 ENEMIES TO LEVEL UP" : "SHOOT 3 ENEMIES",
				{ cx, 62.f },
				ui_projection,
				2.5f
			);

			drawTutorialInstructionLabel(
				"KILLS " + std::to_string(screen.tutorial_kills) +
				(stage3 ? "/2" : "/3"),
				{ cx, 94.f },
				2.f
			);
		}
		else {

			// Darken the arena behind the completion popup
			glBlendColor(0.f, 0.f, 0.f, 0.8f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ cx, cy },
				{ (float)window_width_px, (float)window_height_px },
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Show the combat completion message using the active theme.
			drawTutorialDialogPanel(
				{ cx, cy },
				{ 800.f, 340.f }
			);

			drawTutorialInstructionLabel(
				"CONGRATULATIONS",
				{ cx, cy - 90.f },
				4.f
			);

			drawTutorialInstructionLabel(
				stage3 ? "BASIC COMBAT COMPLETE" : "STAGE 2 COMPLETE",
				{ cx, cy - 10.f },
				3.f
			);

			drawTutorialInstructionLabel(
				stage3 ? "LEVEL UP IS NEXT" : "STAGE 3 IS NEXT",
				{ cx, cy + 70.f },
				2.f
			);

			// Display the remaining time before the next tutorial stage.
			const int seconds =
				(int)std::ceil(screen.tutorial_complete_ms / 1000.f);

			drawTutorialInstructionLabel(
				"IN " + std::to_string(seconds) + " SEC",
				{ cx, cy + 110.f },
				2.f
			);
		}

		return;
	}

	// Stage 4 instructions
	if (screen.tutorial_stage == TutorialStage::Stage4 &&
		menu == MenuState::None) {

		const float cx = window_width_px / 2.f;
		const float cy = window_height_px / 2.f;

		if (screen.tutorial_task == TutorialTask::InspectCooldown ||
			screen.tutorial_task == TutorialTask::CooldownStarted ||
			screen.tutorial_task == TutorialTask::CooldownReady) {

			// Highlight the ability cooldown HUD
			const float left = 185.f;
			const float right = 355.f;
			const float top = window_height_px - 130.f;
			const float bottom = window_height_px - 5.f;

			glBlendColor(0.f, 0.f, 0.f, 0.82f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			const vec3 dim_color = { 0.02f, 0.03f, 0.06f };

			// Darken the top
			drawUIRectangle(
				{ cx, top / 2.f },
				{ (float)window_width_px, top },
				dim_color, ui_projection
			);

			// Darken the bottom
			drawUIRectangle(
				{ cx, (bottom + window_height_px) / 2.f },
				{ (float)window_width_px, window_height_px - bottom },
				dim_color, ui_projection
			);

			// Darken the left side
			drawUIRectangle(
				{ left / 2.f, (top + bottom) / 2.f },
				{ left, bottom - top },
				dim_color, ui_projection
			);

			// Darken the right side
			drawUIRectangle(
				{ (right + window_width_px) / 2.f, (top + bottom) / 2.f },
				{ window_width_px - right, bottom - top },
				dim_color, ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			drawUIRectangle(
				{ cx, cy },
				{ 760.f, 280.f },
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);

			// Show instructions for the current cooldown stage
			drawMenuLabel(
				screen.tutorial_task == TutorialTask::CooldownStarted ?
				"ABILITY ON COOLDOWN" :
				screen.tutorial_task == TutorialTask::CooldownReady ?
				"ABILITY READY" :
				"WATCH YOUR ABILITY COOLDOWN",
				{ cx, cy - 82.f },
				ui_projection, 2.5f
			);

			drawMenuLabel(
				screen.tutorial_task == TutorialTask::CooldownStarted ?
				"WATCH THE COOLDOWN COUNTDOWN" :
				screen.tutorial_task == TutorialTask::CooldownReady ?
				"0 SEC - READY TO USE AGAIN" :
				"0 SEC - READY TO USE",
				{ cx, cy - 10.f },
				ui_projection, 2.f
			);

			// Continue button
			drawUIRectangle(
				{ cx, cy + 80.f },
				{ 360.f, 46.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"LEFT CLICK TO CONTINUE",
				{ cx, cy + 80.f },
				ui_projection, 2.f
			);

		}
		else if (screen.tutorial_task == TutorialTask::UseAbility) {

			drawTopPanel(75.f, 640.f, 140.f);

			drawMenuLabel(
				screen.tutorial_ability_used ?
				"ABILITY ACTIVATED" : "FIRST ABILITY USE",
				{ cx, 50.f },
				ui_projection,
				2.5f
			);

			if (screen.tutorial_ability_used) {
				drawMenuLabel(
					"OBSERVE THE ABILITY EFFECT",
					{ cx, 95.f },
					ui_projection, 2.f
				);
			}
			else {
				drawActionHint(
					"RIGHT CLICK TO USE ABILITY",
					{ cx, 95.f },
					ui_projection, 2.f
				);
			}

			if (screen.tutorial_enemy_health_highlight_ms > 0.f) {
				drawMenuLabel(
					"WATCH THE ENEMY HEALTH BAR",
					{ cx, 135.f },
					ui_projection,
					1.8f
				);
			}
		}

		else if (screen.tutorial_task == TutorialTask::AfterFirstUse) {

			// Show the first ability effect for 5 seconds
			drawTopPanel(75.f, 640.f, 140.f);

			drawMenuLabel(
				"ABILITY USES 1/2",
				{ cx, 50.f },
				ui_projection,
				2.5f
			);

			drawActionHint(
				"SHOOT ENEMIES AND WATCH THEIR HP",
				{ cx, 95.f },
				ui_projection,
				2.f
			);

			const int seconds =
				(int)std::ceil(screen.tutorial_stage4_post_use_ms / 1000.f);

			drawMenuLabel(
				"COOLDOWN GUIDE IN " + std::to_string(seconds) + " SEC",
				{ cx, 130.f },
				ui_projection,
				1.8f
			);
		}

		else if (screen.tutorial_task == TutorialTask::WaitCooldown) {

			drawTopPanel(75.f, 640.f, 140.f);

			// Show progress when all enemies are defeated early
			drawMenuLabel(
				screen.tutorial_stage4_kills >= 20 ?
				"ALL 20 ENEMIES DEFEATED" : "ABILITY ON COOLDOWN",
				{ cx, 50.f }, ui_projection, 2.5f
			);

			drawMenuLabel(
				screen.tutorial_stage4_kills >= 20 ?
				"WAIT FOR ABILITY TO BE READY" : "WATCH THE COOLDOWN BAR",
				{ cx, 95.f }, ui_projection, 2.f
			);
		}
		else if (screen.tutorial_task == TutorialTask::UseAbilityAgain) {

			drawTopPanel(75.f, 640.f, 140.f);

			// Use the ability a second time
			drawMenuLabel(
				"ABILITY READY",
				{ cx, 50.f }, ui_projection, 2.5f
			);

			drawActionHint(
				"RIGHT CLICK FOR SECOND USE",
				{ cx, 95.f }, ui_projection, 2.f
			);
		}

		else if (screen.tutorial_task == TutorialTask::ClearWave2) {

			drawTopPanel(85.f, 640.f, 170.f);

			drawMenuLabel(
				"ABILITY USES " +
				std::to_string(screen.tutorial_stage4_ability_uses) + "/2",
				{ cx, 50.f },
				ui_projection,
				2.5f
			);

			drawMenuLabel(
				"ENEMIES DEFEATED " +
				std::to_string(screen.tutorial_stage4_kills) + "/20",
				{ cx, 95.f },
				ui_projection,
				2.f
			);

		}
		return;
	}

	// Stage 5 XP and upgrade instructions
	if (screen.tutorial_stage == TutorialStage::Stage5 &&
		menu == MenuState::None) {

		const float cx = window_width_px / 2.f;

		if (screen.tutorial_task == TutorialTask::Stage5InspectXP ||
			screen.tutorial_task == TutorialTask::Stage5FirstKill ||
			screen.tutorial_task == TutorialTask::Stage5XPFull ||
			screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ||
			screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP) {

			// Choose the highlighted HUD section based on the active theme.
			const bool highlight_hp =
				screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP;

			const float left = food_tutorial ? 10.f : 15.f;
			const float right = food_tutorial ? 190.f : 185.f;

			const float top = window_height_px -
				(food_tutorial
					? (highlight_hp ? 128.f : 70.f)
					: (highlight_hp ? 123.f : 78.f));

			const float bottom = window_height_px -
				(food_tutorial
					? (highlight_hp ? 70.f : 6.f)
					: (highlight_hp ? 72.f : 10.f));

			glBlendColor(0.f, 0.f, 0.f, 0.90f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			const vec3 dim = { 0.02f, 0.03f, 0.06f };

			drawUIRectangle(
				{ cx, top / 2.f },
				{ (float)window_width_px, top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ cx, (bottom + window_height_px) / 2.f },
				{ (float)window_width_px, window_height_px - bottom },
				dim, ui_projection
			);

			drawUIRectangle(
				{ left / 2.f, (top + bottom) / 2.f },
				{ left, bottom - top },
				dim, ui_projection
			);

			drawUIRectangle(
				{ (right + window_width_px) / 2.f,
				(top + bottom) / 2.f },
				{ window_width_px - right, bottom - top },
				dim, ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Highlight the XP panel with a yellow border
			const vec3 xp_color = { 1.f, 0.85f, 0.25f };

			// Position the border around the selected themed HUD section.
			const float border_top = top - 2.f;
			const float border_bottom = bottom + 2.f;
			const float border_center = (border_top + border_bottom) / 2.f;

			const float border_x = food_tutorial
				? (left + right) / 2.f : 95.f;

			const float border_width = food_tutorial
				? right - left + 6.f : 176.f;

			drawUIRectangle(
				{ border_x, border_top },
				{ border_width, 4.f },
				xp_color, ui_projection
			);

			drawUIRectangle(
				{ border_x, border_bottom },
				{ border_width, 4.f },
				xp_color, ui_projection
			);

			drawUIRectangle(
				{ border_x - border_width / 2.f, border_center },
				{ 4.f, border_bottom - border_top },
				xp_color, ui_projection
			);

			drawUIRectangle(
				{ border_x + border_width / 2.f, border_center },
				{ 4.f, border_bottom - border_top },
				xp_color, ui_projection
			);

			// Point toward the center of the highlighted HUD section.
			drawUIRectangle(
				{ border_x, top - 46.f },
				{ 6.f, 30.f },
				xp_color, ui_projection
			);

			drawMenuLabel(
				"V",
				{ border_x, top - 23.f },
				ui_projection,
				3.5f
			);

			// Show the XP or HP guide using the active visual theme.
			drawThemedTopPanel(120.f, 640.f, 175.f);

			// Show instructions for the current XP tutorial step.
			drawTutorialInstructionLabel(
				highlight_hp ? "MAX HP INCREASED" :
				screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ?
				"XP RESETS AFTER LEVEL UP" :
				screen.tutorial_task == TutorialTask::Stage5FirstKill ?
				"YOU EARNED 50 XP" :
				screen.tutorial_task == TutorialTask::Stage5XPFull ?
				"XP BAR FULL" :
				"WATCH YOUR XP BAR",
				{ cx, 70.f },
				2.5f
			);

			drawTutorialInstructionLabel(
				highlight_hp ? "WATCH YOUR HP BAR" :
				screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ?
				"EARN XP AGAIN FOR NEXT LEVEL" :
				screen.tutorial_task == TutorialTask::Stage5FirstKill ?
				"WATCH HOW YOUR XP INCREASED" :
				screen.tutorial_task == TutorialTask::Stage5XPFull ?
				"YOU CAN NOW LEVEL UP" :
				"DEFEAT 2 ENEMIES TO EARN XP",
				{ cx, 120.f },
				2.f
			);

			drawTutorialInstructionLabel(
				"LEFT CLICK TO CONTINUE",
				{ cx, 170.f },
				2.f
			);
		}
		else if (screen.tutorial_task == TutorialTask::Stage5EarnXP) {

			if (!registry.players.entities.empty()) {
				const Player& progress =
					registry.players.get(registry.players.entities[0]);

				// Show the themed XP practice instructions.
				drawThemedTopPanel(65.f, 640.f, 120.f);

				drawActionHint(
					"SHOOT ENEMIES TO EARN XP",
					{ cx, 40.f }, ui_projection, 2.5f
				);

				drawTutorialInstructionLabel(
					"XP " + std::to_string(progress.current_xp) +
					"/" + std::to_string(progress.xp_to_next_level),
					{ cx, 95.f }, 2.f
				);
			}
		}
		else if (screen.tutorial_task == TutorialTask::Stage5SecondWave) {

			// Show the upgraded stat practice objectives.
			drawThemedTopPanel(85.f, 640.f, 165.f);

			drawTutorialInstructionLabel(
				"USE YOUR UPGRADED STAT",
				{ cx, 40.f }, 2.5f
			);

			drawTutorialInstructionLabel(
				"ENEMIES LEFT " +
				std::to_string(registry.enemies.entities.size()) + "/2",
				{ cx, 85.f }, 2.f
			);

			drawActionHint(
				"DEFEAT ALL ENEMIES",
				{ cx, 130.f }, ui_projection, 2.f
			);
		}
		else if (screen.tutorial_task == TutorialTask::Stage5Review) {

			// Show the actual upgrade result.
			const StatUpgradeInfo& info =
				StatUpgradeSystem::getInfo(screen.tutorial_stage5_choice);

			const std::string name =
				std::string(info.name) + " UPGRADED";

			const std::string change =
				std::string(info.stat_label) +
				formatTutorialStatValue(screen.tutorial_stage5_before) +
				" TO " +
				formatTutorialStatValue(screen.tutorial_stage5_after);

			drawThemedTopPanel(105.f, 640.f, 190.f);

			drawTutorialInstructionLabel(
				name, { cx, 50.f }, 2.5f
			);

			drawTutorialInstructionLabel(
				change, { cx, 95.f }, 2.5f
			);

			drawTutorialInstructionLabel(
				info.result_note,
				{ cx, 140.f }, 1.8f
			);

			drawTutorialInstructionLabel(
				"LEFT CLICK TO CONTINUE",
				{ cx, 180.f }, 1.8f
			);
		}

		return;
	}

	const float cx = window_width_px / 2.f;
	const float cy = window_height_px / 2.f;

	// Darken the background
	glBlendColor(0.f, 0.f, 0.f, 0.8f);
	glBlendFunc(
		GL_CONSTANT_ALPHA,
		GL_ONE_MINUS_CONSTANT_ALPHA
	);

	drawUIRectangle(
		{ cx, cy },
		{ (float)window_width_px, (float)window_height_px },
		{ 0.02f, 0.03f, 0.06f },
		ui_projection
	);

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	// Use illustrated panels for supported Food Planet tutorial menus.
	const bool food_dialog = visual_theme::isFoodPlanet() &&
		(menu == MenuState::TutorialChoice ||
			menu == MenuState::TutorialIntro ||
			menu == MenuState::TutorialShootIntro ||
			menu == MenuState::TutorialStage3Choice ||
			menu == MenuState::TutorialStage3Retry ||
			menu == MenuState::TutorialCombatComplete);

	const vec3 tutorial_ink = food_dialog
		? visual_theme::panelInk()
		: vec3(1.f);

	// Draw the tutorial panel according to the active theme.
	if (food_dialog) {
		drawUISprite(
			TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
			{ cx, cy },
			{ 960.f, 440.f },
			ui_projection
		);
	}
	else {
		drawUIRectangle(
			{ cx, cy },
			{ 800.f, 340.f },
			{ 0.12f, 0.16f, 0.22f },
			ui_projection
		);
	}

	if (menu == MenuState::TutorialChoice ||
		menu == MenuState::TutorialStage3Choice ||
		menu == MenuState::TutorialStage3Retry) {

		const bool stage3_choice =
			menu == MenuState::TutorialStage3Choice;

		const bool stage3_retry =
			menu == MenuState::TutorialStage3Retry;

		if (stage3_choice) {
			drawMenuLabel("WATCH YOUR HP (BOTTOM LEFT)",
				{ cx, cy - 40.f }, ui_projection, 2.f, tutorial_ink);

			drawMenuLabel("DODGE ENEMIES AND BULLETS",
				{ cx, cy }, ui_projection, 2.f, tutorial_ink);
		}

		// Draw the title using the active theme's text colour.
		drawMenuLabel(
			stage3_retry ? "RETRY BASIC COMBAT?" :
			(stage3_choice ? "READY FOR COMBAT?" : "ENTER TUTORIAL?"),
			{ cx, cy - 95.f },
			ui_projection,
			4.f,
			tutorial_ink
		);

		// Draw tutorial buttons according to the active visual theme.
		if (food_dialog) {
			// Yes button
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx - 170.f, cy + 60.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				"YES",
				{ cx - 170.f, cy + 65.f },
				ui_projection,
				3.f,
				visual_theme::buttonInk()
			);

			// Skip or Main Menu button
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx + 170.f, cy + 60.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				(stage3_choice || stage3_retry) ? "MAIN MENU" : "SKIP",
				{ cx + 170.f, cy + 65.f },
				ui_projection,
				(stage3_choice || stage3_retry) ? 2.5f : 3.f,
				visual_theme::buttonInk()
			);
		}
		else {
			// Preserve the original Classic tutorial buttons.
			drawUIRectangle(
				{ cx - 170.f, cy + 60.f },
				{ 300.f, 80.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"YES",
				{ cx - 170.f, cy + 60.f },
				ui_projection
			);

			drawUIRectangle(
				{ cx + 170.f, cy + 60.f },
				{ 300.f, 80.f },
				{ 0.26f, 0.40f, 0.68f },
				ui_projection
			);

			drawMenuLabel(
				(stage3_choice || stage3_retry) ? "MAIN MENU" : "SKIP",
				{ cx + 170.f, cy + 60.f },
				ui_projection,
				(stage3_choice || stage3_retry) ? 2.5f : 3.f
			);
		}

		// Draw the return instruction based on the theme
		drawMenuLabel(
			(stage3_choice || stage3_retry) ? "ESC TO MAIN MENU" : "ESC TO RETURN",
			{ cx, cy + 125.f },
			ui_projection,
			2.f,
			tutorial_ink
		);
	}

	else if (menu == MenuState::TutorialEnemyIntro) {

		drawMenuLabel(
			"READY FOR STAGE 2?",
			{ cx, cy - 95.f },
			ui_projection
		);

		drawMenuLabel(
			"BASIC ENEMIES HAVE HP",
			{ cx, cy - 40.f },
			ui_projection,
			2.5f
		);

		drawActionHint(
			"SHOOT ALL 3 ENEMIES",
			{ cx, cy },
			ui_projection,
			2.5f
		);

		drawUIRectangle(
			{ cx - 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"YES",
			{ cx - 170.f, cy + 60.f },
			ui_projection
		);

		drawUIRectangle(
			{ cx + 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.70f, 0.42f, 0.30f },
			ui_projection
		);

		drawMenuLabel(
			"BACK TO STAGE 1",
			{ cx + 170.f, cy + 60.f },
			ui_projection,
			2.4f
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 125.f },
			ui_projection,
			2.f
		);
	}

	else if (menu == MenuState::TutorialShootIntro) {

		// Draw the shooting practice title using the active theme.
		drawTutorialInstructionLabel(
			"SHOOTING PRACTICE",
			{ cx, cy - 110.f },
			4.f
		);

		drawActionHint(
			"MOVE MOUSE TO AIM",
			{ cx, cy - 70.f },
			ui_projection,
			3.f
		);

		drawActionHint(
			"LEFT CLICK TO SHOOT THE ENEMY",
			{ cx, cy - 25.f },
			ui_projection,
			2.6f
		);

		drawActionHint(
			"HOLD LEFT CLICK TO KEEP SHOOT",
			{ cx, cy + 15.f },
			ui_projection,
			3.4f
		);

		// Draw the Start button using the active theme.
		if (food_dialog) {

			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				"START",
				{ cx, cy + 85.f },
				ui_projection,
				4.f,
				visual_theme::buttonInk()
			);
		}
		else {

			drawUIRectangle(
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"START",
				{ cx, cy + 80.f },
				ui_projection
			);
		}

		drawTutorialInstructionLabel(
			"ESC TO RETURN",
			{ cx, cy + 145.f },
			2.f
		);
		}

	else if (menu == MenuState::TutorialStage4Complete) {

		drawMenuLabel(
			"ABILITY PRACTICE COMPLETE",
			{ cx, cy - 100.f },
			ui_projection
		);

		drawMenuLabel(
			"CHOOSE WHAT TO DO NEXT",
			{ cx, cy - 25.f },
			ui_projection, 2.5f
		);

		// Stage 5 button
		drawUIRectangle(
			{ cx - 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"GO TO STRUCTURES",
			{ cx - 170.f, cy + 60.f },
			ui_projection, 2.1f
		);

		// Practice again button
		drawUIRectangle(
			{ cx + 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.70f, 0.42f, 0.30f },
			ui_projection
		);

		drawMenuLabel(
			"TRY AGAIN",
			{ cx + 170.f, cy + 60.f },
			ui_projection, 2.3f
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 130.f },
			ui_projection, 2.f
		);
	}
	else if (menu == MenuState::TutorialStage5Intro) {

		drawMenuLabel(
			"STAGE 2 - LEVEL UP",
			{ cx, cy - 100.f }, ui_projection
		);

		drawMenuLabel(
			"DEFEAT 2 ENEMIES TO EARN XP",
			{ cx, cy - 35.f }, ui_projection, 2.5f
		);

		drawMenuLabel(
			"CHOOSE ONE STAT TO UPGRADE",
			{ cx, cy + 5.f }, ui_projection, 2.f
		);

		// Start button
		drawUIRectangle(
			{ cx, cy + 80.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"START",
			{ cx, cy + 80.f }, ui_projection
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 145.f }, ui_projection, 2.f
		);
	}

	else if (menu == MenuState::TutorialCombatComplete) {

		drawMenuLabel(
			"COMBAT AND LEVEL UP COMPLETE",
			{ cx, cy - 110.f },
			ui_projection, 3.f, tutorial_ink
		);

		// Show the actual stat change.
		const StatUpgradeInfo& info =
			StatUpgradeSystem::getInfo(
				screen.tutorial_stage5_choice
			);

		const std::string change =
			std::string(info.stat_label) +
			formatTutorialStatValue(screen.tutorial_stage5_before) +
			" TO " +
			formatTutorialStatValue(screen.tutorial_stage5_after);

		drawMenuLabel(
			change,
			{ cx, cy - 48.f },
			ui_projection, 2.8f, tutorial_ink
		);

		drawMenuLabel(
			"XP RESETS - EARN MORE TO LEVEL UP AGAIN",
			{ cx, cy + 5.f },
			ui_projection, 2.f, tutorial_ink
		);

		// Draw the map tutorial button using the active theme.
		if (food_dialog) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				"CONTINUE",
				{ cx, cy + 85.f },
				ui_projection, 3.f,
				visual_theme::buttonInk()
			);
		}
		else {
			drawUIRectangle(
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"CONTINUE",
				{ cx, cy + 80.f },
				ui_projection, 3.f
			);
		}

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 145.f },
			ui_projection, 2.f, tutorial_ink
		);
	}

	else if (menu == MenuState::TutorialStage5Complete) {

		drawMenuLabel(
			"LEVEL UP COMPLETE",
			{ cx, cy - 100.f }, ui_projection
		);

		drawMenuLabel(
			"CHOOSE WHAT TO DO NEXT",
			{ cx, cy - 25.f }, ui_projection, 2.5f
		);

		// Go to Stage 6
		drawUIRectangle(
			{ cx - 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"GO TO MAP",
			{ cx - 170.f, cy + 60.f },
			ui_projection, 2.1f
		);

		// Retry Stage 5
		drawUIRectangle(
			{ cx + 170.f, cy + 60.f },
			{ 300.f, 80.f },
			{ 0.70f, 0.42f, 0.30f },
			ui_projection
		);

		drawMenuLabel(
			"TRY AGAIN",
			{ cx + 170.f, cy + 60.f },
			ui_projection, 2.1f
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 130.f }, ui_projection, 2.f
		);
	}
	else if (menu == MenuState::TutorialStage6Intro) {

		drawMenuLabel(
			"STRUCTURES",
			{ cx, cy - 100.f }, ui_projection
		);

		drawMenuLabel(
			"THERE ARE 3 STRUCTURES",
			{ cx, cy - 65.f }, ui_projection, 2.5f
		);

		drawMenuLabel(
			"DEFEAT ENEMIES TO EARN REWARDS",
			{ cx, cy - 20.f }, ui_projection, 2.f
		);

		drawMenuLabel(
			"CLEAR ONE TO UNLOCK THE NEXT",
			{ cx, cy + 15.f }, ui_projection, 2.f
		);

		drawUIRectangle(
			{ cx, cy + 80.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"START",
			{ cx, cy + 80.f }, ui_projection, 2.5f
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 145.f }, ui_projection, 2.f
		);
	}

	else if (menu == MenuState::TutorialStage4Intro) {

		// Stage 4 introduction
		drawMenuLabel(
			"ABILITIES PRACTICE",
			{ cx, cy - 105.f },
			ui_projection
		);

		drawActionHint(
			"RIGHT CLICK TO USE ABILITY",
			{ cx, cy - 65.f }, ui_projection, 2.4f
		);

		drawMenuLabel(
			"USE ABILITY 2 TIMES",
			{ cx, cy - 25.f }, ui_projection, 2.5f
		);

		drawMenuLabel(
			"THEN CLEAR ALL OR CLICK SKIP",
			{ cx, cy + 15.f }, ui_projection, 1.9f
		);

		// Start button
		drawUIRectangle(
			{ cx, cy + 80.f },
			{ 300.f, 80.f },
			{ 0.25f, 0.55f, 0.40f },
			ui_projection
		);

		drawMenuLabel(
			"START",
			{ cx, cy + 80.f },
			ui_projection
		);

		drawMenuLabel(
			"ESC TO MAIN MENU",
			{ cx, cy + 145.f },
			ui_projection,
			2.f
		);
	}

	else {

		// Combined movement, aiming and shooting guide
		drawMenuLabel(
			"STAGE 1 - COMBAT AND LEVEL UP",
			{ cx, cy - 120.f },
			ui_projection, 3.f, tutorial_ink
		);

		// Use theme-dependent colours
		const vec3 hint_color = food_dialog
			? vec3(0.92f, 0.80f, 0.55f)
			: vec3(0.70f, 0.42f, 0.30f);

		// Highlight WASD controls.
		drawUIRectangle(
			{ cx, cy - 72.f },
			{ 520.f, 42.f },
			hint_color,
			ui_projection
		);

		drawMenuLabel(
			"WASD TO MOVE",
			{ cx, cy - 72.f },
			ui_projection, 3.f, tutorial_ink
		);

		// Highlight shooting controls.
		drawUIRectangle(
			{ cx, cy - 10.f },
			{ 520.f, 42.f },
			hint_color,
			ui_projection
		);

		drawMenuLabel(
			"HOLD LEFT CLICK TO SHOOT",
			{ cx, cy - 10.f },
			ui_projection, 2.7f, tutorial_ink
		);

		// Draw the Start button based on the active theme.
		if (food_dialog) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				ui_projection
			);

			drawMenuLabel(
				"START",
				{ cx, cy + 85.f },
				ui_projection,
				4.f,
				visual_theme::buttonInk()
			);
		}
		else {
			drawUIRectangle(
				{ cx, cy + 80.f },
				{ 300.f, 80.f },
				{ 0.25f, 0.55f, 0.40f },
				ui_projection
			);

			drawMenuLabel(
				"START",
				{ cx, cy + 80.f },
				ui_projection
			);
		}

		drawMenuLabel(
			"ESC TO RETURN",
			{ cx, cy + 145.f },
			ui_projection, 2.f, tutorial_ink
		);
	}
}
