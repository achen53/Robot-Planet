// internal
#include "render_system.hpp"
#include "tutorial_system.hpp"
#include "ability_system.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <glm/common.hpp>
#include "start_menu_layout.hpp"
#include "preparation_menu_layout.hpp"

#include "tiny_ecs_registry.hpp"
#include "weapon_system.hpp"
#include "stat_upgrade_system.hpp"
#include "dialog_menu_layout.hpp"
#include "settings_menu_layout.hpp"
#include "ability_menu_layout.hpp"
#include "game_settings.hpp"
#include "map_generation_system.hpp"
#include "damage_system.hpp"
#include "food_boss_layout.hpp"
#include "classic_boss_layout.hpp"
#include "player_weapon_art.hpp"
#include "classic_enemy_art.hpp"
#include "food_enemy_art.hpp"

// Draw rotating Food Planet boss weapons without adding ECS entities.
void RenderSystem::drawFoodBossTubes(
	Entity entity, vec2 draw_scale,
	const mat3& projection, bool foreground)
{
	const BossBehavior& boss =
		registry.bossBehaviours.get(entity);

	const Motion& motion =
		registry.motions.get(entity);

	const float body_size = std::abs(draw_scale.x);

	constexpr float pi = 3.14159265359f;
	constexpr float half_pi = pi / 2.f;

	const auto attack = static_cast<AttackType>(
		registry.enemies.get(entity).current_attack_state
		);

	// Match the existing boss damage flash.
	const vec3 tint = registry.hitFlashes.has(entity)
		? vec3(1.f, 0.f, 0.f)
		: vec3(1.f);

	const auto ease = [](float progress) {
		progress = std::clamp(progress, 0.f, 1.f);
		return progress * progress * (3.f - 2.f * progress);
		};

	const auto direction_at = [](float angle) -> vec2 {
		return { std::cos(angle), std::sin(angle) };
		};

	const auto rotate_offset = [](vec2 offset, float angle) -> vec2 {
		const float c = std::cos(angle);
		const float s = std::sin(angle);

		return {
			offset.x * c - offset.y * s,
			offset.x * s + offset.y * c
		};
		};

	// Track the player's position independently of body rotation.
	float aim_angle = motion.angle;

	if (!registry.players.entities.empty()) {

		const Entity player = registry.players.entities.front();

		if (registry.motions.has(player)) {

			const vec2 direction =
				registry.motions.get(player).position -
				motion.position;

			if (glm::dot(direction, direction) > 0.001f) {
				aim_angle = std::atan2(
					direction.y, direction.x
				);
			}
		}
	}

	// Orbit attacks fire inward, not directly toward the player.
	const float orbit_angle =
		(attack == AttackType::Orbit ||
			attack == AttackType::OrbitEntry)
		? motion.angle
		: aim_angle;

	// Draw the guided missile launcher using the shared muzzle layout.
	if (foreground) {

		if (boss.food_launcher_extension <= 0.001f)
			return;

		const auto pose = food_boss_layout::launcher(
			motion,
			aim_angle,
			boss.food_launcher_extension,
			boss.tracking_fire_timer_ms
		);

		drawUISprite(
			pose.texture,
			pose.center,
			vec2(pose.size),
			projection,
			tint,
			vec2(1.f),
			pose.angle
		);

		return;
	}

	// Draw the four rotating wall cannons close to the burger body.
	if (boss.food_wall_extension > 0.001f) {

		for (int i = 0; i < 4; ++i) {

			const auto pose = food_boss_layout::cross(
				motion,
				boss.wall_visual_angle,
				i,
				boss.food_wall_extension
			);

			drawUISprite(
				pose.texture,
				pose.center,
				vec2(pose.size),
				projection,
				tint,
				vec2(1.f),
				pose.angle
			);
		}
	}

	// Draw paired cannons using the shared attachment layout.
	const auto draw_pair = [&](
		float extension, float angle, bool angled)
		{
			if (extension <= 0.001f)
				return;

			for (int side : { -1, 1 }) {

				const auto pose = food_boss_layout::pair(
					motion,
					angle,
					extension,
					boss.burst_fire_timer_ms,
					angled,
					side
				);

				drawUISprite(
					pose.texture,
					pose.center,
					vec2(pose.size),
					projection,
					tint,
					vec2(1.f),
					pose.angle
				);
			}
		};

	// Orbit cannons follow the inward attack direction.
	draw_pair(
		boss.food_angled_extension,
		orbit_angle,
		true
	);

	// Draw a visual 5-pipe folding fan for the Burst attack.
	if (boss.food_straight_extension > 0.001f) {

		for (int i = 0; i < 5; ++i) {

			const auto pose = food_boss_layout::burstFan(
				motion,
				aim_angle,
				boss.food_straight_extension,
				boss.burst_fire_timer_ms,
				i
			);

			drawUISprite(
				pose.texture,
				pose.center,
				vec2(pose.size),
				projection,
				tint,
				vec2(1.f),
				pose.angle
			);
		}
	}
}

void RenderSystem::drawTexturedMesh(Entity entity,
	const mat3& projection)
{
	if (registry.bossBehaviours.has(entity)) {
		const BossBehavior& boss = registry.bossBehaviours.get(entity);
		if (boss.overload_radius > 0.f && boss.overload_entry_remaining_ms <= 0.f)
			return;
	}

	Motion& motion = registry.motions.get(entity);

	// Display Food Planet entrances and upgrade rewards.
	if (visual_theme::isFoodPlanet()) {

		// Ketchup represents locked doors and cheese represents open doors.
		if (registry.teleporters.has(entity)) {

			const Teleporter& teleporter =
				registry.teleporters.get(entity);

			const TEXTURE_ASSET_ID texture =
				teleporter.enabled
				? TEXTURE_ASSET_ID::FOOD_ENTRANCE_CHEESE
				: TEXTURE_ASSET_ID::FOOD_ENTRANCE_KETCHUP;

			// Compensate for the transparent padding.
			// Preserve the original artwork proportions.
			const float sprite_size =
				std::abs(motion.scale.x) * 256.f / 240.f;

			drawUISprite(
				texture,
				motion.position,
				vec2(sprite_size),
				projection
			);

			return;
		}

		// Select the reward artwork from its existing upgrade type.
		if (registry.upgradeDrops.has(entity)) {

			const UpgradeDrop& drop =
				registry.upgradeDrops.get(entity);

			const TEXTURE_ASSET_ID texture =
				drop.type == UpgradeDropType::Ability
				? TEXTURE_ASSET_ID::FOOD_DROP_SUSHI
				: TEXTURE_ASSET_ID::FOOD_DROP_BISCUIT;

			// Enlarge the artwork slightly for better visibility.
			// Keep the original pickup collision radius.
			const float sprite_size =
				std::abs(motion.scale.x) * 1.2f;

			drawUISprite(
				texture,
				motion.position,
				vec2(sprite_size),
				projection
			);

			return;
		}
	}

	// Display weapon-specific ground pickup artwork.
	if (registry.weaponPickups.has(entity)) {

		const WeaponType type =
			registry.weaponPickups.get(entity).type;

		const TEXTURE_ASSET_ID icon =
			player_weapon_art::pickup(type);

		if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT) {

			// All weapon pickup icons use matching square canvases.
			const vec2 pickup_size = { 48.f, 48.f };

			drawUISprite(
				icon,
				motion.position,
				pickup_size,
				projection
			);

			return;
		}
	}

	// Identify the Food Planet Croissant Shielder.
	const bool is_food_shielder =
		visual_theme::isFoodPlanet() &&
		registry.enemies.has(entity) &&
		registry.enemies.get(entity).type == EnemyType::Shielder;

	// Align the artwork without moving the actual enemy.
	Transform transform;

	transform.translate(
		motion.position +
		(is_food_shielder
			? food_enemy_art::shielderDrawOffset(motion)
			: vec2(0.f))
	);

	// Choose the drawing pose independently of collision geometry.
	const bool food_theme = visual_theme::isFoodPlanet();
	const bool is_player = registry.players.has(entity);

	const bool is_basic_enemy = registry.enemies.has(entity) &&
		is_burger_enemy_type(registry.enemies.get(entity).type);

	const bool is_dasher = registry.enemies.has(entity) &&
		registry.enemies.get(entity).type == EnemyType::Dasher;

	const bool is_ranged = registry.enemies.has(entity) &&
		is_soda_enemy_type(registry.enemies.get(entity).type);

	const bool is_food_variant =
		food_theme &&
		registry.enemies.has(entity) &&
		food_enemy_art::isVariant(
			registry.enemies.get(entity).type
		);

	// Only Classic uses the new upright enemy variants.
	const bool is_classic_variant =
		!food_theme &&
		registry.enemies.has(entity) &&
		classic_enemy_art::isVariant(
			registry.enemies.get(entity).type
		);

	// Identify the Food Planet Donut Sprayer.
	const bool is_food_sprayer =
		food_theme &&
		registry.enemies.has(entity) &&
		registry.enemies.get(entity).type == EnemyType::Sprayer;

	// Keep the Donut body upright while its fork rotates.
	const bool is_upright_enemy =
		is_basic_enemy ||
		is_dasher ||
		is_classic_variant ||
		is_food_variant ||
		is_food_sprayer;

	const bool uses_custom_size =
		is_basic_enemy ||
		is_dasher ||
		is_ranged ||
		is_food_variant;

	// Keep the hand-drawn Burger Boss upright.
	const bool is_food_boss =
		food_theme && registry.bossBehaviours.has(entity);

	float draw_angle =
		(is_player || is_upright_enemy || is_food_boss)
		? 0.f
		: motion.angle;

	// Align the Classic boss body with its modular fan cannons.
	if (!food_theme && registry.bossBehaviours.has(entity)) {

		const BossBehavior& boss =
			registry.bossBehaviours.get(entity);

		const auto attack = static_cast<AttackType>(
			registry.enemies.get(entity).current_attack_state
			);

		// Face the fan direction before the cannons begin deploying.
		const bool fan_attack =
			attack == AttackType::Burst ||
			attack == AttackType::OrbitEntry ||
			attack == AttackType::Orbit;

		const bool fan_retracting =
			boss.classic_fan_extension > 0.001f &&
			boss.classic_launcher_extension <= 0.001f;

		if (fan_attack || fan_retracting) {
			draw_angle = boss.classic_fan_aim;
		}
	}

	// Dashers aim toward the player in both visual themes.
	if (is_dasher) {
		draw_angle = motion.angle;
	}

	// Only Food Planet projectiles require spinning artwork.
	if (food_theme && registry.projectiles.has(entity)) {
		draw_angle = registry.projectiles.get(entity).visual_rotation;
	}

	transform.rotate(draw_angle);

	// Drawing changes never modify the entity's stored Motion or collider.
	vec2 draw_scale = motion.scale;

	// Enlarge Food Planet sauce artwork without changing tower collision.
	if (food_theme &&
		registry.enemies.has(entity) &&
		registry.enemies.get(entity).type == EnemyType::BossPillar) {

		draw_scale = glm::abs(motion.scale) * 2.5f;
	}

	// Compensate for transparent padding only on tomato sprites.
	// Classic circles already match the projectile's stored dimensions.
	if (food_theme && registry.projectiles.has(entity))
		draw_scale *= 2200.f / 2007.f;

	// Preserve the original visual multiplier for other enemies.
	if (registry.enemies.has(entity) && !uses_custom_size &&
		registry.enemies.get(entity).type != EnemyType::BossPillar) {

		draw_scale *= ENEMY_SPRITE_SCALE;
	}

	// Restore the original M4 drawing dimensions for Classic melee enemies.
	// Keep larger Shielder variants proportional to Basic enemies.
	if (!food_theme && is_basic_enemy) {
		draw_scale *=
			(50.f * ENEMY_SPRITE_SCALE) / BASIC_ENEMY_SPRITE_SIZE;
	}
	else if (!food_theme && is_dasher) {
		draw_scale *=
			(75.f * ENEMY_SPRITE_SCALE) / DASHER_SPRITE_SIZE;
	}
	else if (!food_theme && is_ranged) {
		// Match the original Classic cannon size and its muzzle position.
		draw_scale = glm::abs(draw_scale) *
			CLASSIC_RANGED_DRAW_SCALE;
	}

	// Give the Croissant Shielder its own drawing dimensions.
	if (is_food_shielder) {
		draw_scale = food_enemy_art::shielderDrawSize(motion);
	}

	// Give the new Classic enemies their own drawing dimensions.
	if (is_classic_variant) {

		const EnemyType type =
			registry.enemies.get(entity).type;

		draw_scale = classic_enemy_art::drawSize(
			motion, type
		);

		// Face the player without rotating the robot upside down.
		if (!registry.players.entities.empty()) {

			const Entity player =
				registry.players.entities.front();

			if (registry.motions.has(player)) {

				draw_scale.x *= classic_enemy_art::facing(
					motion,
					classic_enemy_art::lookTarget(
						registry.enemies.get(entity), motion,
						registry.motions.get(player).position)
				);
			}
		}
	}
	else if (is_food_sprayer) {

		draw_scale = food_enemy_art::sprayerDrawSize(motion);

		// Mirror the Donut so its armed side faces the player.
		if (!registry.players.entities.empty()) {

			const Entity player =
				registry.players.entities.front();

			if (registry.motions.has(player)) {

				draw_scale.x *= food_enemy_art::sprayerFacing(
					motion,
					registry.motions.get(player).position
				);
			}
		}
	}
	else if (is_food_variant) {

		const EnemyType type =
			registry.enemies.get(entity).type;

		draw_scale = food_enemy_art::drawSize(
			motion, type
		);

		// Face the player without rotating the body itself.
		if (!registry.players.entities.empty()) {

			const Entity player =
				registry.players.entities.front();

			if (registry.motions.has(player)) {

				draw_scale.x *= food_enemy_art::facing(
					motion,
					registry.motions.get(player).position
				);
			}
		}
	}
	else if (is_player) {

		// Both themes share the original player sprite dimensions.
		constexpr float player_sprite_size = 96.f;

		const float facing =
			std::cos(motion.angle) < 0.f ? -1.f : 1.f;

		draw_scale.x = player_sprite_size * facing;
		draw_scale.y = player_sprite_size;
	}
	else if (is_dasher) {

		// Classic artwork faces right; Onion artwork faces left.
		draw_scale.x = std::abs(draw_scale.x) *
			(food_theme ? -1.f : 1.f);

		// Flip vertically when aiming left, just like the player's weapon.
		draw_scale.y = std::abs(draw_scale.y) *
			(std::cos(draw_angle) < 0.f ? -1.f : 1.f);
	}
	else if (is_upright_enemy) {
		// Food Burger artwork faces left; Croissant and Sushi face right.
		const float facing =
			std::cos(motion.angle) < 0.f ? -1.f : 1.f;

		const bool food_shielder =
			food_theme &&
			registry.enemies.has(entity) &&
			registry.enemies.get(entity).type == EnemyType::Shielder;

		const bool food_sniper =
			food_theme &&
			registry.enemies.has(entity) &&
			registry.enemies.get(entity).type == EnemyType::Sniper;

		const bool artwork_faces_left =
			food_theme && !food_shielder && !food_sniper;

		draw_scale.x = std::abs(draw_scale.x) *
			(artwork_faces_left ? -facing : facing);

		draw_scale.y = std::abs(draw_scale.y);
	}

	// Keep the Burger Boss upright while facing the player.
	if (is_food_boss && !registry.players.entities.empty()) {

		const Entity player = registry.players.entities.front();

		if (registry.motions.has(player)) {

			const Motion& player_motion =
				registry.motions.get(player);

			const float facing =
				player_motion.position.x < motion.position.x
				? -1.f : 1.f;

			// The original Burger Boss artwork faces right.
			draw_scale.x = std::abs(draw_scale.x) * facing;
		}
	}

	// Draw Food Planet's independent tube attachments.
	if (is_food_boss) {
		drawFoodBossTubes(
			entity, draw_scale, projection, false
		);
	}

	// Draw Classic's four rotating cannons behind its armored body.
	else if (registry.bossBehaviours.has(entity)) {

		const BossBehavior& boss =
			registry.bossBehaviours.get(entity);

		if (boss.classic_wall_extension > 0.001f) {

			constexpr float half_pi = 1.57079632679f;

			const vec3 tint = registry.hitFlashes.has(entity)
				? vec3(1.f, 0.f, 0.f)
				: vec3(1.f);

			for (int i = 0; i < 4; ++i) {

				const float angle =
					boss.wall_visual_angle + i * half_pi;

				const auto pose = classic_boss_layout::wallCannon(
					motion,
					angle,
					boss.classic_wall_extension
				);

				drawUISprite(
					TEXTURE_ASSET_ID::CLASSIC_BOSS_TUBE,
					pose.center,
					vec2(pose.size),
					projection,
					tint,
					vec2(1.f),
					pose.angle
				);
			}
		}
	}

	// Draw Classic's folding fan and single tracking launcher.
	if (!food_theme && registry.bossBehaviours.has(entity)) {

		const BossBehavior& boss =
			registry.bossBehaviours.get(entity);

		const vec3 tint = registry.hitFlashes.has(entity)
			? vec3(1.f, 0.f, 0.f)
			: vec3(1.f);

		// Burst and Orbit share the same five-pipe fan.
		if (boss.classic_fan_extension > 0.001f) {

			for (int i : { 0, 4, 1, 3, 2 }) {

				const auto pose = classic_boss_layout::fanCannon(
					motion,
					boss.classic_fan_aim,
					boss.classic_fan_extension,
					boss.burst_fire_timer_ms,
					boss.classic_fan_spacing_degrees,
					i
				);

				drawUISprite(
					TEXTURE_ASSET_ID::CLASSIC_BOSS_TUBE,
					pose.center,
					vec2(pose.size),
					projection,
					tint,
					vec2(1.f),
					pose.angle
				);
			}
		}

		// Draw the compact heavy tracking missile launcher.
		if (boss.classic_launcher_extension > 0.001f) {

			const auto pose = classic_boss_layout::trackingCannon(
				motion,
				motion.angle,
				boss.classic_launcher_extension,
				boss.tracking_fire_timer_ms
			);

			// Shorten the barrel while preserving its heavy appearance.
			const vec2 launcher_size = {
				pose.size,
				pose.size * 1.25f
			};

			drawUISprite(
				TEXTURE_ASSET_ID::CLASSIC_BOSS_TUBE,
				pose.center,
				launcher_size,
				projection,
				tint,
				vec2(1.f),
				pose.angle
			);
		}
	}

	transform.scale(draw_scale);

	assert(registry.renderRequests.has(entity));
	const RenderRequest& render_request = registry.renderRequests.get(entity);

	const GLuint used_effect_enum = (GLuint)render_request.used_effect;
	assert(used_effect_enum != (GLuint)EFFECT_ASSET_ID::EFFECT_COUNT);
	const GLuint program = (GLuint)effects[used_effect_enum];

	// Reuse cached locations for the active shader.
	const ShaderLocations& loc = shader_locations[used_effect_enum];

	// Setting shaders
	glUseProgram(program);
	debug_gl_check();

	// The cheese pattern repeats independently of the wall/collision tile grid.
	// Other sprites keep their original texture coordinates.
	if (render_request.used_effect == EFFECT_ASSET_ID::TEXTURED) {

		vec2 repeat = { 1.f, 1.f };

		// Both floor types use cheese in Food Planet.
		const bool is_floor =
			render_request.used_texture == TEXTURE_ASSET_ID::FLOOR_SAND ||
			render_request.used_texture == TEXTURE_ASSET_ID::FLOOR_STEEL;

		if (is_floor) {
			const float tile_size = visual_theme::isFoodPlanet()
				? map_generation::ground_texture_world_size
				: map_generation::tile_size;

			repeat = motion.scale / tile_size;
		}
		// Boundary artwork is shared between both themes.
		else if (
			render_request.used_texture == TEXTURE_ASSET_ID::BOUNDARY_N ||
			render_request.used_texture == TEXTURE_ASSET_ID::BOUNDARY_E ||
			render_request.used_texture == TEXTURE_ASSET_ID::BOUNDARY_S ||
			render_request.used_texture == TEXTURE_ASSET_ID::BOUNDARY_W) {

			repeat = motion.scale / map_generation::tile_size;
		}

		// Send the repeat amount to the texture shader.
		glUniform2f(
			loc.uv_repeat,
			repeat.x,
			repeat.y
		);
	}

	assert(render_request.used_geometry != GEOMETRY_BUFFER_ID::GEOMETRY_COUNT);
	const GLuint vbo = vertex_buffers[(GLuint)render_request.used_geometry];
	const GLuint ibo = index_buffers[(GLuint)render_request.used_geometry];

	// Setting vertex and index buffers
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
	debug_gl_check();

	// Input data location as in the vertex buffer
	if (render_request.used_effect == EFFECT_ASSET_ID::TEXTURED)
	{
		GLint in_position_loc = loc.in_position;
		GLint in_texcoord_loc = loc.in_texcoord;
		debug_gl_check();
		assert(in_texcoord_loc >= 0);

		glEnableVertexAttribArray(in_position_loc);
		glVertexAttribPointer(in_position_loc, 3, GL_FLOAT, GL_FALSE,
			sizeof(TexturedVertex), (void*)0);
		debug_gl_check();

		glEnableVertexAttribArray(in_texcoord_loc);
		glVertexAttribPointer(
			in_texcoord_loc, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedVertex),
			(void*)sizeof(
				vec3)); // note the stride to skip the preceeding vertex position

		// Enabling and binding texture to slot 0
		glActiveTexture(GL_TEXTURE0);
		debug_gl_check();

		assert(registry.renderRequests.has(entity));
		// Show a different boss sprite based on its current attack.
		TEXTURE_ASSET_ID texture = render_request.used_texture;

		// Resolve the Classic variant's artwork from its current AI state.
		if (is_classic_variant) {

			texture = classic_enemy_art::frame(
				registry.enemies.get(entity),
				motion
			);
		}

		// Replace environment and structure artwork only in Food Planet.
		if (visual_theme::isFoodPlanet()) {
			switch (texture) {

				// Use the original hand-drawn Structure 1 artwork.
			case TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER:
				texture = TEXTURE_ASSET_ID::FOOD_STRUCTURE_01;
				break;
				// Preserve the existing artwork until the hand-drawn
				// Food Planet structures are completed.
			case TEXTURE_ASSET_ID::STRUCTURE_REACTOR_HUB:
				texture = TEXTURE_ASSET_ID::FOOD_STRUCTURE_02;
				break;

			case TEXTURE_ASSET_ID::STRUCTURE_COMMAND_CORE:
				texture = TEXTURE_ASSET_ID::FOOD_STRUCTURE_03;
				break;
				// Regular wall blocks and horizontal connections.
			case TEXTURE_ASSET_ID::WALL_BLOCK:
			case TEXTURE_ASSET_ID::WALL_STRAIGHT_H:
			case TEXTURE_ASSET_ID::BOUNDARY_N:
			case TEXTURE_ASSET_ID::BOUNDARY_S:
				texture = TEXTURE_ASSET_ID::FOOD_BOUNDARY_HORIZONTAL;
				break;

				// Vertical wall connections and map boundaries.
			case TEXTURE_ASSET_ID::WALL_STRAIGHT_V:
			case TEXTURE_ASSET_ID::BOUNDARY_E:
			case TEXTURE_ASSET_ID::BOUNDARY_W:
				texture = TEXTURE_ASSET_ID::FOOD_BOUNDARY_VERTICAL;
				break;

				// Reuse the square burger block until dedicated corner art is ready.
			case TEXTURE_ASSET_ID::WALL_CORNER_NW:
			case TEXTURE_ASSET_ID::WALL_CORNER_NE:
			case TEXTURE_ASSET_ID::WALL_CORNER_SE:
			case TEXTURE_ASSET_ID::WALL_CORNER_SW:
			case TEXTURE_ASSET_ID::BOUNDARY_CORNER_NW:
			case TEXTURE_ASSET_ID::BOUNDARY_CORNER_NE:
			case TEXTURE_ASSET_ID::BOUNDARY_CORNER_SE:
			case TEXTURE_ASSET_ID::BOUNDARY_CORNER_SW:
				texture = TEXTURE_ASSET_ID::FOOD_BOUNDARY_HORIZONTAL;
				break;

			default:
				break;
			}
		}

		// Resolve floor artwork at draw time rather than map-generation time.
		// This allows the theme to change without rebuilding the world.
		if (texture == TEXTURE_ASSET_ID::FLOOR_SAND) {
			texture = visual_theme::isFoodPlanet()
				? TEXTURE_ASSET_ID::FLOOR_SAND
				: TEXTURE_ASSET_ID::CLASSIC_FLOOR_SAND;
		}
		else if (texture == TEXTURE_ASSET_ID::FLOOR_STEEL &&
			visual_theme::isFoodPlanet()) {

			texture = TEXTURE_ASSET_ID::FLOOR_SAND;
		}

		// Food Planet uses its own hand-drawn boss animation.
		if (is_food_boss) {
			const BossBehavior& boss =
				registry.bossBehaviours.get(entity);

			static constexpr std::array<TEXTURE_ASSET_ID, 8> food_boss_frames = {
				TEXTURE_ASSET_ID::FOOD_BOSS_01,
				TEXTURE_ASSET_ID::FOOD_BOSS_BETWEEN_01_02,

				TEXTURE_ASSET_ID::FOOD_BOSS_02,
				TEXTURE_ASSET_ID::FOOD_BOSS_BETWEEN_02_03,

				TEXTURE_ASSET_ID::FOOD_BOSS_03,
				TEXTURE_ASSET_ID::FOOD_BOSS_BETWEEN_03_04,

				TEXTURE_ASSET_ID::FOOD_BOSS_04,
				TEXTURE_ASSET_ID::FOOD_BOSS_BETWEEN_04_01
			};

			texture = food_boss_frames[
				std::clamp(boss.visual_frame, 0, 7)
			];
		}
		// Classic uses the modular body without permanently attached cannons.
		// All attack-specific cannons are drawn independently.
		else if (registry.bossBehaviours.has(entity)) {

			const BossBehavior& boss =
				registry.bossBehaviours.get(entity);

			static constexpr std::array<TEXTURE_ASSET_ID, 4> body_frames = {
				TEXTURE_ASSET_ID::CLASSIC_BOSS_BASE_01,
				TEXTURE_ASSET_ID::CLASSIC_BOSS_BASE_02,
				TEXTURE_ASSET_ID::CLASSIC_BOSS_BASE_03,
				TEXTURE_ASSET_ID::CLASSIC_BOSS_BASE_04
			};

			texture = body_frames[
				std::clamp(boss.visual_frame, 0, 3)
			];
		}

		// Bind the selected texture for all textured entities.
		GLuint texture_id = texture_gl_handles[(GLuint)texture];
		glBindTexture(GL_TEXTURE_2D, texture_id);
		debug_gl_check();
	}
	else if (render_request.used_effect == EFFECT_ASSET_ID::COLOURED)
	{
		// The solid colour shader only needs vertex positions.
		// The rectangle still stores ColoredVertex entries, so use that full
		// size to step between vertices. Its colour is passed separately below.
		GLint in_position_loc = loc.in_position;
		assert(in_position_loc >= 0);

		glEnableVertexAttribArray(in_position_loc);
		glVertexAttribPointer(in_position_loc, 3, GL_FLOAT, GL_FALSE,
			sizeof(ColoredVertex), (void*)0);
		debug_gl_check();
	}
	else if (render_request.used_effect == EFFECT_ASSET_ID::CIRCLE)
	{
		GLint in_position_loc = loc.in_position;
		GLint in_color_loc = loc.in_color;
		debug_gl_check();

		glEnableVertexAttribArray(in_position_loc);
		glVertexAttribPointer(in_position_loc, 3, GL_FLOAT, GL_FALSE,
			sizeof(ColoredVertex), (void*)0);
		debug_gl_check();

		glEnableVertexAttribArray(in_color_loc);
		glVertexAttribPointer(in_color_loc, 3, GL_FLOAT, GL_FALSE,
			sizeof(ColoredVertex), (void*)sizeof(vec3));
		debug_gl_check();
	}
	else if (render_request.used_effect == EFFECT_ASSET_ID::RING ||
		render_request.used_effect == EFFECT_ASSET_ID::FIRE)
	{
		GLint in_position_loc = loc.in_position;
		GLint in_texcoord_loc = loc.in_texcoord;
		debug_gl_check();
		assert(in_texcoord_loc >= 0);

		glEnableVertexAttribArray(in_position_loc);
		glVertexAttribPointer(in_position_loc, 3, GL_FLOAT, GL_FALSE,
			sizeof(TexturedVertex), (void*)0);
		debug_gl_check();

		glEnableVertexAttribArray(in_texcoord_loc);
		glVertexAttribPointer(
			in_texcoord_loc, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedVertex),
			(void*)sizeof(
				vec3)); // note the stride to skip the preceeding vertex position

		if (render_request.used_effect == EFFECT_ASSET_ID::FIRE) {
			const FireZone& zone = registry.fireZones.get(entity);

			glUniform1f(loc.fade,
				std::clamp((zone.lifetime_ms() - zone.age_ms) / FireZone::fade_ms, 0.f, 1.f));
		}
		else if (registry.shockwaves.has(entity))
		{
			Shockwave& wave = registry.shockwaves.get(entity);

			glUniform1f(loc.ring_radius, wave.radius);
			glUniform1f(loc.ring_thickness, 10.f);
			glUniform3f(loc.ring_color, 0.3f, 0.8f, 1.f);

			float progress = glm::clamp(wave.radius / std::max(wave.maxRadius, 0.0001f), 0.f, 1.f);
			float opacity = 1.f - progress;

			glUniform1f(loc.opacity, opacity);

			glEnable(GL_BLEND);
			glBlendEquation(GL_FUNC_ADD);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}
	}
	else if (render_request.used_effect == EFFECT_ASSET_ID::PARTICLE)
	{
		GLint in_position_loc =
			loc.in_position;
		debug_gl_check();

		glEnableVertexAttribArray(in_position_loc);

		// Particle geometry uses the textured sprite vertex buffer.
		glVertexAttribPointer(
			in_position_loc, 2, GL_FLOAT, GL_FALSE,
			sizeof(TexturedVertex), (void*)0);
		debug_gl_check();

		GLint color_loc =
			loc.particle_color;
		GLint opacity_loc =
			loc.opacity;
		GLint softness_loc =
			loc.edge_softness;

		Particle& particle = registry.particles.get(entity);
		vec3& color = registry.colors.get(entity);

		float t = glm::clamp(
			particle.age / std::max(particle.lifetime, 0.0001f),
			0.f, 1.f);

		float opacity = particle.startOpacity * (1.0f - t);

		glUniform1f(opacity_loc, opacity);
		glUniform1f(softness_loc, particle.edge_softness);
		glUniform3f(color_loc, color.r, color.g, color.b);
	}
	else {
		assert(false && "Type of render request not supported");
	}

	// Select the cached color uniform for the active shader.
	const GLint color_uloc =
		render_request.used_effect == EFFECT_ASSET_ID::COLOURED
		? loc.color : loc.fcolor;

	// Start with the entity's normal colour.
	vec3 base_color = registry.colors.has(entity)
		? registry.colors.get(entity) : vec3(1.f);

	// Only Food Planet's cheese ground uses the darker artwork tint.
	// Classic sand and steel retain their original brightness.
	if (visual_theme::isFoodPlanet() &&
		render_request.used_effect == EFFECT_ASSET_ID::TEXTURED &&
		(render_request.used_texture == TEXTURE_ASSET_ID::FLOOR_SAND ||
			render_request.used_texture == TEXTURE_ASSET_ID::FLOOR_STEEL)) {

		base_color *= map_generation::ground_texture_brightness;
	}

	// Brighten tomato projectiles so they stand out against the floor.
	// Only affect their appearance, not damage, hitboxes or jam particles.
	if (render_request.used_effect == EFFECT_ASSET_ID::TEXTURED &&
		(render_request.used_texture == TEXTURE_ASSET_ID::BULLET_TOMATO_GREEN ||
			render_request.used_texture == TEXTURE_ASSET_ID::BULLET_TOMATO_RED)) {

		constexpr float tomato_brightness = 1.45f;
		base_color *= tomato_brightness;
	}

	// Show whether each teleporter is enabled.
	if (registry.teleporters.has(entity)) {
		base_color = registry.teleporters.get(entity).enabled
			? vec3(0.2f, 0.8f, 0.2f)
			: vec3(1.f, 0.f, 0.f);
	}

	// Temporarily tint an entity red while its hit flash is active.
	vec3 color = registry.hitFlashes.has(entity)
		? vec3(1.f, 0.f, 0.f)
		: base_color;

	if (registry.enemies.has(entity) && registry.enemies.get(entity).type == EnemyType::BossPillar &&
		!registry.hitFlashes.has(entity)) {
		for (const BossBehavior& boss : registry.bossBehaviours.components) {
			if (boss.orbit_warning_pillar && *boss.orbit_warning_pillar == entity &&
				static_cast<int>(boss.orbit_pillar_warning_ms / 75.f) % 2 == 1) {
				color = { 1.7f, 1.5f, 0.65f };
				break;
			}
		}
	}

	/*
	// Show a warning before the boss's claws hit.
	if (registry.bossBehaviours.has(entity) &&
		!registry.hitFlashes.has(entity)) {

		const BossBehavior& boss = registry.bossBehaviours.get(entity);

		if (boss.melee_hit_anim_ms > 200.f) {
			// Orange during the wind-up.
			color = vec3(1.f, 0.75f, 0.45f);
		}
		else if (boss.melee_hit_anim_ms > 100.f) {
			// Red when the claws strike.
			color = vec3(1.f, 0.3f, 0.15f);
		}
	}
	*/

	glUniform3fv(color_uloc, 1, (float*)&color);
	debug_gl_check();

	// Reuse the cached geometry index count.
	const GLsizei num_indices =
		geometry_index_counts[(uint)render_request.used_geometry];

	// Apply transformation matrices using cached shader locations.
	glUniformMatrix3fv(loc.transform, 1, GL_FALSE, (float*)&transform.mat);
	glUniformMatrix3fv(loc.projection, 1, GL_FALSE, (float*)&projection);
	debug_gl_check();
	// Drawing of num_indices/3 triangles specified in the index buffer
	glDrawElements(GL_TRIANGLES, num_indices, GL_UNSIGNED_SHORT, nullptr);
	debug_gl_check();

	// Draw the Classic ranged enemy's hand-held weapon above its body.
	if (is_classic_variant) {

		const Enemy& enemy = registry.enemies.get(entity);

		if (classic_enemy_art::isRangedVariant(enemy.type) &&
			!registry.players.entities.empty()) {

			const Entity player = registry.players.entities.front();

			if (registry.motions.has(player)) {

				const auto pose = classic_enemy_art::weaponPose(
					enemy,
					motion,
					classic_enemy_art::lookTarget(
						enemy, motion,
						registry.motions.get(player).position),
					enemy.fire_timer_ms
				);

				drawUISprite(
					pose.texture,
					pose.center,
					pose.size,
					projection,
					color,
					vec2(1.f),
					pose.angle
				);
			}
		}
	}

	// Draw the Food Planet Sushi Sniper forearm above its body.
	if (is_food_variant) {

		const Enemy& enemy = registry.enemies.get(entity);

		if (food_enemy_art::isRangedVariant(enemy.type) &&
			!registry.players.entities.empty()) {

			const Entity player = registry.players.entities.front();

			if (registry.motions.has(player)) {

				const auto pose = food_enemy_art::weaponPose(
					enemy,
					motion,
					registry.motions.get(player).position,
					enemy.fire_timer_ms
				);

				drawUISprite(
					pose.texture,
					pose.center,
					pose.size,
					projection,
					color,
					vec2(1.f),
					pose.angle
				);
			}
		}
	}

	// Draw the Donut's fork at its current animated arm attachment.
	if (is_food_sprayer &&
		!registry.players.entities.empty()) {

		const Entity player = registry.players.entities.front();

		if (registry.motions.has(player)) {

			const Enemy& enemy = registry.enemies.get(entity);

			const auto pose = food_enemy_art::sprayerForkPose(
				enemy,
				motion,
				registry.motions.get(player).position,
				enemy.fire_timer_ms
			);

			drawUISprite(
				pose.texture,
				pose.center,
				pose.size,
				projection,
				color,
				vec2(1.f),
				pose.angle
			);
		}
	}

	// Draw the guided-missile launcher above the Burger Boss body.
	if (is_food_boss) {
		drawFoodBossTubes(
			entity, draw_scale, projection, true
		);
	}
}

// TODO: placeholder for now for health display, later will be replaced by a handdrawn HUD background.
// Draw a solid rectangle without creating another ECS entity.
void RenderSystem::drawUIRectangle(vec2 position, vec2 size, vec3 color,
	const mat3& projection, float angle)
{
	const GLuint program = effects[(GLuint)EFFECT_ASSET_ID::COLOURED];
	const ShaderLocations& loc =
		shader_locations[(GLuint)EFFECT_ASSET_ID::COLOURED];
	glUseProgram(program);

	// Reuse the filled rectangle geometry already provided by the template.
	glBindBuffer(GL_ARRAY_BUFFER,
		vertex_buffers[(GLuint)GEOMETRY_BUFFER_ID::RECTANGLE]);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,
		index_buffers[(GLuint)GEOMETRY_BUFFER_ID::RECTANGLE]);

	GLint position_loc = loc.in_position;
	assert(position_loc >= 0);

	glEnableVertexAttribArray(position_loc);
	glVertexAttribPointer(position_loc, 3, GL_FLOAT, GL_FALSE,
		sizeof(ColoredVertex), (void*)0);

	// Position and scale the rectangle, then send its colour to the shader.
	Transform transform;
	transform.translate(position);
	transform.rotate(angle);
	transform.scale(size);

	GLint transform_loc = loc.transform;
	GLint projection_loc = loc.projection;
	GLint color_loc = loc.color;

	glUniformMatrix3fv(transform_loc, 1, GL_FALSE, (float*)&transform.mat);
	glUniformMatrix3fv(projection_loc, 1, GL_FALSE, (float*)&projection);
	glUniform3fv(color_loc, 1, (float*)&color);

	glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);
	debug_gl_check();
}

// Draw a textured image using the supplied screen or world projection.
void RenderSystem::drawUISprite(TEXTURE_ASSET_ID texture,
	vec2 position, vec2 size, const mat3& projection,
	vec3 tint, vec2 uv_repeat, float angle, float opacity)
{
	// Shared menu surfaces support both visual themes.
	if (!visual_theme::isFoodPlanet()) {

		const bool is_menu_panel =
			texture == TEXTURE_ASSET_ID::UI_DIALOG_PANEL ||
			texture == TEXTURE_ASSET_ID::UI_COUNTDOWN_PANEL ||
			texture == TEXTURE_ASSET_ID::UI_FPS_PANEL;

		const bool is_menu_button =
			texture == TEXTURE_ASSET_ID::UI_DIALOG_BUTTON;

		if (is_menu_panel || is_menu_button) {
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			// Classic uses the original M4 dark blue-grey palette.
			vec3 background = { 0.12f, 0.16f, 0.22f };
			vec3 border = { 0.32f, 0.42f, 0.52f };
			vec3 accent = { 0.40f, 0.68f, 0.80f };

			if (is_menu_button) {

				// Preserve the existing hover, selected and disabled states.
				const bool disabled = tint.r < 0.85f;
				const bool selected = tint.b < 0.80f && !disabled;
				const bool hovered = tint.r > 1.05f;

				background = { 0.27f, 0.35f, 0.44f };
				border = { 0.42f, 0.53f, 0.64f };

				if (disabled) {
					background = { 0.16f, 0.19f, 0.23f };
					border = { 0.24f, 0.28f, 0.33f };
					accent = border;
				}
				else if (selected) {
					background = { 0.42f, 0.34f, 0.17f };
					border = { 0.85f, 0.69f, 0.32f };
					accent = border;
				}
				else if (hovered) {
					background = { 0.34f, 0.48f, 0.60f };
					border = { 0.55f, 0.76f, 0.88f };
					accent = border;
				}
			}

			// Draw a metallic border and a dark interior.
			drawUIRectangle(position, size, border, projection);

			drawUIRectangle(
				position,
				size - vec2(4.f),
				background,
				projection
			);

			// Thin illuminated line along the upper edge.
			drawUIRectangle(
				position + vec2(0.f, -size.y / 2.f + 3.f),
				{ size.x - 8.f, 2.f },
				accent,
				projection
			);

			// Skip the Food Planet texture in Classic mode.
			return;
		}
	}

	const GLuint program = effects[(GLuint)EFFECT_ASSET_ID::TEXTURED];
	const ShaderLocations& loc =
		shader_locations[(GLuint)EFFECT_ASSET_ID::TEXTURED];
	glUseProgram(program);

	// Reuse the sprite geometry.
	glBindBuffer(
		GL_ARRAY_BUFFER,
		vertex_buffers[(GLuint)GEOMETRY_BUFFER_ID::SPRITE]
	);

	glBindBuffer(
		GL_ELEMENT_ARRAY_BUFFER,
		index_buffers[(GLuint)GEOMETRY_BUFFER_ID::SPRITE]
	);

	GLint position_loc = loc.in_position;
	GLint texcoord_loc = loc.in_texcoord;

	glEnableVertexAttribArray(position_loc);
	glVertexAttribPointer(
		position_loc, 3, GL_FLOAT, GL_FALSE,
		sizeof(TexturedVertex), (void*)0
	);

	glEnableVertexAttribArray(texcoord_loc);
	glVertexAttribPointer(
		texcoord_loc, 2, GL_FLOAT, GL_FALSE,
		sizeof(TexturedVertex), (void*)sizeof(vec3)
	);

	// Bind the texture and apply this draw's repetition and tint.
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(
		GL_TEXTURE_2D,
		texture_gl_handles[(GLuint)texture]
	);

	glUniform1i(
		loc.sampler0, 0
	);

	glUniform2f(
		loc.uv_repeat,
		uv_repeat.x, uv_repeat.y
	);

	// White preserves the artwork's original colours.
	glUniform3f(
		loc.fcolor,
		tint.r, tint.g, tint.b
	);

	// Position, rotate and scale the sprite in the supplied projection.
	Transform transform;
	transform.translate(position);
	transform.rotate(angle);
	transform.scale(size);

	glUniformMatrix3fv(
		loc.transform,
		1, GL_FALSE, (float*)&transform.mat
	);

	glUniformMatrix3fv(
		loc.projection,
		1, GL_FALSE, (float*)&projection
	);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	// Only update opacity for translucent sprites.
	const GLint opacity_loc = opacity < 1.f
		? loc.sprite_opacity
		: -1;

	if (opacity_loc >= 0) {
		glUniform1f(
			opacity_loc,
			std::clamp(opacity, 0.f, 1.f)
		);
	}

	glDrawElements(
		GL_TRIANGLES,
		6,
		GL_UNSIGNED_SHORT,
		nullptr
	);

	// Restore opacity so subsequent sprites remain unaffected.
	if (opacity_loc >= 0) {
		glUniform1f(opacity_loc, 1.f);
	}

	debug_gl_check();
}

// Draw a small pixel font using the rectangle renderer.
// TODO: placeholder until we have the final HUD artwork.
void RenderSystem::drawMenuLabel(const std::string& text, vec2 center,
	const mat3& projection, float pixel_size, vec3 text_color)
{
	// Support custom key names and weapon-switching hints.
	static const std::string letters =
		"HEALTDMGSPRCNYOU?X0123456789/BIQVKW.%F:+ZJ()!',-";
	static constexpr unsigned char font[][7] = {
		{ 17, 17, 17, 31, 17, 17, 17 }, // H
		{ 31, 16, 16, 30, 16, 16, 31 }, // E
		{ 14, 17, 17, 31, 17, 17, 17 }, // A
		{ 16, 16, 16, 16, 16, 16, 31 }, // L
		{ 31,  4,  4,  4,  4,  4,  4 }, // T
		{ 30, 17, 17, 17, 17, 17, 30 }, // D
		{ 17, 27, 21, 21, 17, 17, 17 }, // M
		{ 15, 16, 16, 23, 17, 17, 15 }, // G
		{ 15, 16, 16, 14,  1,  1, 30 }, // S
		{ 30, 17, 17, 30, 16, 16, 16 }, // P

		// Extra letters for the restart confirmation menu.
		{ 30, 17, 17, 30, 20, 18, 17 }, // R
		{ 14, 17, 16, 16, 16, 17, 14 }, // C
		{ 17, 25, 21, 19, 17, 17, 17 }, // N
		{ 17, 17, 10,  4,  4,  4,  4 }, // Y
		{ 14, 17, 17, 17, 17, 17, 14 }, // O
		{ 17, 17, 17, 17, 17, 17, 14 }, // U
		{ 14, 17,  1,  2,  4,  0,  4 },  // ?

		// Extra characters for HP and XP numbers.
		{ 17, 17, 10,  4, 10, 17, 17 }, // X
		{ 14, 17, 19, 21, 25, 17, 14 }, // 0
		{ 4, 12,  4,  4,  4,  4, 14 }, // 1
		{ 14, 17,  1,  2,  4,  8, 31 }, // 2
		{ 30,  1,  1, 14,  1,  1, 30 }, // 3
		{ 2,  6, 10, 18, 31,  2,  2 }, // 4
		{ 31, 16, 16, 30,  1,  1, 30 }, // 5
		{ 14, 16, 16, 30, 17, 17, 14 }, // 6
		{ 31,  1,  2,  4,  8,  8,  8 }, // 7
		{ 14, 17, 17, 14, 17, 17, 14 }, // 8
		{ 14, 17, 17, 15,  1,  1, 14 }, // 9
		{ 1,  1,  2,  4,  8, 16, 16 },  // /

		// Extra letters needed for the Start Menu.
		{ 30, 17, 17, 30, 17, 17, 30 }, // B
		{ 31,  4,  4,  4,  4,  4, 31 }, // I
		{ 14, 17, 17, 17, 21, 18, 13 }, // Q
		{ 17, 17, 17, 17, 17, 10,  4 }, // V

		// Extra letters for the Shockwave ability.
		{ 17, 18, 20, 24, 20, 18, 17 }, // K
		{ 17, 17, 17, 21, 21, 21, 10 }, // W

		// Extra characters for ability descriptions.
		{ 0, 0, 0, 0, 0, 12, 12 },      // .
		{ 25, 25, 2, 4, 8, 19, 19 },    // %
		{ 31, 16, 16, 30, 16, 16, 16 }, // F

		// Additional letters
		{ 0, 4, 4, 0, 4, 4, 0 },       // :
		{ 0, 4, 4, 31, 4, 4, 0 },      // +
		{ 31, 1, 2, 4, 8, 16, 31 },    // Z
		{ 31, 2, 2, 2, 18, 18, 12 },   // J

		// Brackets for weapon-switching key hints.
		{ 2, 4, 8, 8, 8, 4, 2 },       // (
		{ 8, 4, 2, 2, 2, 4, 8 },       // )

		// Alert icon above enemies.
		{ 4, 4, 4, 4, 4, 0, 4 },       // !

		// Apostrophe for contractions and possessives.
		{ 4, 4, 4, 0, 0, 0, 0 },       // '

		// Comma and hyphen for sentences and titles.
		{ 0, 0, 0, 0, 12, 12, 8 },     // ,
		{ 0, 0, 0, 31, 0, 0, 0 }       // -
	};

	// Keep the whole word centered inside its button.
	float text_width = (text.size() * 6.f - 1.f) * pixel_size;
	vec2 start = {
		center.x - text_width / 2.f,
		center.y - 3.5f * pixel_size
	};

	// Draw only the filled pixels of each letter.
	for (size_t i = 0; i < text.size(); i++) {
		size_t index = letters.find(text[i]);
		if (index == std::string::npos)
			continue;

		for (int row = 0; row < 7; row++) {
			for (int col = 0; col < 5; col++) {
				if (!(font[index][row] & (1 << (4 - col))))
					continue;

				vec2 position = {
					start.x + (i * 6.f + col + 0.5f) * pixel_size,
					start.y + (row + 0.5f) * pixel_size
				};

				drawUIRectangle(position,
					{ pixel_size, pixel_size },
					text_color,
					projection);
			}
		}
	}
}

// Display the current score using the active visual theme.
// The tutorial reuses this function to highlight the real score.
void RenderSystem::drawScoreHUD(
	const mat3& projection, bool highlight)
{
	const bool food_theme = visual_theme::isFoodPlanet();

	const vec2 center = {
		90.f,
		food_theme ? 60.f : 46.f
	};

	const vec2 size = food_theme
		? vec2(260.f, 173.f) * (150.f / 256.f)
		: vec2(150.f, 72.f);

	const vec3 ink = food_theme
		? vec3(0.06f, 0.08f, 0.12f)
		: vec3(1.f);

	glEnable(GL_BLEND);

	if (food_theme) {
		// Reuse the illustrated FPS panel to match the existing HUD.
		drawUISprite(
			TEXTURE_ASSET_ID::UI_FPS_PANEL,
			center,
			size,
			projection
		);
	}
	else {
		// Classic retains the translucent M4-style HUD.
		glBlendColor(0.f, 0.f, 0.f, 0.55f);
		glBlendFunc(
			GL_CONSTANT_ALPHA,
			GL_ONE_MINUS_CONSTANT_ALPHA
		);

		drawUIRectangle(
			center,
			size,
			{ 0.12f, 0.16f, 0.22f },
			projection
		);
	}

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	drawMenuLabel(
		"SCORE",
		center + vec2(0.f, -18.f),
		projection,
		2.f,
		ink
	);

	// Fit larger scores without overflowing the panel.
	const std::string score_text =
		std::to_string(current_score);

	const float pixels = std::min(
		3.5f,
		130.f / (score_text.size() * 6.f - 1.f)
	);

	drawMenuLabel(
		score_text,
		center + vec2(0.f, 14.f),
		projection,
		pixels,
		ink
	);

	// Highlight the actual score panel during tutorial explanations.
	if (highlight) {
		const vec3 yellow = { 1.f, 0.85f, 0.25f };
		const vec2 half = size / 2.f + vec2(3.f);

		for (float side : { -1.f, 1.f }) {
			drawUIRectangle(
				center + vec2(0.f, side * half.y),
				{ size.x + 9.f, 3.f },
				yellow,
				projection
			);

			drawUIRectangle(
				center + vec2(side * half.x, 0.f),
				{ 3.f, size.y + 9.f },
				yellow,
				projection
			);
		}
	}
}

// Draw any numeric text using the same 7-segment style as our HP display.
void RenderSystem::drawSevenSegmentText(const std::string& text,
	vec2 top_center, float scale, const mat3& projection)
{
	if (text.empty())
		return;

	// Using 7-segment display
	const unsigned char digit_masks[10] = {
		0x3F, 0x06, 0x5B, 0x4F, 0x66,
		0x6D, 0x7D, 0x07, 0x7F, 0x6F
	};

	// Specific location are calculated by AI
	const vec2 segment_centers[7] = {
		{ 6.f, 1.5f },
		{ 10.5f, 6.f },
		{ 10.5f, 16.f },
		{ 6.f, 20.5f },
		{ 1.5f, 16.f },
		{ 1.5f, 6.f },
		{ 6.f, 11.f }
	};

	const vec2 segment_sizes[7] = {
		{ 8.f, 3.f },
		{ 3.f, 8.f },
		{ 3.f, 8.f },
		{ 8.f, 3.f },
		{ 3.f, 8.f },
		{ 3.f, 8.f },
		{ 8.f, 3.f }
	};

	const vec3 text_color = { 0.95f, 0.95f, 1.f };

	// Calculate the width of the HP text so it stays centered.
	// The text width changes when HP goes from 100/100 to 90/100, so we calculate it again whenever the numbers are drawn.
	float text_width = ((float)text.size() - 1.f) * 16.f * scale
		+ 12.f * scale;

	// Start drawing half the text width to the left of the centre.
	vec2 cursor = top_center;
	cursor.x -= text_width / 2.f;

	// Draw each character from left to right.
	// The slash is made from a few small rectangles as well.
	for (char c : text) {
		if (c == '/') {
			for (int i = 0; i < 5; ++i) {
				vec2 pos = cursor +
					vec2(2.f + i * 2.f, 18.f - i * 4.f) * scale;

				drawUIRectangle(pos, vec2(2.5f, 3.f) * scale,
					text_color, projection);
			}
		}
		else if (c >= '0' && c <= '9') {
			unsigned char mask = digit_masks[c - '0'];

			for (int i = 0; i < 7; ++i) {
				if (mask & (1 << i)) {
					drawUIRectangle(
						cursor + segment_centers[i] * scale,
						segment_sizes[i] * scale,
						text_color,
						projection
					);
				}
			}
		}

		cursor.x += 16.f * scale;
	}
}

// Get the current health numbers and draw them using our shared digits.
void RenderSystem::drawHealthNumbers(Entity entity, vec2 top_center,
	float scale, const mat3& projection)
{
	if (!registry.healths.has(entity) || !registry.stats.has(entity))
		return;

	const Health& health = registry.healths.get(entity);
	const Stats& stats = registry.stats.get(entity);

	const int current_hp = std::max(0, (int)std::ceil(health.current_hp));
	const int max_hp = std::max(0, (int)std::round(stats.max_health));

	const std::string hp_text =
		std::to_string(current_hp) + "/" + std::to_string(max_hp);

	drawSevenSegmentText(hp_text, top_center, scale, projection);
}

void RenderSystem::drawEnemyHealth(const std::vector<Entity>& enemies,
	const mat3& projection)
{
	constexpr float bar_height = 8.f;
	const ScreenState& screen = registry.screenStates.components[0];
	for (Entity enemy : enemies) {
		if (!registry.motions.has(enemy) ||
			!registry.stats.has(enemy) ||
			!registry.healths.has(enemy))
			continue;

		const Motion& motion = registry.motions.get(enemy);
		const vec2 sprite_size = motion.scale * ENEMY_SPRITE_SCALE;
		const Stats& stats = registry.stats.get(enemy);
		const Health& health = registry.healths.get(enemy);

		// Hide health bars of defeated enemies
		if (health.current_hp <= 0.f)
			continue;
		const Enemy& enemy_state = registry.enemies.get(enemy);

		// Position health bars above the selected theme's visible sprite.
		vec2 visual_size = glm::abs(motion.scale);

		const bool food_theme = visual_theme::isFoodPlanet();

		// Match health bars to the new Classic enemy artwork.
		const bool is_classic_variant =
			!food_theme &&
			classic_enemy_art::isVariant(enemy_state.type);

		if (is_classic_variant) {

			visual_size = classic_enemy_art::drawSize(
				motion, enemy_state.type
			);
		}
		else if (!food_theme && is_burger_enemy_type(enemy_state.type)) {
			visual_size *=
				(50.f * ENEMY_SPRITE_SCALE) / BASIC_ENEMY_SPRITE_SIZE;
		}
		else if (!food_theme && enemy_state.type == EnemyType::Dasher) {
			visual_size *=
				(75.f * ENEMY_SPRITE_SCALE) / DASHER_SPRITE_SIZE;
		}
		else if (!food_theme && is_soda_enemy_type(enemy_state.type)) {
			visual_size *= CLASSIC_RANGED_DRAW_SCALE;
		}

		// Keep the health bar above the sauce bottle rather than its puddle.
		if (food_theme &&
			enemy_state.type == EnemyType::BossPillar) {

			visual_size.y = std::abs(motion.scale.y) * 1.5f;
		}

		// Account for directional rotation in both Dasher themes.
		const bool rotated_sprite =
			enemy_state.type == EnemyType::Dasher ||
			(!is_classic_variant &&
				is_soda_enemy_type(enemy_state.type));

		// Match health bar positions to the dedicated Food artwork.
		const float health_display_height =
			food_theme && enemy_state.type == EnemyType::Shielder
			? 2.f * food_enemy_art::shielderTopExtent(motion)
			: food_theme && enemy_state.type == EnemyType::Sniper
			? food_enemy_art::sniperDrawSize(motion).y
			: food_theme && enemy_state.type == EnemyType::Sprayer
			? food_enemy_art::sprayerDrawSize(motion).y
			: rotated_sprite
			? std::abs(std::sin(motion.angle)) * visual_size.x +
			std::abs(std::cos(motion.angle)) * visual_size.y
			: visual_size.y;

		// Highlight only this enemy's HP
		const bool highlight_enemy_hp =
			screen.tutorial_stage == TutorialStage::Stage4 &&
			enemy_state.tutorial_hp_highlight_ms > 0.f;

		constexpr float horizontal_overhang = 6.f;

		// M4 removed Collider::half. Find the body width from mesh vertices
		// in local coordinates, then scale by the sprite's actual width.
		float health_display_width = std::abs(motion.scale.x);
		if (registry.colliders.has(enemy)) {
			const Collider& collider = registry.colliders.get(enemy);
			if (collider.type == ColliderType::Mesh && !collider.vertices.empty()) {
				float min_x = collider.vertices.front().x;
				float max_x = min_x;
				for (const vec2& vertex : collider.vertices) {
					min_x = std::min(min_x, vertex.x);
					max_x = std::max(max_x, vertex.x);
				}
				health_display_width = (max_x - min_x) * std::abs(motion.scale.x);
			}
		}

		const float bar_width =
			health_display_width + 2.f * horizontal_overhang;

		if (bar_width <= 0.f)
			continue;

		const float hp_ratio = glm::clamp(
			health.current_hp / std::max(1.f, stats.max_health),
			0.f,
			1.f
		);

		const vec2 bar_center = {
			motion.position.x,
			motion.position.y - health_display_height / 2.f -
				bar_height / 2.f
		};

		if (highlight_enemy_hp) {
			drawUIRectangle(
				bar_center,
				{ bar_width + 10.f, bar_height + 6.f },
				{ 0.95f, 0.90f, 0.35f },
				projection
			);
		}

		drawUIRectangle(bar_center, { bar_width, bar_height },
			{ 0.12f, 0.12f, 0.16f }, projection);

		const float fill_width = bar_width * hp_ratio;
		if (fill_width > 0.f) {
			const vec3 fill_color = is_damage_invulnerable(enemy)
				? vec3(17.f, 4.f, 189.f) / 255.f  // #1104BD
				: vec3(0.25f, 0.85f, 0.40f);
			drawUIRectangle(
				{ bar_center.x - bar_width / 2.f + fill_width / 2.f, bar_center.y },
				{ fill_width, bar_height },
				fill_color,
				projection
			);
		}

		// Numeric HP display
		const vec2 hp_top_center = {
			motion.position.x,
			motion.position.y - health_display_height / 2.f - 30.f
		};
		glBlendColor(0.f, 0.f, 0.f, 0.5f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		if (highlight_enemy_hp) {
			drawUIRectangle(
				{ hp_top_center.x, hp_top_center.y + 7.f },
				{ 72.f, 28.f },
				{ 0.95f, 0.90f, 0.35f },
				projection
			);
		}

		drawUIRectangle(
			{ hp_top_center.x, hp_top_center.y + 7.f },
			{ 64.f, 22.f },
			{ 0.12f, 0.16f, 0.22f },
			projection
		);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		drawHealthNumbers(enemy, hp_top_center, 0.65f, projection);

		// A '!' or '?' beside the enemy when it notices the player or loses track of them.
		if (enemy_state.alert_icon != AlertIcon::None && enemy_state.alert_icon_ms > 0.f) {
			const bool exclamation = enemy_state.alert_icon == AlertIcon::Exclamation;
			drawMenuLabel(exclamation ? "!" : "?",
				{ motion.position.x + health_display_width / 2.f + 18.f,
				  motion.position.y - health_display_height / 2.f },
				projection, 4.f,
				exclamation ? vec3(1.f, 0.25f, 0.2f) : vec3(0.9f, 0.9f, 1.f));
		}
//#ifndef NDEBUG
//		// Temporarily visualize the new Classic enemy body hitboxes.
//		if (!visual_theme::isFoodPlanet() &&
//			classic_enemy_art::isVariant(enemy_state.type) &&
//			registry.colliders.has(enemy)) {
//
//			const Collider& collider =
//				registry.colliders.get(enemy);
//
//			if (collider.type == ColliderType::Mesh) {
//
//				Transform hitbox_transform;
//				hitbox_transform.translate(motion.position);
//
//				if (collider.is_rotated)
//					hitbox_transform.rotate(motion.angle);
//
//				hitbox_transform.scale(motion.scale);
//
//				for (size_t i = 0; i < collider.vertices.size(); ++i) {
//
//					const size_t next =
//						(i + 1) % collider.vertices.size();
//
//					const vec2 a = vec2(
//						hitbox_transform.mat *
//						vec3(collider.vertices[i], 1.f)
//					);
//
//					const vec2 b = vec2(
//						hitbox_transform.mat *
//						vec3(collider.vertices[next], 1.f)
//					);
//
//					const vec2 edge = b - a;
//
//					drawUIRectangle(
//						(a + b) * 0.5f,
//						{ glm::length(edge), 1.5f },
//						{ 1.f, 0.f, 1.f },
//						projection,
//						std::atan2(edge.y, edge.x)
//					);
//				}
//			}
//		}
//#endif
	}
}

// Draw the intermediate texture to the screen.
void RenderSystem::drawToScreen()
{
	// Setting shaders
	glUseProgram(effects[(GLuint)EFFECT_ASSET_ID::SCREEN]);
	debug_gl_check();
	// Clearing backbuffer
	int w, h;
	glfwGetFramebufferSize(window, &w, &h); // Note, this will be 2x the resolution given to glfwCreateWindow on retina displays
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, w, h);
	glDepthRange(0, 10);
	glClearColor(0.f, 0, 0, 1.0); // black bars when letterboxed
	glClearDepth(1.f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	debug_gl_check();
	{
		// Letterbox: scale the fixed-size offscreen image uniformly to fit the window.
		const float s = std::min((float)w / offscreen_w, (float)h / offscreen_h);
		const int vw = (int)std::lround(offscreen_w * s), vh = (int)std::lround(offscreen_h * s);
		glViewport((w - vw) / 2, (h - vh) / 2, vw, vh);
	}
	// Enabling alpha channel for textures
	glDisable(GL_BLEND);
	// glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST);

	// Draw the screen texture on the quad geometry
	glBindBuffer(GL_ARRAY_BUFFER, vertex_buffers[(GLuint)GEOMETRY_BUFFER_ID::SCREEN_TRIANGLE]);
	glBindBuffer(
		GL_ELEMENT_ARRAY_BUFFER,
		index_buffers[(GLuint)GEOMETRY_BUFFER_ID::SCREEN_TRIANGLE]); // Note, GL_ELEMENT_ARRAY_BUFFER associates
	// indices to the bound GL_ARRAY_BUFFER
	debug_gl_check();
	// Reuse cached screen shader locations.
	const ShaderLocations& loc =
		shader_locations[(GLuint)EFFECT_ASSET_ID::SCREEN];

	const GLint time_uloc = loc.time;
	const GLint dead_timer_uloc = loc.darken_screen_factor;
	glUniform1f(time_uloc, (float)(glfwGetTime() * 10.0f));
	ScreenState& screen = registry.screenStates.get(screen_state_entity);
	glUniform1f(dead_timer_uloc, screen.darken_screen_factor);
	debug_gl_check();
	// Set the vertex position and vertex texture coordinates (both stored in the
	// same VBO)
	const GLint in_position_loc = loc.in_position;
	glEnableVertexAttribArray(in_position_loc);
	glVertexAttribPointer(in_position_loc, 3, GL_FLOAT, GL_FALSE, sizeof(vec3), (void*)0);
	debug_gl_check();

	// Bind our texture in Texture Unit 0
	glActiveTexture(GL_TEXTURE0);

	glBindTexture(GL_TEXTURE_2D, off_screen_render_buffer_color);
	debug_gl_check();
	// Draw
	glDrawElements(
		GL_TRIANGLES, 3, GL_UNSIGNED_SHORT,
		nullptr); // one triangle = 3 vertices; nullptr indicates that there is
	// no offset from the bound index buffer
	debug_gl_check();
}

// Render our game world
// http://www.opengl-tutorial.org/intermediate-tutorials/tutorial-14-render-to-texture/
void RenderSystem::draw(float elapsed_ms)
{
	// Update the boss's idle and firing animations.
	for (Entity boss_entity : registry.bossBehaviours.entities) {
		if (!registry.renderRequests.has(boss_entity))
			continue;

		BossBehavior& boss = registry.bossBehaviours.get(boss_entity);
		const float dt = std::max(0.f, elapsed_ms);

		// Food Planet uses additional intermediate animation frames.
		const bool food_animation = visual_theme::isFoodPlanet();

		const float frame_duration_ms =
			food_animation ? 105.f : 210.f;

		const int frame_count =
			food_animation ? 8 : 4;

		boss.visual_timer_ms += dt;

		while (boss.visual_timer_ms >= frame_duration_ms) {
			boss.visual_timer_ms -= frame_duration_ms;

			boss.visual_frame =
				(boss.visual_frame + 1) % frame_count;
		}

		// Update the Food Planet boss's visual tube deployment.
// Reuse the existing attack states instead of creating another FSM.
		if (visual_theme::isFoodPlanet()) {

			const auto attack = static_cast<AttackType>(
				registry.enemies.get(boss_entity).current_attack_state
				);

			float straight_target = 0.f;
			float angled_target = 0.f;
			float launcher_target = 0.f;

			// Only deploy the rotating wall cannons during the center attack.
			const float wall_target =
				boss.wall_visual_deploy &&
				(attack == AttackType::BurstRetract ||
					attack == AttackType::GuidedMissile)
				? 1.f
				: 0.f;

			switch (attack) {

			case AttackType::Burst:

				// Extend during the existing cannon deployment period.
				if (boss.spread_entry_remaining_ms <=
					BossBehavior::cannon_deploy_duration_ms) {

					straight_target = 1.f;
				}
				break;

			case AttackType::OrbitEntry:

				// Deploy the angled tubes before orbital combat begins.
				if (boss.orbit_entry_remaining_ms <=
					BossBehavior::cannon_deploy_duration_ms) {

					angled_target = 1.f;
				}
				break;

			case AttackType::Orbit:

				angled_target = 1.f;
				break;

			case AttackType::BurstRetract:

				// Retract the old cannons before deploying the missile launcher.
				if (boss.burst_retract_elapsed_ms >= 640.f) {
					launcher_target = 1.f;
				}
				break;

			case AttackType::GuidedMissile:

				launcher_target = 1.f;
				break;

			case AttackType::Overload:

				// All tubes retract during the reactor overload sequence.
				break;

			default:
				break;
			}

			// Move continuously toward the desired deployment state.
			const auto update_extension = [&](float& extension,
				float target, float duration_ms)
				{
					const float max_step = dt / duration_ms;

					extension += std::clamp(
						target - extension,
						-max_step,
						max_step
					);
				};

			update_extension(
				boss.food_straight_extension,
				straight_target,
				650.f
			);

			update_extension(
				boss.food_angled_extension,
				angled_target,
				650.f
			);

			update_extension(
				boss.food_launcher_extension,
				launcher_target,
				400.f
			);

			update_extension(
				boss.food_wall_extension,
				wall_target,
				BossBehavior::cannon_deploy_duration_ms
			);
		}

		// Animate Classic's modular cannon attachments.
		if (!visual_theme::isFoodPlanet()) {

			const auto attack = static_cast<AttackType>(
				registry.enemies.get(boss_entity).current_attack_state
				);

			// Preserve the original rotating X attack.
			const float wall_target =
				boss.wall_visual_deploy &&
				(attack == AttackType::BurstRetract ||
					attack == AttackType::GuidedMissile)
				? 1.f
				: 0.f;

			const float max_step =
				dt / BossBehavior::cannon_deploy_duration_ms;

			boss.classic_wall_extension += std::clamp(
				wall_target - boss.classic_wall_extension,
				-max_step,
				max_step
			);

			float fan_target = 0.f;
			float launcher_target = 0.f;

			switch (attack) {

			case AttackType::Burst:

				boss.classic_fan_spacing_degrees = 18.f;

				if (boss.spread_entry_remaining_ms <=
					BossBehavior::cannon_deploy_duration_ms) {

					fan_target = 1.f;
				}
				break;

			case AttackType::OrbitEntry:

				boss.classic_fan_spacing_degrees = 12.f;

				if (boss.orbit_entry_remaining_ms <=
					BossBehavior::cannon_deploy_duration_ms) {

					fan_target = 1.f;
				}
				break;

			case AttackType::Orbit:

				boss.classic_fan_spacing_degrees = 12.f;
				fan_target = 1.f;
				break;

			case AttackType::BurstRetract:

				// Retract the fan before deploying the heavy launcher.
				if (boss.burst_retract_elapsed_ms >= 640.f) {
					launcher_target = 1.f;
				}
				break;

			case AttackType::GuidedMissile:

				launcher_target = 1.f;
				break;

			default:
				break;
			}

			// Keep the orbit fan facing inward, including during recoil.
			// Burst aiming is updated smoothly by the AI system.
			if (registry.motions.has(boss_entity) &&
				(attack == AttackType::OrbitEntry ||
					attack == AttackType::Orbit)) {

				boss.classic_fan_aim =
					registry.motions.get(boss_entity).angle;
			}

			// Smoothly deploy and retract the fan.
			boss.classic_fan_extension += std::clamp(
				fan_target - boss.classic_fan_extension,
				-max_step,
				max_step
			);

			// Deploy the single tracking launcher.
			const float launcher_step = dt / 400.f;

			boss.classic_launcher_extension += std::clamp(
				launcher_target - boss.classic_launcher_extension,
				-launcher_step,
				launcher_step
			);
		}

		// Count down the cannon firing animation after each missile.
		boss.tracking_fire_timer_ms = std::max(
			0.f, boss.tracking_fire_timer_ms - dt);

		// Count down the radial cannon flash after each volley.
		boss.burst_fire_timer_ms = std::max(
			0.f, boss.burst_fire_timer_ms - dt);
	}

	// Count in average how many frames are rendered over half a second.
	fps_elapsed_ms += std::max(0.f, elapsed_ms);
	fps_frames++;

	if (fps_elapsed_ms >= 500.f) {
		current_fps = (int)std::round(
			fps_frames * 1000.f / fps_elapsed_ms
		);

		// Start measuring the next half-second interval.
		fps_elapsed_ms = 0.f;
		fps_frames = 0;
	}
	// Keep the camera fixed during Stage 1
	// Keep the camera fixed during tutorial stages
	const bool is_tutorial =
		!registry.screenStates.components.empty() &&
		(registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage1 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage2 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage3 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage4 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage5 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::Stage6 ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::MapPractice ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::WeaponPractice ||
			registry.screenStates.components[0].tutorial_stage ==
			TutorialStage::EnemyBehavior);

	// Follow the player inside the Stage 6 structure
	const bool follow_stage6_player =
		is_tutorial &&
		registry.screenStates.components[0].tutorial_stage ==
		TutorialStage::Stage6 &&
		!registry.players.entities.empty() &&
		registry.areaStates.has(registry.players.entities[0]) &&
		(registry.areaStates.get(registry.players.entities[0]).current ==
			AreaType::Structure1 ||
			registry.areaStates.get(registry.players.entities[0]).current ==
			AreaType::Structure2);

	// Follow the player during normal gameplay
	if ((!is_tutorial || follow_stage6_player) &&
		registry.players.size() > 0 &&
		registry.motions.has(registry.players.entities[0])) {

		const vec2 target =
			registry.motions.get(registry.players.entities[0]).position;

		float interpolation = 5.f * elapsed_ms / 1000.f;

		if (interpolation > 1.f)
			interpolation = 1.f;

		camera_position +=
			(target - camera_position) * interpolation;

		const Entity player = registry.players.entities.front();
		if (registry.areaStates.has(player) && registry.areaStates.get(player).current == AreaType::Overworld) {
			const vec2 half_view = { window_width_px / 2.f, window_height_px / 2.f };
			map_generation::reveal_visible_cells(camera_position - half_view, camera_position + half_view);
		}
	}

	// Preserve the logical game resolution while rendering at the
	// largest framebuffer size that fits the display's aspect ratio.
	// Resize the render target only when its dimensions change.
	{
		int fbw = 0, fbh = 0;
		glfwGetFramebufferSize(window, &fbw, &fbh);

		if (fbw > 0 && fbh > 0) {
			int tw, th;
			get_offscreen_size(fbw, fbh, tw, th);

			if (tw != offscreen_w || th != offscreen_h) {
				offscreen_w = tw;
				offscreen_h = th;

				glBindTexture(
					GL_TEXTURE_2D,
					off_screen_render_buffer_color
				);

				glTexImage2D(
					GL_TEXTURE_2D, 0, GL_RGBA,
					tw, th, 0, GL_RGBA,
					GL_UNSIGNED_BYTE, nullptr
				);

				glBindRenderbuffer(
					GL_RENDERBUFFER,
					off_screen_render_buffer_depth
				);

				glRenderbufferStorage(
					GL_RENDERBUFFER,
					GL_DEPTH_COMPONENT,
					tw, th
				);

				// Check framebuffer allocations in all build configurations.
				gl_has_errors();
			}
		}
	}
	const int w = offscreen_w, h = offscreen_h;

	// First render to the custom framebuffer
	glBindFramebuffer(GL_FRAMEBUFFER, frame_buffer);
	debug_gl_check();
	// Clearing backbuffer
	glViewport(0, 0, w, h);
	glDepthRange(0.00001, 10);
	glClearColor(1.f, 1.f, 1.f, 1.f);
	glClearDepth(10.f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST); // native OpenGL does not work with a depth buffer
	// and alpha blending, one would have to sort
	// sprites back to front
	debug_gl_check();
	mat3 projection_2D = createProjectionMatrix();

	// Draw the Stage 1 practice arena
	drawTutorialArena(projection_2D);

	// Draw all textured meshes that have a position and size component

	// Update the blaster after physics moves the player.
	// This prevents the gun from lagging behind the running animation.
	for (Entity player : registry.players.entities) {

		// Keep the blaster still during the death fade instead of aiming.
		if (registry.deathTimers.has(player) ||
			(registry.healths.has(player) &&
				registry.healths.get(player).current_hp <= 0.f))
			continue;

		const Entity blaster = registry.players.get(player).blaster_sprite;

		if (!registry.motions.has(player) ||
			!registry.motions.has(blaster) ||
			!registry.renderRequests.has(blaster))
			continue;

		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Convert mouse position from the window to the game world.
		const vec2 mouse_world = camera_position +
			vec2((float)mouse_x - window_width_px / 2.f,
				(float)mouse_y - window_height_px / 2.f);

		// Select the equipped weapon's own firing animation.
		const float remaining_ms =
			registry.players.get(player).blaster_fire_timer_ms;

		// Read the equipped weapon from the new inventory system.
		const Weapon* active_weapon =
			weapon_system.getActiveWeapon(player);

		const WeaponType weapon_type =
			active_weapon
			? active_weapon->type
			: WeaponType::Gun;

		const TEXTURE_ASSET_ID frame =
			player_weapon_art::frame(weapon_type, remaining_ms);

		registry.renderRequests.get(blaster).used_texture = frame;

		const PlayerBlasterPose pose = WeaponSystem::getPlayerBlasterPose(
			registry.motions.get(player), mouse_world, frame);

		// Keep the weapon attached while the player moves and animates.
		Motion& blaster_motion = registry.motions.get(blaster);
		blaster_motion.position = pose.center;
		blaster_motion.angle = pose.angle;
		blaster_motion.scale = pose.scale;

		// Draw behind the robot when aiming up, otherwise in front.
		registry.renderRequests.get(blaster).layer = pose.layer;
	}

	// The one place that decides what is visible. Visible entities are grouped
	// by layer, so no sorting of the whole registry is needed. Buckets are
	// cleared, not erased, to reuse their memory between frames.
	for (auto& bucket : layer_buckets)
		bucket.second.clear();
	visible_enemies.clear();

	for (Entity entity : registry.renderRequests.entities)
	{
		// Hide defeated enemies immediately
		if (registry.enemies.has(entity) &&
			registry.healths.has(entity) &&
			registry.healths.get(entity).current_hp <= 0.f)
			continue;

		if (!registry.motions.has(entity))
			continue;

		// Cull by position: anything beyond the window is culled. 
		// Half of the entity's size is added so huge sprites (floors, boundaries) whose centre is far away but still cover the view are kept.
		const Motion& motion = registry.motions.get(entity);
		if (std::abs(motion.position.x - camera_position.x) >
			window_width_px + std::abs(motion.scale.x) / 2.f ||
			std::abs(motion.position.y - camera_position.y) >
			window_height_px + std::abs(motion.scale.y) / 2.f)
			continue;

		layer_buckets[registry.renderRequests.get(entity).layer].push_back(entity);
		if (registry.enemies.has(entity))
			visible_enemies.push_back(entity);
	}

	// Keep the player and weapon visible over the decorative cheese
	// at the Food Planet structure entrance.
	if (visual_theme::isFoodPlanet()) {

		const auto structures = layer_buckets.find(11);

		if (structures != layer_buckets.end()) {

			for (Entity player : registry.players.entities) {

				if (!registry.motions.has(player))
					continue;

				const Motion& player_motion =
					registry.motions.get(player);

				bool near_food_structure = false;

				for (Entity structure : structures->second) {

					if (registry.renderRequests.get(structure).used_texture !=
						TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER)
						continue;

					const Motion& structure_motion =
						registry.motions.get(structure);

					// Include enough padding for the player and blaster.
					const vec2 half_size =
						glm::abs(structure_motion.scale) / 2.f +
						vec2(80.f);

					const vec2 distance = glm::abs(
						player_motion.position -
						structure_motion.position
					);

					if (distance.x <= half_size.x &&
						distance.y <= half_size.y) {

						near_food_structure = true;
						break;
					}
				}

				if (!near_food_structure)
					continue;

				// Promote only the drawing layer for this frame.
				// Preserve the weapon's original order relative to the player.
				const auto promote_layer = [&](Entity entity) {

					if (!registry.renderRequests.has(entity))
						return;

					const int old_layer =
						registry.renderRequests.get(entity).layer;

					auto bucket = layer_buckets.find(old_layer);

					if (bucket == layer_buckets.end())
						return;

					auto& entities = bucket->second;

					const auto it = std::find(
						entities.begin(), entities.end(), entity
					);

					if (it == entities.end())
						return;

					entities.erase(it);

					layer_buckets[old_layer + 12].push_back(entity);
					};

				promote_layer(player);

				promote_layer(
					registry.players.get(player).blaster_sprite
				);
			}
		}
	}

	// Draw compact Food Planet interaction hints in world space.
	const auto drawFoodInteractionHints = [&]() {

		if (!visual_theme::isFoodPlanet() ||
			registry.players.entities.empty() ||
			registry.screenStates.components.empty() ||
			registry.screenStates.components[0].active_menu !=
			MenuState::None) {
			return;
		}

		const Entity player = registry.players.entities.front();

		if (!registry.motions.has(player) ||
			!registry.healths.has(player) ||
			registry.healths.get(player).current_hp <= 0.f ||
			registry.deathTimers.has(player)) {
			return;
		}

		const vec2 player_position =
			registry.motions.get(player).position;

		// Draw a compact label using the existing Food Planet HUD.
		const auto drawHint = [&](
			vec2 position,
			const std::string& label,
			vec3 ink)
			{
				constexpr float pixel_size = 1.4f;
				constexpr float height = 28.f;
				constexpr float opacity = 0.60f;

				const float text_width =
					(label.size() * 6.f - 1.f) * pixel_size;

				const float width = std::max(
					68.f,
					text_width + 24.f
				);

				// Reuse the illustrated HUD panel with adjustable opacity.
				drawUISprite(
					TEXTURE_ASSET_ID::UI_HUD_PANEL,
					position,
					{ width, height },
					projection_2D,
					vec3(1.f),
					vec2(1.f),
					0.f,
					opacity
				);

				// Keep the label slightly more opaque for readability.
				glBlendColor(0.f, 0.f, 0.f, 0.90f);

				glBlendFunc(
					GL_CONSTANT_ALPHA,
					GL_ONE_MINUS_CONSTANT_ALPHA
				);

				drawMenuLabel(
					label,
					position,
					projection_2D,
					pixel_size,
					ink
				);

				// Restore normal sprite blending.
				glBlendFunc(
					GL_SRC_ALPHA,
					GL_ONE_MINUS_SRC_ALPHA
				);
			};

		// Find the nearest entrance or exit.
		constexpr float door_hint_range = 300.f;

		std::optional<Entity> nearest_door;

		float nearest_door_distance =
			door_hint_range * door_hint_range;

		for (Entity door : registry.teleporters.entities) {

			if (!registry.motions.has(door) ||
				!registry.colliders.has(door))
				continue;

			const Teleporter& gate =
				registry.teleporters.get(door);

			// Only show doors belonging to the player's current area.
			if (registry.areaStates.has(player) &&
				gate.source_area !=
				registry.areaStates.get(player).current)
				continue;

			const vec2 difference =
				registry.motions.get(door).position -
				player_position;

			const float distance_squared =
				glm::dot(difference, difference);

			if (distance_squared < nearest_door_distance) {

				nearest_door_distance = distance_squared;
				nearest_door = door;
			}
		}

		// Display only one door hint to avoid duplicate exit labels.
		if (nearest_door.has_value()) {

			const Entity door = *nearest_door;

			const Teleporter& gate =
				registry.teleporters.get(door);

			const Motion& door_motion =
				registry.motions.get(door);

			const bool is_exit =
				gate.destination_area == AreaType::Overworld;

			const vec2 distance = glm::abs(
				player_position - door_motion.position
			);

			const vec2 door_half =
				glm::abs(door_motion.scale) / 2.f;

			// Match the existing teleport interaction bounds.
			const bool can_interact =
				distance.x <=
				PLAYER_HALF_EXTENTS.x + door_half.x &&
				distance.y <=
				PLAYER_HALF_EXTENTS.y + door_half.y;

			std::string label;

			if (!gate.enabled) {

				label = is_exit
					? "EXIT LOCKED"
					: "ENTRANCE LOCKED";
			}
			else if (can_interact) {

				const std::string key =
					GameSettings::keyName(
						game_settings().key(
							ControlAction::Interact
						)
					);

				label = key +
					(is_exit ? " TO EXIT" : " TO ENTER");
			}
			else {

				label = is_exit
					? "EXIT OPEN"
					: "ENTRANCE OPEN";
			}

			// Position the label directly above the sauce sprite.
			const float sprite_size =
				std::abs(door_motion.scale.x) *
				256.f / 240.f;

			const vec2 hint_position =
				door_motion.position -
				vec2(0.f, sprite_size / 2.f + 15.f);

			drawHint(
				hint_position,
				label,
				gate.enabled
				? visual_theme::successInk()
				: visual_theme::warningInk()
			);
		}

		// Find the nearest biscuit or sushi reward.
		constexpr float drop_hint_range = 320.f;

		std::optional<Entity> nearest_drop;

		float nearest_drop_distance =
			drop_hint_range * drop_hint_range;

		for (Entity drop : registry.upgradeDrops.entities) {

			if (!registry.motions.has(drop))
				continue;

			const vec2 difference =
				registry.motions.get(drop).position -
				player_position;

			const float distance_squared =
				glm::dot(difference, difference);

			if (distance_squared < nearest_drop_distance) {

				nearest_drop_distance = distance_squared;
				nearest_drop = drop;
			}
		}

		if (nearest_drop.has_value()) {

			const Entity drop = *nearest_drop;

			const UpgradeDrop& reward =
				registry.upgradeDrops.get(drop);

			const Motion& drop_motion =
				registry.motions.get(drop);

			const bool is_ability =
				reward.type == UpgradeDropType::Ability;

			std::string label = is_ability
				? "ABILITY REWARD"
				: "STAT UPGRADE";

			// Preserve the distinction between unlocks and upgrades.
			if (is_ability) {

				AbilitySystem abilities;

				if (const Ability* equipped =
					abilities.get_ability(player)) {

					label =
						equipped->upgrade == AbilityUpgrade::None
						? "ABILITY UPGRADE"
						: "ALREADY MAXED";
				}
			}
			else if (stat_upgrade_system.allMaxed(player)) {

				label = "ALREADY MAXED";
			}

			// Keep the label just above the reward artwork.
			const vec2 hint_position =
				drop_motion.position -
				vec2(
					0.f,
					std::abs(drop_motion.scale.y) *
					0.6f + 15.f
				);

			drawHint(
				hint_position,
				label,
				is_ability
				? vec3(0.43f, 0.24f, 0.58f)
				: vec3(0.55f, 0.32f, 0.12f)
			);
		}
		// Display nearby Food Planet weapon pickup hints.
		if (!registry.weaponPickups.entities.empty()) {

			constexpr float weapon_hint_range = 320.f;
			constexpr float weapon_hint_range_sq =
				weapon_hint_range * weapon_hint_range;

			const bool weapon_tutorial =
				registry.screenStates.components[0].tutorial_stage ==
				TutorialStage::WeaponPractice;

			// Reuse the actual weapon interaction lookup.
			const auto pickup_in_range =
				weapon_system.findPickupNear(player_position);

			for (Entity pickup : registry.weaponPickups.entities) {

				if (!registry.motions.has(pickup))
					continue;

				const vec2 position =
					registry.motions.get(pickup).position;

				const vec2 difference =
					position - player_position;

				// Keep all practice weapons labeled in the tutorial.
				if (!weapon_tutorial &&
					glm::dot(difference, difference) >
					weapon_hint_range_sq) {
					continue;
				}

				// Skip hints outside the visible camera area.
				const vec2 camera_delta =
					glm::abs(position - camera_position);

				if (camera_delta.x > window_width_px / 2.f + 100.f ||
					camera_delta.y > window_height_px / 2.f + 100.f) {
					continue;
				}

				const WeaponType type =
					registry.weaponPickups.get(pickup).type;

				// Leave a small gap between the weapon and its name.
				drawHint(
					position - vec2(0.f, 46.f),
					WeaponSystem::getInfo(type).name,
					visual_theme::panelInk()
				);

				// Show an interaction prompt only for the closest weapon.
				if (pickup_in_range.has_value() &&
					*pickup_in_range == pickup &&
					registry.weaponInventories.has(player)) {

					const WeaponInventory& inventory =
						registry.weaponInventories.get(player);

					const bool inventory_full =
						inventory.slots.size() >=
						WeaponInventory::MAX_WEAPONS;

					const std::string key =
						GameSettings::keyName(
							game_settings().key(
								ControlAction::Interact
							)
						);

					// Show whether the weapon can currently be collected.
					const bool cooling_down =
						inventory.swap_cooldown_ms > 0.f;

					const std::string label =
						cooling_down
						? "PLEASE WAIT"
						: key + (inventory_full
							? " TO SWAP"
							: " TO PICK UP");

					// Keep the interaction prompt separated from the weapon name.
					drawHint(
						position - vec2(0.f, 82.f),
						label,
						cooling_down
						? visual_theme::warningInk()
						: visual_theme::successInk()
					);
				}
			}
		}
	};

	// Draw the environment before interaction hints.
	const auto foreground_begin =
		layer_buckets.lower_bound(1);

	for (auto it = layer_buckets.begin();
		it != foreground_begin; ++it) {

		for (Entity entity : it->second)
			drawTexturedMesh(entity, projection_2D);
	}

	// Draw hints above structures but behind characters.
	drawFoodInteractionHints();

	// Draw the remaining sprites in their original order.
	for (auto it = foreground_begin;
		it != layer_buckets.end(); ++it) {

		for (Entity entity : it->second)
			drawTexturedMesh(entity, projection_2D);
	}

	/*
	// Show the boss's melee range while it prepares to swing.
	for (Entity boss_entity : registry.bossBehaviours.entities) {
		if (!registry.motions.has(boss_entity) ||
			!registry.healths.has(boss_entity) ||
			registry.healths.get(boss_entity).current_hp <= 0.f)
			continue;

		const BossBehavior& boss = registry.bossBehaviours.get(boss_entity);

		// Only show the warning during wind-up and impact.
		if (boss.melee_hit_anim_ms <= 100.f)
			continue;

		const vec2 center = registry.motions.get(boss_entity).position;
		const float range = 145.f;

		const bool winding_up = boss.melee_hit_anim_ms > 200.f;

		const vec3 warning_color = winding_up
			? vec3(1.f, 0.65f, 0.15f)
			: vec3(1.f, 0.2f, 0.15f);

		const float marker_length = winding_up ? 40.f : 65.f;
		const float thickness = winding_up ? 5.f : 10.f;

		// Four markers indicate how far the claws can reach.
		drawUIRectangle(
			center + vec2(0.f, -range),
			vec2(marker_length, thickness),
			warning_color, projection_2D);

		drawUIRectangle(
			center + vec2(0.f, range),
			vec2(marker_length, thickness),
			warning_color, projection_2D);

		drawUIRectangle(
			center + vec2(-range, 0.f),
			vec2(thickness, marker_length),
			warning_color, projection_2D);

		drawUIRectangle(
			center + vec2(range, 0.f),
			vec2(thickness, marker_length),
			warning_color, projection_2D);
	}
	*/

	// Draw enemy HP numbers and bars in one world-space pass.
	drawEnemyHealth(visible_enemies, projection_2D);

	//#ifndef NDEBUG
	//	// Temporarily display Food Structure 1's actual collision polygon.
	//	if (visual_theme::isFoodPlanet()) {
	//		for (Entity entity : registry.renderRequests.entities) {
	//
	//			if (registry.renderRequests.get(entity).used_texture !=
	//				TEXTURE_ASSET_ID::STRUCTURE_DEFENSE_BUNKER)
	//				continue;
	//
	//			if (!registry.colliders.has(entity) ||
	//				!registry.motions.has(entity))
	//				continue;
	//
	//			const Motion& motion = registry.motions.get(entity);
	//			const Collider& collider = registry.colliders.get(entity);
	//
	//			for (size_t i = 0; i < collider.vertices.size(); ++i) {
	//
	//				const size_t next =
	//					(i + 1) % collider.vertices.size();
	//
	//				const vec2 a = motion.position +
	//					collider.vertices[i] * motion.scale;
	//
	//				const vec2 b = motion.position +
	//					collider.vertices[next] * motion.scale;
	//
	//				const vec2 edge = b - a;
	//
	//				drawUIRectangle(
	//					(a + b) * 0.5f,
	//					{ glm::length(edge), 2.f },
	//					{ 1.f, 0.f, 1.f },
	//					projection_2D,
	//					std::atan2(edge.y, edge.x)
	//				);
	//			}
	//		}
	//	}
	//#endif

		//#ifndef NDEBUG
		//	// Temporary collision visualization hit box.
		//	constexpr bool show_enemy_hitboxes = true;
		//
		//	if (show_enemy_hitboxes) {
		//		for (Entity enemy : visible_enemies) {
		//
		//			if (!registry.colliders.has(enemy) ||
		//				!registry.motions.has(enemy))
		//				continue;
		//
		//			const Collider& collider = registry.colliders.get(enemy);
		//			const Motion& motion = registry.motions.get(enemy);
		//
		//			if (collider.type != ColliderType::Mesh ||
		//				collider.vertices.size() < 3)
		//				continue;
		//
		//			// Use exactly the same transform as mesh collision detection.
		//			Transform hitbox_transform;
		//			hitbox_transform.translate(motion.position);
		//
		//			if (collider.is_rotated)
		//				hitbox_transform.rotate(motion.angle);
		//
		//			hitbox_transform.scale(motion.scale);
		//
		//			// Draw the actual polygon edges in magenta.
		//			for (size_t i = 0; i < collider.vertices.size(); ++i) {
		//
		//				const size_t next =
		//					(i + 1) % collider.vertices.size();
		//
		//				const vec2 a = vec2(
		//					hitbox_transform.mat *
		//					vec3(collider.vertices[i], 1.f)
		//				);
		//
		//				const vec2 b = vec2(
		//					hitbox_transform.mat *
		//					vec3(collider.vertices[next], 1.f)
		//				);
		//
		//				const vec2 edge = b - a;
		//
		//				drawUIRectangle(
		//					(a + b) * 0.5f,
		//					{ glm::length(edge), 1.5f },
		//					{ 1.f, 0.f, 1.f },
		//					projection_2D,
		//					std::atan2(edge.y, edge.x)
		//				);
		//			}
		//		}
		//	}
		//#endif

			// Use screen coordinates instead of the camera's world coordinates for health bar HUD.
	mat3 ui_projection = {
		{ 2.f / window_width_px, 0.f, 0.f },
		{ 0.f, -2.f / window_height_px, 0.f },
		{ -1.f, 1.f, 1.f }
	};

	// Preserve the original weapon pickup hints in Classic.
	if (!visual_theme::isFoodPlanet()) {

		const vec2 screen_center =
			vec2(window_width_px, window_height_px) / 2.f;

		std::optional<Entity> pickup_in_range;
		if (registry.players.size() > 0) {
			const Entity player = registry.players.entities[0];
			if (registry.motions.has(player))
				pickup_in_range = weapon_system.findPickupNear(
					registry.motions.get(player).position);
		}

		for (Entity pickup : registry.weaponPickups.entities) {
			if (!registry.motions.has(pickup))
				continue;

			const vec2 screen =
				registry.motions.get(pickup).position - camera_position + screen_center;
			if (screen.x < -200.f || screen.x > window_width_px + 200.f ||
				screen.y < -100.f || screen.y > window_height_px + 100.f)
				continue;

			const std::string name = WeaponSystem::getInfo(
				registry.weaponPickups.get(pickup).type).name;

			// Use larger weapon names during tutorial practice
			const bool weapon_tutorial =
				!registry.screenStates.components.empty() &&
				registry.screenStates.components[0].tutorial_stage ==
				TutorialStage::WeaponPractice;

			const float name_scale = weapon_tutorial ? 2.5f : 2.f;
			const float name_width = (name.size() * 6.f - 1.f) * name_scale;

			// A dark strip behind the weapon name
			glBlendColor(0.f, 0.f, 0.f, 0.6f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				screen + vec2(0.f, -38.f),
				{ name_width + 12.f, weapon_tutorial ? 28.f : 22.f },
				{ 0.05f, 0.06f, 0.1f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			drawMenuLabel(
				name,
				screen + vec2(0.f, -38.f),
				ui_projection,
				name_scale
			);

			// Show the swap instruction when the player is nearby
			if (pickup_in_range.has_value() && *pickup_in_range == pickup) {

				const std::string swap_hint =
					GameSettings::keyName(
						game_settings().key(ControlAction::Interact)
					) + " TO SWAP";

				if (weapon_tutorial) {
					drawUIRectangle(
						screen + vec2(0.f, 38.f),
						{ std::max(130.f,
							(swap_hint.size() * 6.f - 1.f) * 2.f + 12.f),
							24.f },
						{ 0.12f, 0.16f, 0.22f },
						ui_projection
					);
				}

				drawMenuLabel(
					swap_hint,
					screen + vec2(0.f, 38.f),
					ui_projection,
					2.f
				);
			}
		}
	}

	for (const BossBehavior& boss : registry.bossBehaviours.components) {
		const bool sealed = boss.overload_remaining_ms > 0.f;
		if (!sealed && boss.overload_entry_remaining_ms <= 0.f)
			continue;

		const vec2 center = map_generation::structure_room_centers[2];
		const float radius = boss.overload_radius;
		const std::array<vec2, BossBehavior::pillar_count> corners = {
			center + vec2(radius, 0.f), center + vec2(0.f, radius),
			center - vec2(radius, 0.f), center - vec2(0.f, radius)
		};
		const float pulse = 1.f - std::fmod(boss.overload_remaining_ms / 420.f, 1.f);
		for (std::size_t i = 0; i < corners.size(); ++i) {
			const vec2 first = corners[i];
			const vec2 second = corners[(i + 1) % corners.size()];
			const vec2 link = second - first;
			const float angle = std::atan2(link.y, link.x);
			const vec2 midpoint = (first + second) / 2.f;
			const float length = glm::length(link);
			drawUIRectangle(midpoint, { length, sealed ? BossBehavior::overload_link_width : 5.f },
				sealed ? vec3(0.7f, 0.12f, 0.05f) : vec3(0.55f, 0.32f, 0.12f), projection_2D, angle);
			if (sealed) {
				drawUIRectangle(midpoint, { length, 7.f }, { 1.f, 0.60f, 0.15f }, projection_2D, angle);
				constexpr int link_bullet_count = 6;
				for (int j = 0; j < link_bullet_count; ++j) {
					const float progress = (j + pulse) / link_bullet_count;
					drawUIRectangle(first + link * progress, { 19.f, 13.f },
						{ 1.f, 0.88f, 0.45f }, projection_2D, angle);
				}
			}
		}

		const std::string label = sealed
			? "SURVIVE " + std::to_string(static_cast<int>(std::ceil(boss.overload_remaining_ms / 1000.f))) + "S"
			: "REACTOR OVERLOAD";
		drawMenuLabel(label, { window_width_px / 2.f, 35.f }, ui_projection, 3.f);
	}

	// Hide player HUD during training
	const bool hide_player_hud =
		!registry.screenStates.components.empty() &&
		(registry.screenStates.components[0].tutorial_stage == TutorialStage::Stage1 ||
			registry.screenStates.components[0].tutorial_stage == TutorialStage::Stage2 ||
			registry.screenStates.components[0].active_menu == MenuState::TutorialIntro);

	// // Hide HUD during Stage 1
	// const ScreenState& screen =
	// 	registry.screenStates.components[0];

	// Classic HUD uses M4's original translucent background.
	const bool food_hud = visual_theme::isFoodPlanet();

	const auto drawClassicHUDPanel = [&](vec2 position, vec2 size,
		float opacity = 0.5f) {

			glEnable(GL_BLEND);
			glBlendColor(0.f, 0.f, 0.f, opacity);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				position, size,
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		};

	// Shared continuous HUD bar for both visual themes.
	const auto drawContinuousHUDBar = [&](
		vec2 position,
		float width,
		float height,
		float ratio,
		vec3 color,
		vec3 track_color = vec3(0.08f, 0.10f, 0.14f))
		{
			drawUIRectangle(
				position,
				{ width, height },
				track_color,
				ui_projection
			);

			const float fill =
				width * std::clamp(ratio, 0.f, 1.f);

			if (fill > 0.f) {

				drawUIRectangle(
					position + vec2((fill - width) / 2.f, 0.f),
					{ fill, height },
					color,
					ui_projection
				);
			}
		};

	// Draw the player HUD using the active visual theme.
	// Classic uses continuous bars; Food Planet uses illustrated bar frames.
	if (registry.players.size() > 0 && !hide_player_hud) {
		Entity player = registry.players.entities[0];

		if (registry.healths.has(player) && registry.stats.has(player)) {
			const Health& health = registry.healths.get(player);
			const Stats& stats = registry.stats.get(player);
			const Player& progression = registry.players.get(player);

			const bool show_shield = registry.shieldAbilities.has(player);

			const float center_x = 100.f;

			// Preserve each theme's original HUD dimensions.
			const float panel_width = food_hud ? 180.f : 170.f;

			const float panel_height = food_hud
				? panel_width * 348.f / 516.f +
				(show_shield ? 65.f : 0.f)
				: (show_shield ? 175.f : 115.f);

			const float panel_bottom =
				window_height_px - (food_hud ? 6.f : 7.5f);

			const float panel_top = panel_bottom - panel_height;

			const vec2 panel_center = {
				center_x,
				panel_bottom - panel_height / 2.f
			};

			// Draw the appropriate background.
			if (food_hud) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_HUD_PANEL,
					panel_center,
					{ panel_width, panel_height },
					ui_projection
				);
			}
			else {
				drawClassicHUDPanel(
					panel_center,
					{ panel_width, panel_height }
				);
			}

			// Both themes use the same health and XP values.
			const float hp_ratio = glm::clamp(
				health.current_hp / std::max(1.f, stats.max_health),
				0.f, 1.f
			);

			const bool max_level =
				progression.level >= progression.level_cap ||
				stat_upgrade_system.allMaxed(player);

			// Preserve the shared XP calculation for both visual themes.
			const float xp_ratio = max_level ? 1.f : glm::clamp(
				static_cast<float>(progression.current_xp) /
				static_cast<float>(std::max(1, progression.xp_to_next_level)),
				0.f, 1.f
			);

			// Draw either an illustrated bar or the original M4 continuous bar.
			const auto draw_hud_bar = [&](float y, float ratio,
				TEXTURE_ASSET_ID first_texture, bool round_up,
				vec3 classic_color, vec3 tint = vec3(1.f)) {

					if (food_hud) {
						const int frame = std::clamp(
							static_cast<int>(
								round_up
								? std::ceil(ratio * 10.f)
								: std::floor(ratio * 10.f)
								),
							0, 10
						);

						const TEXTURE_ASSET_ID texture =
							static_cast<TEXTURE_ASSET_ID>(
								static_cast<int>(first_texture) + frame
								);

						drawUISprite(
							texture,
							{ center_x, y },
							{ 144.f, 144.f * 79.f / 516.f },
							ui_projection,
							tint
						);
					}
					else {
						// Original M4 bar dimensions and colours.
						drawContinuousHUDBar(
							{ center_x, y },
							154.f, 10.f,
							ratio, classic_color
						);
					}
				};

			// Fit numeric labels inside the panel in either theme.
			const auto draw_hud_label = [&](const std::string& text,
				float y, vec3 food_color) {

					const float pixel_size = std::min(
						food_hud ? 1.8f : 2.f,
						(food_hud ? 144.f : 154.f) /
						(text.size() * 6.f - 1.f)
					);

					drawMenuLabel(
						text,
						{ center_x, y },
						ui_projection,
						pixel_size,
						food_hud ? food_color : vec3(1.f)
					);
				};

			// HEALTH
			const int current_hp = std::max(
				0, static_cast<int>(std::ceil(health.current_hp))
			);

			const int max_hp = std::max(
				0, static_cast<int>(std::round(stats.max_health))
			);

			const std::string hp_text =
				"HP " + std::to_string(current_hp) +
				"/" + std::to_string(max_hp);

			draw_hud_label(
				hp_text,
				window_height_px - 108.f,
				{ 0.55f, 0.20f, 0.18f }
			);

			draw_hud_bar(
				window_height_px - 84.f,
				hp_ratio,
				TEXTURE_ASSET_ID::UI_HUD_HP_00,
				true,
				{ 0.85f, 0.35f, 0.40f }
			);

			// EXPERIENCE
			const std::string xp_text = max_level
				? "XP MAX"
				: "XP " + std::to_string(progression.current_xp) +
				"/" + std::to_string(progression.xp_to_next_level);

			draw_hud_label(
				xp_text,
				window_height_px - 53.f,
				{ 0.06f, 0.20f, 0.36f }
			);

			draw_hud_bar(
				window_height_px - 29.f,
				xp_ratio,
				TEXTURE_ASSET_ID::UI_HUD_XP_00,
				false,
				{ 0.25f, 0.65f, 0.95f }
			);

			// SHIELD
			if (show_shield) {
				const ShieldAbility& ability =
					registry.shieldAbilities.get(player);

				const float shield_cap = ability.capacity(progression, stats.max_health);

				const int current_shield = std::max(
					0, static_cast<int>(std::round(ability.shield_hp))
				);

				const int max_shield = std::max(
					0, static_cast<int>(std::round(shield_cap))
				);

				std::string shield_text =
					"SHIELD " + std::to_string(current_shield);

				shield_text += "/" + std::to_string(max_shield);

				const float shield_ratio = glm::clamp(
					ability.shield_hp / std::max(1.f, shield_cap),
					0.f, 1.f
				);

				draw_hud_label(
					shield_text,
					window_height_px - (food_hud ? 163.f : 164.f),
					{ 0.05f, 0.30f, 0.26f }
				);

				draw_hud_bar(
					window_height_px - (food_hud ? 139.f : 140.f),
					shield_ratio,
					TEXTURE_ASSET_ID::UI_HUD_XP_00,
					true,
					{ 0.35f, 0.85f, 0.80f },
					{ 0.65f, 1.25f, 0.91f }
				);
			}

			// EQUIPPED WEAPONS
			if (const Weapon* active_weapon =
				weapon_system.getActiveWeapon(player)) {

				const Weapon* other_weapon = nullptr;
				int swap_tenths = 0;

				// Find the secondary weapon in the player's inventory.
				if (registry.weaponInventories.has(player)) {

					const WeaponInventory& inventory =
						registry.weaponInventories.get(player);
					swap_tenths = static_cast<int>(std::ceil(inventory.swap_cooldown_ms / 100.f));

					if (inventory.slots.size() > 1) {

						const Entity other_entity = inventory.slots[
							(inventory.active + 1) %
								inventory.slots.size()
						];

						if (registry.weapons.has(other_entity)) {
							other_weapon =
								&registry.weapons.get(other_entity);
						}
					}
				}

				// Preserve each theme's existing weapon strip dimensions.
				const float strip_height = food_hud
					? panel_width * 122.f / 616.f
					: 24.f;

				const float bottom_strip_y =
					panel_top - 4.f - strip_height / 2.f;

				const float strip_spacing = strip_height + 4.f;

				// Draw one weapon strip using the active visual theme.
				const auto draw_weapon_strip = [&](
					float y, const std::string& text, bool active)
					{
						const vec2 center = { center_x, y };

						if (food_hud) {

							// Preserve the illustrated green Food Planet frame.
							const auto artwork = preparation_ui::fitArtwork(
								{ 2552.f, 1854.f },
								{ 1276.f, 1140.f },
								{ 1892.f, 1262.f },
								center,
								{ panel_width, strip_height }
							);

							drawUISprite(
								TEXTURE_ASSET_ID::UI_BUTTON_GREEN,
								artwork.position,
								artwork.size,
								ui_projection,
								active ? vec3(1.f) : vec3(0.85f)
							);

							drawMenuLabel(
								text,
								center,
								ui_projection,
								std::min(
									2.f,
									150.f / (text.size() * 6.f - 1.f)
								),
								{ 0.16f, 0.22f, 0.10f }
							);
						}
						else {

							// Preserve the Classic translucent weapon strip.
							drawClassicHUDPanel(
								center,
								{ panel_width, strip_height },
								active ? 0.75f : 0.5f
							);

							drawMenuLabel(
								text,
								center,
								ui_projection,
								std::min(
									2.f,
									160.f / (text.size() * 6.f - 1.f)
								),
								active
								? vec3(1.f)
								: vec3(0.75f, 0.80f, 0.85f)
							);
						}
					};

				const float active_strip_y = other_weapon || swap_tenths > 0
					? bottom_strip_y - strip_spacing
					: bottom_strip_y;

				draw_weapon_strip(
					active_strip_y,
					std::string("WEAPON: ") +
					WeaponSystem::getInfo(active_weapon->type).name,
					true
				);

				if (swap_tenths > 0) {
					draw_weapon_strip(
						bottom_strip_y,
						"SWAP IN " + std::to_string(swap_tenths / 10) + "." +
						std::to_string(swap_tenths % 10) + " S",
						false
					);
				}
				else if (other_weapon) {

					draw_weapon_strip(
						bottom_strip_y,
						std::string("SWAP(") +
						GameSettings::keyName(
							game_settings().key(ControlAction::SwapWeapon)
						) + "): " +
						WeaponSystem::getInfo(other_weapon->type).name,
						false
					);
				}
			}

			// Display the equipped ability using the active visual theme.
			if (registry.shieldAbilities.has(player) ||
				registry.rageAbilities.has(player) ||
				registry.bigBulletAbilities.has(player) ||
				registry.shockwaveAbilities.has(player) ||
				registry.fireZoneAbilities.has(player)) {

				const Ability* ability = nullptr;
				const char* ability_name = "SHIELD";

				AbilityChoice equipped_choice = AbilityChoice::Shield;
				vec3 icon_color = { 0.35f, 0.85f, 0.80f };

				if (registry.shieldAbilities.has(player)) {
					ability = &registry.shieldAbilities.get(player);
				}
				else if (registry.rageAbilities.has(player)) {
					ability = &registry.rageAbilities.get(player);
					ability_name = "RAGE";
					equipped_choice = AbilityChoice::Rage;
					icon_color = { 0.95f, 0.55f, 0.25f };
				}
				else if (registry.shockwaveAbilities.has(player)) {
					ability = &registry.shockwaveAbilities.get(player);
					ability_name = "SHOCKWAVE";
					equipped_choice = AbilityChoice::Shockwave;
					icon_color = { 0.2f, 0.8f, 1.f };
				}
				else if (registry.fireZoneAbilities.has(player)) {
					ability = &registry.fireZoneAbilities.get(player);
					equipped_choice = AbilityChoice::FireZone;
					ability_name = "FIRE ZONE";

					if (ability->upgrade == AbilityUpgrade::FireZoneSlowBurn)
						ability_name = "SLOW BURN";
					else if (ability->upgrade == AbilityUpgrade::FireZoneRekindle)
						ability_name = "REKINDLE";
					else if (ability->upgrade == AbilityUpgrade::FireZoneWildfire)
						ability_name = "WILDFIRE";

					icon_color = { 1.f, 0.35f, 0.12f };
				}
				else {
					ability = &registry.bigBulletAbilities.get(player);
					equipped_choice = AbilityChoice::BigBullet;
					ability_name = "BIG BULLET";

					if (ability->upgrade == AbilityUpgrade::BigBulletHeavy)
						ability_name = "HEAVY SHOT";
					else if (ability->upgrade == AbilityUpgrade::BigBulletMagazine)
						ability_name = "MAGAZINE";
					else if (ability->upgrade == AbilityUpgrade::BigBulletDoubleShot)
						ability_name = "DOUBLE SHOT";

					icon_color = { 0.65f, 0.45f, 0.85f };
				}

				// Display the equipped upgrade name in both visual themes.
				if (ability->upgrade != AbilityUpgrade::None) {

					ability_name =
						get_ability_upgrade_info(ability->upgrade).title;
				}

				// Magazine and Rekindle now share the same charge system.
				const bool show_charges = ability->max_charges > 1;

				const std::string charge_text =
					std::to_string(ability->charges) + "/" +
					std::to_string(ability->max_charges) +
					(equipped_choice == AbilityChoice::BigBullet
						? " SHOTS" : " CASTS");

				const float ability_x = 270.f;
				const float bottom = static_cast<float>(window_height_px);

				const vec3 ability_text_color = food_hud
					? visual_theme::panelInk()
					: vec3(1.f);

				// Calculate the current cooldown and ability status.
				const int seconds_left = static_cast<int>(std::ceil(
					std::max(0.f, ability->cooldown_remaining_ms) / 1000.f
				));

				const bool rage_active =
					registry.rageAbilities.has(player) &&
					ability->effect_remaining_ms > 0.f;

				std::string cooldown_text = seconds_left > 0
					? std::to_string(seconds_left) + " SEC"
					: (rage_active ? "ACTIVE" : "READY");

				// Preserve the Double Shot burst indicator.
				if (seconds_left == 0 &&
					registry.bigBulletAbilities.has(player) &&
					registry.bigBulletAbilities.get(player).second_shot_pending) {

					cooldown_text = "BURST";
				}

				// Support both Magazine and Rekindle's stored charges.
				if (show_charges) {
					cooldown_text = ability->charges == ability->max_charges
						? "FULL"
						: "NEXT " + std::to_string(seconds_left) + " SEC";
				}

				// Display the progress of the next available charge.
				const float cooldown_ratio = glm::clamp(
					1.f - ability->cooldown_remaining_ms /
					std::max(1.f, ability->cooldown_ms),
					0.f,
					1.f
				);

				// Fit longer upgrade names inside the compact HUD.
				const auto draw_ability_label = [&](const std::string& text,
					float y, float max_pixel_size = 2.f) {

						if (text.empty())
							return;

						const float max_width = food_hud ? 120.f : 108.f;

						const float pixel_size = std::min(
							max_pixel_size,
							max_width / (text.size() * 6.f - 1.f)
						);

						drawMenuLabel(
							text,
							{ ability_x, y },
							ui_projection,
							pixel_size,
							ability_text_color
						);
					};

				// CLASSIC ABILITY HUD
				if (!food_hud) {

					// Compact translucent panel with a centered ability icon.
					drawClassicHUDPanel(
						{ ability_x, bottom - 76.f },
						{ 124.f, 140.f }
					);

					// Show available charges and their recharge status.
					std::string status = cooldown_text;

					if (show_charges) {
						status = charge_text + " " +
							(ability->charges == ability->max_charges
								? "FULL"
								: std::to_string(seconds_left) + " SEC");
					}

					draw_ability_label(
						status,
						bottom - 134.f,
						1.9f
					);

					// Display the upgraded icon when available.
					const TEXTURE_ASSET_ID icon =
						ability_ui::classicEquippedIcon(
							equipped_choice,
							ability->upgrade
						);

					if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT) {
						drawUISprite(
							icon,
							{ ability_x, bottom - 95.f },
							{ 60.f, 60.f },
							ui_projection
						);
					}

					// Keep the ability name immediately above the cooldown bar.
					draw_ability_label(
						ability_name,
						bottom - 56.f,
						1.65f
					);

					drawContinuousHUDBar(
						{ ability_x, bottom - 38.f },
						102.f, 8.f,
						cooldown_ratio,
						icon_color
					);

					// Activation instruction below the bar.
					draw_ability_label(
						"RIGHT CLICK",
						bottom - 18.f,
						1.5f
					);
				}

				// FOOD PLANET ABILITY HUD
				else {

					// Preserve the existing tutorial highlight bounds.
					drawUISprite(
						TEXTURE_ASSET_ID::UI_HUD_PANEL,
						{ ability_x, bottom - 76.f },
						{ 150.f, 140.f },
						ui_projection
					);

					std::string status = cooldown_text;

					if (show_charges) {

						status = charge_text + " " +
							(ability->charges == ability->max_charges
								? "FULL"
								: std::to_string(seconds_left) + " SEC");
					}

					// Keep the status text inside the panel's inner frame.
					draw_ability_label(
						status,
						bottom - 125.f,
						1.7f
					);

					const TEXTURE_ASSET_ID icon =
						ability_ui::equippedIcon(
							equipped_choice,
							ability->upgrade,
							true
						);

					// Display the ability icon without stretching its artwork.
					if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT) {

						drawUISprite(
							icon,
							{ ability_x, bottom - 94.f },
							{ 50.f, 50.f },
							ui_projection
						);
					}

					draw_ability_label(
						ability_name,
						bottom - 63.f,
						1.65f
					);

					// Use a continuous bar with a dark, food-themed track.
					drawContinuousHUDBar(
						{ ability_x, bottom - 44.f },
						108.f,
						10.f,
						cooldown_ratio,
						icon_color,
						{ 0.27f, 0.20f, 0.14f }
					);

					// Leave padding above the lower HUD border.
					draw_ability_label(
						"RIGHT CLICK",
						bottom - 25.f,
						1.5f
					);
				}
			}
		}
	}

	// Keep HP Recovery's extra control visible beside the ability HUD.
	if (!registry.players.entities.empty() &&
		!registry.screenStates.components.empty()) {

		const Entity player = registry.players.entities[0];
		const ScreenState& screen = registry.screenStates.components[0];

		if (screen.active_menu == MenuState::None &&
			screen.tutorial_stage == TutorialStage::Inactive &&
			registry.healths.has(player) &&
			registry.healths.get(player).current_hp > 0.f &&
			!registry.deathTimers.has(player) &&
			registry.shieldAbilities.has(player) &&
			registry.shieldAbilities.get(player).upgrade ==
			AbilityUpgrade::ShieldRecovery) {

			const float hint_x = 535.f;

			glBlendColor(0.f, 0.f, 0.f, 0.5f);
			glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

			drawUIRectangle(
				{ hint_x, window_height_px - 65.f },
				{ 340.f, 115.f },
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);

			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			drawMenuLabel(
				"RIGHT CLICK: SHIELD",
				{ hint_x, window_height_px - 109.f },
				ui_projection, 2.f
			);

			drawMenuLabel(
				"SHIFT + RIGHT CLICK: HEAL",
				{ hint_x, window_height_px - 87.f },
				ui_projection, 2.f
			);

			drawMenuLabel(
				"2 SHIELD / 1 HP",
				{ hint_x, window_height_px - 65.f },
				ui_projection, 2.f
			);

			drawMenuLabel(
				"SHIELD COOLDOWN 10 SEC",
				{ hint_x, window_height_px - 43.f },
				ui_projection, 2.f
			);

			drawMenuLabel(
				"KEEPS UNUSED SHIELD",
				{ hint_x, window_height_px - 21.f },
				ui_projection, 2.f
			);
		}
	}

	// Display the remaining Rage duration using the active visual theme.
	// This timer is separate from the ability's normal cooldown.
	if (registry.players.size() > 0 && !hide_player_hud) {

		const Entity player = registry.players.entities[0];

		if (registry.rageAbilities.has(player)) {

			const RageAbility& ability =
				registry.rageAbilities.get(player);

			if (ability.effect_remaining_ms > 0.f) {

				// Avoid overlapping the ability trial instruction panel
				const ScreenState& screen =
					registry.screenStates.components[0];

				const bool ability_trial =
					screen.tutorial_stage == TutorialStage::Stage6 &&
					screen.tutorial_task == TutorialTask::Stage6AbilityCombat;

				const float center_x = ability_trial
					? 220.f
					: window_width_px / 2.f;

				// Display the remaining duration to one decimal place.
				const int time_left = static_cast<int>(
					std::ceil(ability.effect_remaining_ms / 100.f)
					);

				std::string rage_name = "RAGE ";

				if (ability.upgrade == AbilityUpgrade::RageEndless)
					rage_name = "ENDLESS RAGE ";
				else if (ability.upgrade == AbilityUpgrade::RageFrenzy)
					rage_name = "FRENZY RAGE ";
				else if (ability.upgrade == AbilityUpgrade::RageLastStand)
					rage_name = "LAST STAND ";

				const std::string rage_text =
					rage_name +
					std::to_string(time_left / 10) + "." +
					std::to_string(time_left % 10) + " SEC";

				std::string detail_text;
				if (ability.upgrade == AbilityUpgrade::RageFrenzy) {
					detail_text = "LOW HP BOOSTS FIRING";
				}
				else if (ability.upgrade == AbilityUpgrade::RageLastStand) {
					const long lifesteal_percent = std::lround(ability.lifesteal_ratio * 100.f);
					detail_text = "LIFESTEAL " + std::to_string(lifesteal_percent) + "%";
				}

				// Preserve the original duration bar calculation.
				const float rage_ratio = glm::clamp(
					ability.effect_remaining_ms /
					std::max(1.f, ability.activation_duration_ms),
					0.f, 1.f
				);

				// FOOD PLANET RAGE HUD
				if (food_hud) {

					// Leave room for the boss overload warning.
					const bool boss_warning = std::any_of(
						registry.bossBehaviours.components.begin(),
						registry.bossBehaviours.components.end(),
						[](const BossBehavior& boss) {

							return boss.overload_remaining_ms > 0.f ||
								boss.overload_entry_remaining_ms > 0.f;
						}
					);

					const float y_offset = boss_warning ? 45.f : 0.f;

					// Use a compact panel with optional space for upgrade details.
					const float panel_height =
						detail_text.empty() ? 78.f : 104.f;

					const float panel_top = 12.f + y_offset;

					const vec2 panel_center = {
						center_x,
						panel_top + panel_height / 2.f
					};

					const vec3 ink = visual_theme::panelInk();

					// Reuse the existing illustrated HUD texture.
					drawUISprite(
						TEXTURE_ASSET_ID::UI_HUD_PANEL,
						panel_center,
						{ 300.f, panel_height },
						ui_projection
					);

					drawMenuLabel(
						rage_text,
						{ center_x, panel_top + 23.f },
						ui_projection,
						std::min(
							2.f,
							252.f / (rage_text.size() * 6.f - 1.f)
						),
						ink
					);

					if (!detail_text.empty()) {

						drawMenuLabel(
							detail_text,
							{ center_x, panel_top + 45.f },
							ui_projection,
							1.6f,
							{ 0.55f, 0.25f, 0.10f }
						);
					}

					// Display the actual remaining Rage duration.
					drawContinuousHUDBar(
						{
							center_x,
							panel_top + panel_height - 22.f
						},
						230.f,
						10.f,
						rage_ratio,
						{ 0.95f, 0.55f, 0.25f },
						{ 0.27f, 0.20f, 0.14f }
					);
				}

				// CLASSIC RAGE HUD
				else {

					constexpr float bar_width = 340.f;

					// Preserve the original Classic appearance.
					drawUIRectangle(
						{ center_x, 52.f },
						{ 390.f, 94.f },
						{ 0.12f, 0.16f, 0.22f },
						ui_projection
					);

					drawMenuLabel(
						rage_text,
						{ center_x, 32.f },
						ui_projection,
						2.f
					);

					if (!detail_text.empty()) {
						drawMenuLabel(
							detail_text,
							{ center_x, 53.f },
							ui_projection,
							2.f
						);
					}

					drawUIRectangle(
						{ center_x, 75.f },
						{ bar_width, 14.f },
						{ 0.08f, 0.10f, 0.14f },
						ui_projection
					);

					const float fill_width =
						bar_width * rage_ratio;

					if (fill_width > 0.f) {
						drawUIRectangle(
							{
								center_x - bar_width / 2.f +
									fill_width / 2.f,
								75.f
							},
							{ fill_width, 14.f },
							{ 0.95f, 0.55f, 0.25f },
							ui_projection
						);
					}
				}
			}
		}
	}

	// Show the score in the upper-left corner during gameplay.
	if (!registry.screenStates.components.empty()) {
		const ScreenState& score_screen =
			registry.screenStates.components[0];

		const bool gameplay_visible =
			score_screen.active_menu == MenuState::None ||
			score_screen.active_menu == MenuState::ResumeCountdown;

		// The initial movement and shooting lesson does not need a score.
		if (gameplay_visible &&
			(score_screen.tutorial_stage == TutorialStage::Inactive ||
				score_screen.tutorial_stage == TutorialStage::Stage3) &&
			!registry.players.entities.empty()) {

			drawScoreHUD(ui_projection);
		}
	}

	// Draw the stat-upgrade menu using the active visual theme.
	// Both themes share the same offers, upgrade values and click areas.
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu == MenuState::LevelUp &&
		!registry.players.entities.empty()) {

		const Player& player =
			registry.players.get(registry.players.entities.front());

		const ScreenState& screen =
			registry.screenStates.components[0];

		const auto& stat_choices = screen.stat_choices;

		const bool tutorial_stat_menu =
			screen.tutorial_stage != TutorialStage::Inactive;

		const size_t stat_card_count = screen.stat_offer_count();

		const bool food_stat_menu =
			!tutorial_stat_menu && visual_theme::isFoodPlanet();

		const vec3 text_color = tutorial_stat_menu
			? vec3(0.90f, 0.94f, 1.f)
			: visual_theme::panelInk();

		const vec2 menu_center = {
			window_width_px / 2.f,
			window_height_px / 2.f
		};

		// Dim gameplay behind the upgrade menu.
		glBlendColor(0.f, 0.f, 0.f, 0.7f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			menu_center,
			{ float(window_width_px), float(window_height_px) },
			{ 0.03f, 0.04f, 0.08f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// Tutorial uses a larger panel for all eight upgrades.
		// Normal gameplay keeps its original themed panels.
		if (tutorial_stat_menu) {
			drawUIRectangle(
				menu_center,
				{ 1040.f, 730.f },
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);
		}
		else if (food_stat_menu) {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_LEVEL_UP_PANEL,
				preparation_ui::panelCenter(),
				preparation_ui::panelSize(),
				ui_projection
			);
		}
		else {
			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
				menu_center,
				{ 880.f, 500.f },
				ui_projection
			);
		}

		drawMenuLabel(
			"CHOOSE ONE STAT TO LEVEL UP",
			{
				menu_center.x,
				menu_center.y - (tutorial_stat_menu ? 320.f : 174.f)
			},
			ui_projection, 3.f, text_color
		);

		// Texture arrays follow the order of StatUpgradeType.
		static constexpr std::array<TEXTURE_ASSET_ID, 8> food_cards = {
			TEXTURE_ASSET_ID::UI_UPGRADE_HEALTH,
			TEXTURE_ASSET_ID::UI_UPGRADE_DAMAGE,
			TEXTURE_ASSET_ID::UI_UPGRADE_SPEED,
			TEXTURE_ASSET_ID::UI_UPGRADE_BULLET_SPEED,
			TEXTURE_ASSET_ID::UI_UPGRADE_HEALTH_REGEN,
			TEXTURE_ASSET_ID::UI_UPGRADE_FIRE_RATE,
			TEXTURE_ASSET_ID::UI_UPGRADE_BULLET_SIZE,
			TEXTURE_ASSET_ID::UI_UPGRADE_PIERCE
		};

		static constexpr std::array<TEXTURE_ASSET_ID, 8> classic_icons = {
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_HEALTH,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_DAMAGE,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_MOVE_SPEED,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_BULLET_SPEED,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_HEALTH_REGEN,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_FIRE_RATE,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_BULLET_SIZE,
			TEXTURE_ASSET_ID::CLASSIC_UPGRADE_PIERCE
		};

		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		const int hovered_card = StatUpgradeSystem::getCardAt(
			float(mouse_x),
			float(mouse_y),
			stat_card_count
		);

		for (size_t i = 0; i < stat_card_count; ++i) {

			const StatUpgradeType type = stat_choices[i];

			if (type == StatUpgradeType::COUNT)
				continue;

			const size_t index = static_cast<size_t>(type);

			const StatUpgradeInfo& info =
				StatUpgradeSystem::getInfo(type);

			const vec2 center =
				StatUpgradeSystem::getCardCenter(i, stat_card_count);

			const vec2 card_size =
				StatUpgradeSystem::getCardSize();

			const bool hovered = hovered_card == static_cast<int>(i);

			const float change = player.upgrades.increase_per_level[index];
			std::string amount = std::to_string(std::abs(change));

			while (amount.size() > 1 && amount.back() == '0')
				amount.pop_back();

			if (amount.back() == '.')
				amount.pop_back();

			const std::string effect = (change < 0.f ? "LESS " : "GAIN ") + amount;
			const std::string name = info.name;
			const std::string units = info.effect_text;

			if (food_stat_menu) {

				// Preserve the existing hand-drawn Food Planet cards.
				vec3 label_color = text_color;

				if (type == StatUpgradeType::Health)
					label_color = { 0.32f, 0.46f, 0.33f };
				else if (type == StatUpgradeType::Damage)
					label_color = { 0.65f, 0.32f, 0.02f };
				else if (type == StatUpgradeType::MoveSpeed)
					label_color = { 0.04f, 0.22f, 0.50f };

				const auto art = preparation_ui::fitArtwork(
					{ 2552.f, 1854.f },
					{ 833.f, 465.f },
					{ 1616.f, 1421.f },
					center,
					card_size
				);

				drawUISprite(
					food_cards[index],
					art.position,
					art.size,
					ui_projection
				);

				const float name_pixel_size = std::min(
					3.f,
					(card_size.x - 60.f) /
					(name.size() * 6.f - 1.f)
				);

				drawMenuLabel(
					name,
					center + vec2(0.f, 75.f),
					ui_projection,
					name_pixel_size,
					label_color
				);

				drawMenuLabel(
					effect,
					center + vec2(0.f, 158.f),
					ui_projection, 2.4f, label_color
				);

				const float units_pixel_size = std::min(
					2.f, 150.f / (units.size() * 6.f - 1.f)
				);

				drawMenuLabel(
					units,
					center + vec2(0.f, 188.f),
					ui_projection,
					units_pixel_size,
					label_color
				);
			}
			else {

				// Classic cards share one reusable metallic frame.
				const vec3 accent = info.color;

				const vec3 border = hovered
					? vec3(0.65f, 0.85f, 1.f)
					: vec3(0.32f, 0.43f, 0.54f);

				const vec3 background = hovered
					? vec3(0.19f, 0.27f, 0.35f)
					: vec3(0.12f, 0.17f, 0.24f);

				// Outer metallic frame and inner card surface.
				drawUIRectangle(
					center, card_size,
					border, ui_projection
				);

				drawUIRectangle(
					center,
					card_size - vec2(6.f),
					background,
					ui_projection
				);

				// Colour-coded accent across the top of each card.
				drawUIRectangle(
					center + vec2(0.f, -card_size.y / 2.f + 6.f),
					{ card_size.x - 12.f, 5.f },
					accent,
					ui_projection
				);

				// Fit the stat name inside the card header.
				const float name_pixels = std::min(
					2.8f,
					(card_size.x - 24.f) /
					(name.size() * 6.f - 1.f)
				);

				drawMenuLabel(
					name,
					center + vec2(0.f, -100.f),
					ui_projection,
					name_pixels,
					text_color
				);

				// Draw the individual sci-fi upgrade icon.
				drawUISprite(
					classic_icons[index],
					center + vec2(0.f, -27.f),
					{ 120.f, 120.f },
					ui_projection,
					hovered ? vec3(1.08f) : vec3(1.f)
				);

				// Separate the icon from its upgrade information.
				drawUIRectangle(
					center + vec2(0.f, 40.f),
					{ card_size.x - 30.f, 2.f },
					border,
					ui_projection
				);

				drawMenuLabel(
					effect,
					center + vec2(0.f, 65.f),
					ui_projection, 2.6f, text_color
				);

				const float units_pixels = std::min(
					2.f,
					(card_size.x - 26.f) /
					(units.size() * 6.f - 1.f)
				);

				drawMenuLabel(
					units,
					center + vec2(0.f, 96.f),
					ui_projection,
					units_pixels,
					text_color
				);
			}
		}

		drawMenuLabel(
			"CLICK ONE CARD",
			{
				menu_center.x,
				menu_center.y + (tutorial_stat_menu ? 302.f : 230.f)
			},
			ui_projection,
			tutorial_stat_menu ? 2.5f : 1.6f,
			text_color
		);

		if (tutorial_stat_menu) {
			drawMenuLabel(
				"NORMAL GAME: UP TO 3 RANDOM STATS",
				{ menu_center.x, menu_center.y + 335.f },
				ui_projection, 2.5f,
				{ 1.f, 0.85f, 0.55f }
			);
		}
	}

	// Reuse the illustrated button for pause, restart, and victory dialogs.
	// The pale writing area sits below the blue browser-style header.
	const auto draw_dialog_button = [&](int index, const char* label,
		const char* shortcut) {
			const vec2 center = dialog_ui::buttonCenter(index);
			// Keep button labels readable in both visual themes.
			const vec3 ink = visual_theme::buttonInk();

			drawUISprite(TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				center, dialog_ui::buttonSpriteSize(), ui_projection);

			drawMenuLabel(label,
				center + vec2(0.f, shortcut ? -3.f : 7.f),
				ui_projection, 3.f, ink);

			if (shortcut) {
				drawMenuLabel(shortcut, center + vec2(0.f, 19.f),
					ui_projection, 1.6f, ink);
			}
		};

	// Draw the illustrated pause and restart confirmation menus.
	if (!registry.screenStates.components.empty() &&
		(registry.screenStates.components[0].active_menu == MenuState::RestartConfirm ||
			registry.screenStates.components[0].active_menu == MenuState::Pause)) {

		const bool is_pause =
			registry.screenStates.components[0].active_menu == MenuState::Pause;
		const vec2 center = dialog_ui::panelCenter();
		const vec3 ink = visual_theme::panelInk();

		// Dim the world behind the illustrated menu.
		glBlendColor(0.f, 0.f, 0.f, 0.7f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
		drawUIRectangle(center,
			{ (float)window_width_px, (float)window_height_px },
			{ 0.02f, 0.02f, 0.04f }, ui_projection);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		drawUISprite(TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
			center, dialog_ui::panelSize(), ui_projection);

		drawMenuLabel(is_pause ? "PAUSED" : "ARE YOU SURE?",
			center + vec2(0.f, -95.f), ui_projection, 4.f, ink);
		drawMenuLabel(is_pause ? "ESC TO RESUME" : "ALL PROGRESS LOST",
			center + vec2(0.f, -40.f), ui_projection, 2.5f, ink);

		if (is_pause) {
			// Pause has three buttons: Resume, Settings, and Main Menu now.
			static constexpr std::array<const char*, 3> labels = {
				"RESUME", "SETTINGS", "MAIN MENU"
			};

			double mouse_x = -1.0;
			double mouse_y = -1.0;
			get_game_cursor_pos(window, &mouse_x, &mouse_y);

			for (int i = 0; i < 3; ++i) {
				const vec2 button_center = pause_ui::buttonCenter(i);
				const bool hovered =
					pause_ui::containsButton(i, mouse_x, mouse_y);

				// Brighten the illustrated blue button on hover.
				const vec3 tint = hovered
					? vec3(1.12f, 1.10f, 0.95f)
					: vec3(1.f);

				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					button_center,
					pause_ui::spriteSize(),
					ui_projection,
					tint
				);

				// Use the correct text colour and alignment for each button style.
				drawMenuLabel(
					labels[i],
					button_center + vec2(
						0.f, visual_theme::isFoodPlanet() ? 5.f : 0.f
					),
					ui_projection,
					i == 2 ? 1.9f : 2.2f,
					visual_theme::buttonInk()
				);
			}
		}
		else {
			// Restart confirmation keeps its original two-button layout.
			draw_dialog_button(0, "CANCEL", "ESC");
			draw_dialog_button(1, "RESTART", "ENTER");
		}
	}

	// Draw the selected theme without changing the menu's actions.
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu == MenuState::StartMenu) {

		const vec2 center = start_menu_ui::panelCenter();

		if (visual_theme::isFoodPlanet()) {

			// Keep the illustrated menu exactly as before.
			drawUISprite(
				TEXTURE_ASSET_ID::UI_START_MENU,
				center,
				start_menu_ui::panelSize(),
				ui_projection
			);

			const vec3 ink = visual_theme::buttonInk();

			drawMenuLabel(
				"START",
				start_menu_ui::labelCenter(0),
				ui_projection, 3.5f, ink
			);

			drawMenuLabel(
				"SETTINGS",
				start_menu_ui::labelCenter(1),
				ui_projection, 3.f, ink
			);

			drawMenuLabel(
				"QUIT",
				start_menu_ui::labelCenter(2),
				ui_projection, 3.5f, ink
			);

			// Display the version using the existing Food Planet HUD artwork.
			const vec2 version_center = {
				115.f,
				window_height_px - 34.f
			};

			drawUISprite(
				TEXTURE_ASSET_ID::UI_HUD_PANEL,
				version_center,
				{ 185.f, 34.f },
				ui_projection
			);

			drawMenuLabel(
				"VERSION 1.0.0",
				version_center,
				ui_projection,
				1.6f,
				visual_theme::panelInk()
			);
		}
		else {

			// Restore the original M4 panel and three coloured buttons.
			// Use an opaque background until the Classic world art is restored.
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			drawUIRectangle(
				center,
				start_menu_ui::panelSize(),
				{ 0.02f, 0.03f, 0.06f },
				ui_projection
			);

			drawUIRectangle(
				center,
				{ 500.f, 500.f },
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);

			// Original Robot Planet title.
			drawMenuLabel(
				"ROBOT PLANET",
				center + vec2(0.f, -155.f),
				ui_projection
			);

			const std::array<const char*, 3> labels = {
				"START GAME", "SETTINGS", "QUIT"
			};

			const std::array<vec3, 3> colors = {
				vec3(0.25f, 0.55f, 0.40f),
				vec3(0.28f, 0.30f, 0.35f),
				vec3(0.60f, 0.30f, 0.30f)
			};

			for (int i = 0; i < 3; ++i) {
				const vec2 position =
					start_menu_ui::classicButtonCenter(i);

				drawUIRectangle(
					position,
					start_menu_ui::classicButtonSize(),
					colors[i],
					ui_projection
				);

				// Settings is fully functional in Classic mode too.
				drawMenuLabel(
					labels[i],
					position,
					ui_projection
				);
			}

			drawMenuLabel(
				"VERSION 1.0.0",
				center + vec2(0.f, 220.f),
				ui_projection, 2.f
			);
		}

		// Hidden theme switch: burger enters Food Planet, robot returns.
		double mouse_x, mouse_y;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		const bool hovered =
			start_menu_ui::containsThemeIcon(mouse_x, mouse_y);

		const bool food_theme = visual_theme::isFoodPlanet();

		// Reveal the Easter egg when the cursor enters its hover area.
		const vec2 icon_position = hovered
			? start_menu_ui::themeIconCenter()
			: start_menu_ui::themeIconHiddenCenter();

		// Position the hint above and to the left of the theme icon.
		const vec2 hint_center =
			start_menu_ui::themeIconCenter() -
			vec2(138.f, 55.f);

		const vec2 hint_size = { 108.f, 32.f };

		const vec3 hint_ink = food_theme
			? visual_theme::panelInk()
			: vec3(0.95f, 0.95f, 1.f);

		// Match the hint background to the active theme.
		if (food_theme) {

			drawUISprite(
				TEXTURE_ASSET_ID::UI_HUD_PANEL,
				hint_center,
				hint_size,
				ui_projection
			);
		}
		else {

			drawUIRectangle(
				hint_center,
				hint_size,
				{ 0.32f, 0.42f, 0.52f },
				ui_projection
			);

			drawUIRectangle(
				hint_center,
				hint_size - vec2(4.f),
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);
		}

		drawMenuLabel(
			"TRY ME",
			hint_center,
			ui_projection,
			2.f,
			hint_ink
		);

		// Draw an arrow pointing toward the visible character sprite.
		const vec2 arrow_start =
			hint_center + vec2(60.f, 12.f);

		const vec2 arrow_tip =
			icon_position + vec2(
				-30.f,
				hovered ? 0.f : -18.f
			);

		const vec2 arrow_delta =
			arrow_tip - arrow_start;

		const float arrow_length =
			glm::length(arrow_delta);

		const vec3 arrow_color = food_theme
			? vec3(1.f, 0.94f, 0.72f)
			: vec3(0.75f, 0.85f, 1.f);

		if (arrow_length > 0.001f) {

			const float arrow_angle =
				std::atan2(arrow_delta.y, arrow_delta.x);

			const vec2 direction =
				arrow_delta / arrow_length;

			const vec2 perpendicular = {
				-direction.y,
				direction.x
			};

			// Arrow shaft.
			drawUIRectangle(
				(arrow_start + arrow_tip) / 2.f,
				{ arrow_length, 3.f },
				arrow_color,
				ui_projection,
				arrow_angle
			);

			// Two short lines form the arrowhead.
			for (float side : { -1.f, 1.f }) {

				const vec2 end =
					arrow_tip -
					direction * 12.f +
					perpendicular * (7.f * side);

				const vec2 delta = arrow_tip - end;

				drawUIRectangle(
					(end + arrow_tip) / 2.f,
					{ glm::length(delta), 3.f },
					arrow_color,
					ui_projection,
					std::atan2(delta.y, delta.x)
				);
			}
		}

		// Draw the theme icon above the hint and arrow.
		drawUISprite(
			food_theme
			? TEXTURE_ASSET_ID::PLAYER
			: TEXTURE_ASSET_ID::ENEMY_BASIC,
			icon_position,
			start_menu_ui::themeIconSize(),
			ui_projection,
			hovered ? vec3(1.20f) : vec3(1.f)
		);
	}

	// Settings is available from the Main Menu and Pause.
	// The saved preferences and the selected Settings page are shared.
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu == MenuState::Settings) {

		GameSettings& options = game_settings();

		const vec2 center = settings_ui::center();
		const vec3 ink = visual_theme::buttonInk();
		const vec3 heading_ink = visual_theme::panelInk();

		double mouse_x = -1.0;
		double mouse_y = -1.0;
		get_game_cursor_pos(window, &mouse_x, &mouse_y);

		// Match the main-menu background to the active theme.
		// Pause settings still leave the frozen game visible underneath.
		if (!options.opened_from_pause) {
			if (visual_theme::isFoodPlanet()) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_START_MENU,
					start_menu_ui::panelCenter(),
					start_menu_ui::panelSize(),
					ui_projection
				);
			}
			else {
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

				drawUIRectangle(
					start_menu_ui::panelCenter(),
					start_menu_ui::panelSize(),
					{ 0.02f, 0.03f, 0.06f },
					ui_projection
				);
			}
		}

		// Darken the background before drawing the settings board.
		glBlendColor(0.f, 0.f, 0.f, 0.70f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			center,
			{ (float)window_width_px, (float)window_height_px },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// Enlarge the existing wooden dialog artwork for the settings board.
		drawUISprite(
			TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
			center,
			{ 1100.f, 505.f },
			ui_projection
		);

		// Shared illustrated button with hover and rebinding highlights.
		const auto draw_settings_button = [&](vec2 position, vec2 size,
			const std::string& label, float font_size,
			bool hovered, bool capturing = false) {

				const vec3 tint = capturing
					? vec3(1.18f, 1.10f, 0.72f)
					: hovered
					? vec3(1.12f, 1.10f, 0.95f)
					: vec3(1.f);

				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					position,
					size,
					ui_projection,
					tint
				);

				drawMenuLabel(
					label,
					position + vec2(0.f, 5.f),
					ui_projection,
					font_size,
					ink
				);
			};

		// SETTINGS HOME
		if (options.page == SettingsPage::Home) {

			drawMenuLabel(
				"SETTINGS",
				center + vec2(0.f, -155.f),
				ui_projection, 4.f, heading_ink
			);

			const std::array<std::string, 3> labels = {
				"DISPLAY",
				"CONTROLS",
				options.opened_from_pause ? "BACK TO PAUSE" : "BACK TO MENU"
			};

			for (int i = 0; i < 3; ++i) {
				draw_settings_button(
					settings_ui::homeCenter(i),
					dialog_ui::buttonSpriteSize(),
					labels[i],
					i == 2 ? 2.1f : 3.f,
					settings_ui::homeClick(i, mouse_x, mouse_y)
				);
			}
		}

		// DISPLAY SETTINGS
		else if (options.page == SettingsPage::Display) {

			drawMenuLabel(
				"DISPLAY",
				center + vec2(0.f, -165.f),
				ui_projection, 4.f, heading_ink
			);

			const std::array<std::string, 4> names = {
				"FULLSCREEN",
				"VSYNC",
				"FPS LIMIT",
				"SHOW FPS"
			};

			// Read the actual current renderer state.
			const std::array<std::string, 4> values = {
				isFullscreen() ? "ON" : "OFF",
				isVsyncEnabled() ? "ON" : "OFF",
				options.fpsLimitName(),
				isFPSVisible() ? "ON" : "OFF"
			};

			for (int i = 0; i < 4; ++i) {
				const vec2 row = settings_ui::rowCenter(i);

				drawMenuLabel(
					names[i],
					row - vec2(180.f, 0.f),
					ui_projection, 2.4f, heading_ink
				);

				draw_settings_button(
					settings_ui::valueCenter(i),
					{ 198.f, 45.f },
					values[i],
					values[i] == "UNLIMITED" ? 1.8f : 2.5f,
					settings_ui::valueClick(i, mouse_x, mouse_y)
				);
			}

			drawMenuLabel(
				"F FPS   F11 FULLSCREEN   V VSYNC",
				center + vec2(0.f, 130.f),
				ui_projection, 1.4f, heading_ink
			);

			// Display the measured FPS for verifications.
			drawMenuLabel(
				"LIVE FPS: " + std::to_string(current_fps),
				center + vec2(-235.f, 172.f),
				ui_projection,
				1.8f,
				heading_ink
			);

			draw_settings_button(
				settings_ui::backCenter(),
				{ 180.f, 50.f },
				"BACK",
				2.4f,
				settings_ui::backClick(mouse_x, mouse_y)
			);
		}

		// CUSTOM KEY BINDINGS!
		else if (options.page == SettingsPage::Controls) {

			const std::string heading =
				"CONTROLS " +
				std::to_string(options.control_page + 1) + "/2";

			drawMenuLabel(
				heading,
				center + vec2(0.f, -165.f),
				ui_projection, 3.4f, heading_ink
			);

			drawMenuLabel(
				"CLICK A KEY TO REBIND",
				center + vec2(0.f, -130.f),
				ui_projection, 1.5f, heading_ink
			);

			for (int i = 0; i < 4; ++i) {
				const std::size_t index =
					static_cast<std::size_t>(options.control_page * 4 + i);

				if (index >= GameSettings::action_count)
					break;

				const vec2 row = settings_ui::rowCenter(i);

				drawMenuLabel(
					GameSettings::actionName(index),
					row - vec2(180.f, 0.f),
					ui_projection, 2.4f, heading_ink
				);

				const bool capturing =
					options.awaiting_key == (int)index;

				const std::string key_label = capturing
					? "PRESS KEY"
					: GameSettings::keyName(options.keys[index]);

				draw_settings_button(
					settings_ui::valueCenter(i),
					{ 198.f, 45.f },
					key_label,
					2.3f,
					settings_ui::valueClick(i, mouse_x, mouse_y),
					capturing
				);
			}

			// Show binding conflicts in red and successful changes in green.
			if (!options.message.empty()) {
				const bool error =
					options.message == "KEY IN USE" ||
					options.message == "KEY RESERVED";

				const bool success =
					options.message == "SAVED" ||
					options.message == "DEFAULTS RESTORED";

				// Keep binding feedback readable against either menu background.
				const vec3 message_color = error
					? visual_theme::warningInk()
					: success
					? visual_theme::successInk()
					: heading_ink;

				drawMenuLabel(
					options.message,
					center + vec2(0.f, 110.f),
					ui_projection, 1.6f, message_color
				);
			}

			const std::array<std::string, 4> footer = {
				"PAGE 1", "PAGE 2", "RESET", "BACK"
			};

			for (int i = 0; i < 4; ++i) {
				draw_settings_button(
					settings_ui::footerCenter(i),
					{ 155.f, 46.f },
					footer[i],
					1.9f,
					settings_ui::footerClick(i, mouse_x, mouse_y),
					i < 2 && options.control_page == i
				);
			}
		}
	}

	// Draw the preparation screen using the active visual theme.
	// Display the playable robot and explain ability progression.
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu ==
		MenuState::Preparation) {

		const vec2 center = {
			window_width_px / 2.f,
			window_height_px / 2.f
		};

		const vec3 text_color = {
			0.30f, 0.20f, 0.12f
		};

		// Dim the world behind the preparation menu.
		glBlendColor(0.f, 0.f, 0.f, 0.85f);

		glBlendFunc(
			GL_CONSTANT_ALPHA,
			GL_ONE_MINUS_CONSTANT_ALPHA
		);

		drawUIRectangle(
			center,
			{ float(window_width_px), float(window_height_px) },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// CLASSIC PREPARATION MENU
		if (!visual_theme::isFoodPlanet()) {

			const vec3 classic_ink = {
				0.95f, 0.95f, 1.f
			};

			const vec3 secondary_ink = {
				0.75f, 0.82f, 0.90f
			};

			const vec3 border_color = {
				0.32f, 0.42f, 0.52f
			};

			const vec3 card_color = {
				0.20f, 0.27f, 0.35f
			};

			// Draw the main metallic panel and its border.
			drawUIRectangle(
				center,
				{ 950.f, 590.f },
				border_color,
				ui_projection
			);

			drawUIRectangle(
				center,
				{ 944.f, 584.f },
				{ 0.12f, 0.16f, 0.22f },
				ui_projection
			);

			// Main heading.
			drawMenuLabel(
				"PREPARATION",
				center + vec2(0.f, -240.f),
				ui_projection,
				4.f,
				classic_ink
			);

			// Separate the robot and ability information into two cards.
			const vec2 robot_center =
				center + vec2(-220.f, -45.f);

			const vec2 ability_center =
				center + vec2(220.f, -45.f);

			const vec2 card_size = {
				390.f, 280.f
			};

			// Reuse the same metallic frame for both cards.
			for (const vec2& card_center :
				{ robot_center, ability_center }) {

				drawUIRectangle(
					card_center,
					card_size,
					border_color,
					ui_projection
				);

				drawUIRectangle(
					card_center,
					card_size - vec2(4.f),
					card_color,
					ui_projection
				);
			}

			// ROBOT CARD
			drawMenuLabel(
				"YOUR ROBOT",
				robot_center + vec2(0.f, -105.f),
				ui_projection,
				2.8f,
				classic_ink
			);

			// Fit the visible portrait instead of its transparent canvas.
			const auto portrait = preparation_ui::fitArtwork(
				{ 256.f, 256.f },
				{ 22.f, 61.f },
				{ 233.f, 194.f },
				robot_center + vec2(0.f, -10.f),
				{ 210.f, 135.f }
			);

			drawUISprite(
				TEXTURE_ASSET_ID::CLASSIC_PLAYER_AVATAR,
				portrait.position,
				portrait.size,
				ui_projection
			);

			// Show that the character is ready.
			drawMenuLabel(
				"READY",
				robot_center + vec2(0.f, 100.f),
				ui_projection,
				2.5f,
				{ 0.60f, 0.90f, 0.70f }
			);

			// ABILITY CARD
			drawMenuLabel(
				"YOUR ABILITY",
				ability_center + vec2(0.f, -105.f),
				ui_projection,
				2.8f,
				classic_ink
			);

			// Explain ability progression without selection placeholders.
			drawMenuLabel(
				"CLEAR A STRUCTURE",
				ability_center + vec2(0.f, -35.f),
				ui_projection,
				2.2f,
				secondary_ink
			);

			drawMenuLabel(
				"COLLECT ITS DROP",
				ability_center + vec2(0.f, 5.f),
				ui_projection,
				2.2f,
				secondary_ink
			);

			drawMenuLabel(
				"CHOOSE AN ABILITY",
				ability_center + vec2(0.f, 45.f),
				ui_projection,
				2.2f,
				secondary_ink
			);

			// Use the shared button bounds for rendering and input.
			double mouse_x, mouse_y;

			get_game_cursor_pos(
				window,
				&mouse_x,
				&mouse_y
			);

			const bool hovered =
				preparation_ui::containsBeginRun(
					mouse_x,
					mouse_y
				);

			const vec2 button_center =
				preparation_ui::beginRunCenter();

			const vec2 button_size =
				preparation_ui::beginRunSize();

			// Draw a subtle border around the Begin Run button.
			drawUIRectangle(
				button_center,
				button_size + vec2(4.f),
				{ 0.40f, 0.65f, 0.53f },
				ui_projection
			);

			drawUIRectangle(
				button_center,
				button_size,
				hovered
				? vec3(0.32f, 0.65f, 0.48f)
				: vec3(0.25f, 0.55f, 0.40f),
				ui_projection
			);

			drawMenuLabel(
				"BEGIN RUN",
				button_center,
				ui_projection,
				3.5f,
				classic_ink
			);

			drawMenuLabel(
				"ESC TO RETURN",
				center + vec2(0.f, 250.f),
				ui_projection,
				1.6f,
				secondary_ink
			);
		}

		// FOOD PLANET PREPARATION MENU
		else {

			// Keep the original illustrated preparation panels.
			drawUISprite(
				TEXTURE_ASSET_ID::UI_PANEL_WOOD,
				preparation_ui::panelCenter(),
				preparation_ui::panelSize(),
				ui_projection
			);

			drawUISprite(
				TEXTURE_ASSET_ID::UI_PANEL_BROWSER,
				preparation_ui::panelCenter(),
				preparation_ui::panelSize(),
				ui_projection
			);

			drawUISprite(
				TEXTURE_ASSET_ID::UI_BUTTON_GREEN,
				preparation_ui::panelCenter(),
				preparation_ui::panelSize(),
				ui_projection
			);

			// Keep the headings separated and centered.
			drawMenuLabel(
				"PREPARATION",
				preparation_ui::fromArtwork({ 820.f, 485.f }),
				ui_projection,
				3.2f,
				text_color
			);

			drawMenuLabel(
				"YOUR ROBOT",
				preparation_ui::fromArtwork({ 820.f, 600.f }),
				ui_projection,
				2.5f,
				text_color
			);

			// Draw the larger wooden character card.
			const auto card = preparation_ui::robotCard();

			drawUISprite(
				TEXTURE_ASSET_ID::UI_ROBOT_CARD,
				card.position,
				card.size,
				ui_projection
			);

			// Display the original full-body character portrait.
			const auto portrait =
				preparation_ui::robotPortrait();

			drawUISprite(
				TEXTURE_ASSET_ID::PLAYER_AVATAR,
				portrait.position,
				portrait.size,
				ui_projection
			);

			drawMenuLabel(
				"READY",
				preparation_ui::robotLabelCenter(),
				ui_projection,
				2.5f,
				{ 0.30f, 0.43f, 0.19f }
			);

			// Explain how the first ability is earned.
			drawMenuLabel(
				"YOUR ABILITY",
				preparation_ui::fromArtwork({ 1584.f, 835.f }),
				ui_projection,
				3.2f,
				text_color
			);

			drawMenuLabel(
				"CLEAR A STRUCTURE",
				preparation_ui::fromArtwork({ 1584.f, 930.f }),
				ui_projection,
				2.f,
				text_color
			);

			drawMenuLabel(
				"COLLECT ITS DROP",
				preparation_ui::fromArtwork({ 1584.f, 1000.f }),
				ui_projection,
				2.f,
				text_color
			);

			drawMenuLabel(
				"CHOOSE AN ABILITY",
				preparation_ui::fromArtwork({ 1584.f, 1070.f }),
				ui_projection,
				2.f,
				text_color
			);

			// Preserve the existing illustrated button and click area.
			drawMenuLabel(
				"BEGIN RUN",
				preparation_ui::beginRunCenter(),
				ui_projection,
				3.2f,
				text_color
			);

			drawMenuLabel(
				"ESC TO RETURN",
				preparation_ui::fromArtwork({ 1260.f, 1515.f }),
				ui_projection,
				1.4f,
				text_color
			);
		}
	}

	// Shared theme and layout for all ability menus.
	const bool ability_food_theme = visual_theme::isFoodPlanet();

	const vec2 ability_center = ability_ui::center();
	const vec3 ability_ink = visual_theme::panelInk();
	const vec3 ability_light_ink = { 0.96f, 0.89f, 0.76f };

	double ability_mouse_x = -1.0;
	double ability_mouse_y = -1.0;
	get_game_cursor_pos(window, &ability_mouse_x, &ability_mouse_y);

	// Keep tutorial previews and normal reward descriptions synchronized.
	struct BaseAbilityUIInfo {
		const char* title;
		std::array<const char*, 7> lines;
	};

	const auto getBaseAbilityInfo = [](AbilityChoice choice)
		-> BaseAbilityUIInfo {

		switch (choice) {
		case AbilityChoice::Shield:
			return { "SHIELD",{
				"GAIN 15 SHIELD PER CAST",
				"PLUS 5% OF BONUS MAX HP",
				"CAP: 30 + 10% OF BONUS MAX HP",
				"SHIELD ABSORBS DAMAGE",
				"10 SEC COOLDOWN"
			} };

		case AbilityChoice::Rage:
			return { "RAGE",{
				"1.5X MOVE SPEED",
				"1.5X FIRE RATE",
				"1.5X BULLET SPEED",
				"STARTS WITH 5 SEC",
				"EACH KILL ADDS 0.5 SEC",
				"10 SEC TOTAL DURATION CAP",
				"20 SEC COOLDOWN"
			} };

		case AbilityChoice::BigBullet:
			return { "BIG BULLET",{
				"2X PIERCE",
				"3X BULLET SIZE / 2X DAMAGE",
				"0.8X BULLET SPEED",
				"BIG BULLET KILLS REFUND",
				"0.5 SEC OF COOLDOWN",
				"5 SEC COOLDOWN"
			} };

		case AbilityChoice::Shockwave:
			return { "SHOCKWAVE",{
				"EXPANDING SHOCKWAVE",
				"50% MAX HP UP TO 50 DAMAGE",
				"12 MINIMUM DAMAGE",
				"PUSHES ENEMIES OUTWARD",
				"STRONGER NEAR THE CENTER",
				"+7.5% RADIUS AND PUSH PER LEVEL",
				"10 SEC COOLDOWN"
			} };

		case AbilityChoice::FireZone:
			return { "FIRE ZONE",{
				"CAST AT YOUR CURSOR",
				"160 BASE RADIUS",
				"+2% RADIUS PER LEVEL",
				"2X BULLET DAMAGE ON CAST",
				"10 SEC COOLDOWN"
			} };

		default:
			return { "CHOOSE AN ABILITY",{} };
		}
		};

	// Darken the game without changing its simulation or menu state.
	const auto drawAbilityBackdrop = [&]() {
		glBlendColor(0.f, 0.f, 0.f, 0.85f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			ability_center,
			{ float(window_width_px), float(window_height_px) },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		};

	// Fit long descriptions within the pale writing areas.
	const auto drawAbilityText = [&](const std::string& text,
		vec2 position, float max_pixels, float max_width, vec3 color) {

			if (text.empty())
				return;

			const float pixels = std::min(
				max_pixels,
				max_width / (text.size() * 6.f - 1.f)
			);

			drawMenuLabel(
				text, position, ui_projection, pixels, color
			);
		};

	// Shared blue button with hover, selected, and disabled states.
	const auto drawAbilityButton = [&](vec2 position, vec2 size,
		const std::string& label, bool hovered,
		bool selected = false, bool enabled = true) {

			const vec3 tint = !enabled
				? vec3(0.65f)
				: selected
				? vec3(1.15f, 1.08f, 0.72f)
				: hovered
				? vec3(1.12f, 1.10f, 0.95f)
				: vec3(1.f);

			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				position,
				ability_ui::buttonSpriteSize(size),
				ui_projection,
				tint
			);

			// Classic buttons have no illustrated header, so centre their labels.
			drawAbilityText(
				label,
				position + vec2(
					0.f,
					visual_theme::isFoodPlanet() ? size.y * 0.09f : 0.f
				),
				2.6f,
				size.x * 0.82f,
				visual_theme::buttonInk()
			);
		};

	// Shared reward card with optional theme-specific ability artwork.
	const auto drawRewardCard = [&](std::size_t index, std::size_t count,
		const std::string& title, const auto& lines,
		const std::string& button_label,
		TEXTURE_ASSET_ID icon = TEXTURE_ASSET_ID::TEXTURE_COUNT) {

			// Display the matching ability artwork in either theme.
			const bool show_icon =
				icon != TEXTURE_ASSET_ID::TEXTURE_COUNT;

			const vec2 card_center =
				ability_ui::rewardCenter(index, count);

			const bool hovered = ability_ui::rewardClick(
				index, count, ability_mouse_x, ability_mouse_y
			);

			// Fit the optimized wooden card texture.
			const auto artwork = preparation_ui::fitArtwork(
				{ 1276.f, 927.f },
				{ 268.f, 176.f },
				{ 960.f, 765.f },
				card_center,
				ability_ui::rewardCardSize()
			);

			// Draw a reward card using the active theme.
			if (visual_theme::isFoodPlanet()) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_ROBOT_CARD,
					artwork.position,
					artwork.size,
					ui_projection,
					hovered ? vec3(1.06f, 1.05f, 0.96f) : vec3(1.f)
				);
			}
			else {
				const vec2 card_size = ability_ui::rewardCardSize();

				// Classic metallic card frame.
				const vec3 border = hovered
					? vec3(0.55f, 0.80f, 0.92f)
					: vec3(0.30f, 0.43f, 0.55f);

				drawUIRectangle(
					card_center,
					card_size,
					border,
					ui_projection
				);

				drawUIRectangle(
					card_center,
					card_size - vec2(6.f),
					{ 0.12f, 0.17f, 0.24f },
					ui_projection
				);

				// Accent line separates the title from the description.
				drawUIRectangle(
					card_center + vec2(
						0.f, show_icon ? -105.f : -80.f
					),
					{ card_size.x - 36.f, 2.f },
					border,
					ui_projection
				);
			}

			// Adjust the card content layout for each visual theme.
			const float title_offset = show_icon
				? (ability_food_theme ? -100.f : -120.f)
				: -98.f;

			const float title_scale =
				ability_food_theme ? 2.5f : 2.8f;

			const float text_width =
				ability_food_theme ? 250.f : 290.f;

			// Draw the ability name inside the card.
			drawAbilityText(
				title,
				card_center + vec2(0.f, title_offset),
				title_scale,
				text_width,
				ability_ink
			);

			// Display the ability icon using theme-specific dimensions.
			if (show_icon) {

				const float icon_size =
					ability_food_theme ? 64.f : 84.f;

				const float icon_offset =
					ability_food_theme ? -53.f : -55.f;

				drawUISprite(
					icon,
					card_center + vec2(0.f, icon_offset),
					{ icon_size, icon_size },
					ui_projection,
					hovered ? vec3(1.08f) : vec3(1.f)
				);
			}

			// Keep descriptions inside the visible card interior.
			float line_y = card_center.y +
				(show_icon
					? (ability_food_theme ? -6.f : 0.f)
					: -64.f);

			const float line_spacing = show_icon
				? (ability_food_theme ? 12.f : 13.f)
				: 16.f;

			const float description_scale =
				show_icon ? 1.6f : 1.9f;

			// Draw each description line using the shared text renderer.
			for (const char* line : lines) {

				if (line == nullptr)
					break;

				drawAbilityText(
					line,
					{ card_center.x, line_y },
					description_scale,
					text_width,
					ability_ink
				);

				line_y += line_spacing;
			}

			drawAbilityButton(
				ability_ui::rewardButtonCenter(index, count),
				ability_ui::rewardButtonSize(),
				button_label,
				hovered
			);
		};

	// STAGE 4: TUTORIAL ABILITY BROWSER
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu ==
		MenuState::TutorialAbilitySelection) {

		const ScreenState& screen =
			registry.screenStates.components[0];

		drawAbilityBackdrop();

		// Use the same illustrated wooden board as Settings.
		drawUISprite(
			TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
			ability_center,
			{ 1160.f, 1160.f * 472.f / 1028.f },
			ui_projection
		);

		drawAbilityText(
			"CHOOSE ABILITY",
			ability_center + vec2(0.f, -160.f),
			4.f, 600.f, ability_ink
		);

		drawAbilityText(
			"SELECT AN ABILITY TO VIEW ITS EFFECT",
			ability_center + vec2(0.f, -125.f),
			1.9f, 750.f, ability_ink
		);

		// All five abilities share the same button layout.
		for (std::size_t i = 0; i < ability_ui::base_choices.size(); ++i) {
			const AbilityChoice choice = ability_ui::base_choices[i];
			const auto info = getBaseAbilityInfo(choice);

			const vec2 position =
				ability_ui::tutorialChoiceCenter(i);

			const vec2 size =
				ability_ui::tutorialChoiceSize();

			const bool hovered = ability_ui::contains(
				position, size, ability_mouse_x, ability_mouse_y
			);

			drawAbilityButton(
				position, size, info.title, hovered,
				screen.preview_ability == choice
			);
		}

		const auto preview =
			getBaseAbilityInfo(screen.preview_ability);

		const bool can_equip =
			screen.preview_ability != AbilityChoice::None;

		if (can_equip) {

			// Display the selected ability's theme-specific artwork.
			const TEXTURE_ASSET_ID preview_icon =
				ability_ui::baseIcon(
					screen.preview_ability,
					ability_food_theme
				);

			const bool show_icon =
				preview_icon != TEXTURE_ASSET_ID::TEXTURE_COUNT;

			// Reserve space for the selected ability icon.
			if (show_icon) {
				drawUISprite(
					preview_icon,
					ability_center + vec2(-340.f, 42.f),
					{ 112.f, 112.f },
					ui_projection
				);
			}

			drawAbilityText(
				preview.title,
				ability_center + vec2(show_icon ? 40.f : 0.f, -18.f),
				3.f, 600.f, ability_ink
			);

			// Keep descriptions clear of the icon and the Equip button.
			for (std::size_t i = 0; i < preview.lines.size(); ++i) {
				if (preview.lines[i] == nullptr)
					break;

				const float x_offset = show_icon
					? (i < 4 ? -105.f : 195.f)
					: (i < 4 ? -190.f : 190.f);

				const float y_offset =
					12.f + float(i % 4) * 24.f;

				drawAbilityText(
					preview.lines[i],
					ability_center + vec2(x_offset, y_offset),
					2.f,
					show_icon ? 260.f : 350.f,
					ability_ink
				);
			}
		}

		const vec2 equip_center =
			ability_ui::tutorialEquipCenter();

		const vec2 equip_size =
			ability_ui::tutorialEquipSize();

		drawAbilityButton(
			equip_center,
			equip_size,
			"EQUIP",
			ability_ui::contains(
				equip_center, equip_size,
				ability_mouse_x, ability_mouse_y
			),
			false,
			can_equip
		);

		drawAbilityText(
			"ESC TO MAIN MENU",
			ability_center + vec2(-285.f, 150.f),
			1.7f, 250.f, ability_ink
		);
	}

	// BASE ABILITY REWARD: NORMAL GAME AND STAGE 6
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu ==
		MenuState::AbilitySelection) {

		const ScreenState& screen =
			registry.screenStates.components[0];

		drawAbilityBackdrop();

		if (screen.uses_tutorial_ability_choices()) {

			const bool trial = screen.is_tutorial_ability_trial();

			const float cx = window_width_px / 2.f;
			const float cy = window_height_px / 2.f;

			const vec3 menu_ink = ability_food_theme
				? visual_theme::panelInk()
				: vec3(1.f);

			// Food Planet uses separate header and footer panels
			// instead of one oversized wooden board.
			if (ability_food_theme) {

				drawUISprite(
					TEXTURE_ASSET_ID::UI_HUD_PANEL,
					{ cx, window_height_px - 68.f },
					{ 780.f, 64.f },
					ui_projection
				);

				drawUISprite(
					TEXTURE_ASSET_ID::UI_HUD_PANEL,
					{ cx, 836.f },
					{ 860.f, 76.f },
					ui_projection
				);
			}
			else {

				drawUIRectangle(
					{ cx, cy },
					{ 1500.f, 580.f },
					{ 0.12f, 0.16f, 0.22f },
					ui_projection
				);
			}

			// Draw the menu heading.
			drawMenuLabel(
				trial ? "ABILITY TRIAL" : "CHOOSE ABILITY",
				{ cx, ability_food_theme ? 82.f : cy - 250.f },
				ui_projection,
				3.5f,
				menu_ink
			);

			drawMenuLabel(
				"CHOOSE ONE ABILITY TO PRACTICE",
				{ cx, ability_food_theme ? 117.f : cy - 210.f },
				ui_projection,
				ability_food_theme ? 2.5f : 2.8f,
				menu_ink
			);

			static constexpr vec3 card_colors[] = {
				{ 0.20f, 0.38f, 0.34f },
				{ 0.40f, 0.25f, 0.22f },
				{ 0.22f, 0.30f, 0.46f },
				{ 0.36f, 0.27f, 0.46f },
				{ 0.48f, 0.28f, 0.19f }
			};

			const vec2 card_size =
				ability_ui::tutorialOfferSize(
					screen, ability_food_theme
				);

			// Draw all five available abilities.
			for (std::size_t i = 0;
				i < screen.ability_offer_count(); ++i) {

				const AbilityChoice choice =
					screen.ability_offer_at(i);

				const auto info = getBaseAbilityInfo(choice);

				const vec2 card_center =
					ability_ui::tutorialOfferCenter(
						screen, i, ability_food_theme
					);

				const bool hovered = ability_ui::contains(
					card_center,
					card_size,
					ability_mouse_x,
					ability_mouse_y
				);

				// Draw the card using the active theme.
				if (ability_food_theme) {

					drawUISprite(
						TEXTURE_ASSET_ID::UI_HUD_PANEL,
						card_center,
						card_size,
						ui_projection,
						hovered
						? vec3(1.12f, 1.08f, 0.94f)
						: vec3(1.f)
					);
				}
				else {

					drawUIRectangle(
						card_center,
						card_size,
						card_colors[i],
						ui_projection
					);
				}

				// Leave sufficient padding inside the illustrated card.
				const float text_width = ability_food_theme
					? card_size.x - 94.f
					: card_size.x - 24.f;

				// Keep the title inside the cream interior.
				drawAbilityText(
					info.title,
					card_center + vec2(
						0.f,
						ability_food_theme ? -100.f : -140.f
					),
					ability_food_theme ? 2.6f : 3.f,
					text_width,
					menu_ink
				);

				// Display the theme-specific ability artwork.
				const TEXTURE_ASSET_ID icon =
					ability_ui::baseIcon(
						choice,
						ability_food_theme
					);

				if (icon != TEXTURE_ASSET_ID::TEXTURE_COUNT) {

					const float icon_size =
						ability_food_theme ? 70.f : 80.f;

					drawUISprite(
						icon,
						card_center + vec2(
							0.f,
							ability_food_theme ? -52.f : -80.f
						),
						{ icon_size, icon_size },
						ui_projection
					);
				}

				// Keep descriptions clear of the icon and lower frame.
				float line_y = card_center.y +
					(ability_food_theme ? -3.f : -20.f);

				const float line_spacing =
					ability_food_theme ? 17.f : 22.f;

				const float description_scale =
					ability_food_theme ? 1.85f : 2.f;

				for (const char* line : info.lines) {

					if (line == nullptr)
						break;

					drawAbilityText(
						line,
						{ card_center.x, line_y },
						description_scale,
						text_width,
						menu_ink
					);

					line_y += line_spacing;
				}
			}

			// Explain ability progression inside the footer panel.
			drawMenuLabel(
				"NORMAL GAME: 3 RANDOM ABILITIES",
				{
					cx,
					ability_food_theme
						? window_height_px - 80.f
						: cy + 210.f
				},
				ui_projection,
				ability_food_theme ? 2.f : 3.f,
				menu_ink
			);

			drawMenuLabel(
				"STRUCTURE 2: ABILITY UPGRADE",
				{
					cx,
					ability_food_theme
						? window_height_px - 56.f
						: cy + 250.f
				},
				ui_projection,
				ability_food_theme ? 2.f : 3.f,
				menu_ink
			);
		}
		else {
			drawAbilityText(
				screen.choosing_starting_loadout
				? "CHOOSE STARTING ABILITY"
				: "CHOOSE ABILITY",
				ability_center + vec2(0.f, -255.f),
				4.f, 1000.f, ability_light_ink
			);

			drawAbilityText(
				"CHOOSE ONE OF THESE THREE",
				ability_center + vec2(0.f, -215.f),
				2.3f, 900.f, ability_light_ink
			);

			for (std::size_t i = 0;
				i < screen.ability_choices.size(); ++i) {

				const AbilityChoice choice =
					screen.ability_choices[i];

				if (choice == AbilityChoice::None)
					continue;

				const auto info = getBaseAbilityInfo(choice);

				drawRewardCard(
					i,
					screen.ability_choices.size(),
					info.title,
					info.lines,
					"CHOOSE",
					ability_ui::baseIcon(choice, ability_food_theme)
				);
			}

			drawAbilityText(
				"RIGHT CLICK TO USE YOUR ABILITY",
				ability_center + vec2(0.f, 260.f),
				2.f, 900.f, ability_light_ink
			);
		}
	}

	// ABILITY UPGRADE REWARD
	if (!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu ==
		MenuState::AbilityUpgradeSelection &&
		!registry.players.entities.empty()) {

		const Entity player =
			registry.players.entities.front();

		AbilitySystem ability_system;
		const auto choices =
			ability_system.get_available_upgrades(player);

		drawAbilityBackdrop();

		drawAbilityText(
			"ABILITY UPGRADE",
			ability_center + vec2(0.f, -255.f),
			4.f, 1000.f, ability_light_ink
		);

		drawAbilityText(
			"CHOOSE ONE UPGRADE FOR THIS RUN",
			ability_center + vec2(0.f, -215.f),
			2.3f, 900.f, ability_light_ink
		);

		for (std::size_t i = 0; i < choices.size() && i < 3; ++i) {
			const AbilityUpgradeInfo info =
				get_ability_upgrade_info(choices[i]);

			// Use the corresponding Classic upgrade icon.
			drawRewardCard(
				i,
				choices.size(),
				info.title,
				info.lines,
				"UPGRADE",
				ability_ui::upgradeIcon(choices[i], ability_food_theme)
			);
		}

		drawAbilityText(
			"THIS CHOICE IS FINAL",
			ability_center + vec2(0.f, 260.f),
			2.f, 900.f, ability_light_ink
		);
	}

	// Display the final result and score after victory or defeat.
	// Both themes share the same dialog layout and button hitboxes.
	if (!registry.screenStates.components.empty() &&
		(registry.screenStates.components[0].active_menu == MenuState::GameEnded ||
			registry.screenStates.components[0].active_menu == MenuState::GameOver)) {

		const bool defeated =
			registry.screenStates.components[0].active_menu ==
			MenuState::GameOver;

		const vec2 center = dialog_ui::panelCenter();
		const vec3 ink = visual_theme::panelInk();

		// Dim the completed run behind the result screen.
		glBlendColor(0.f, 0.f, 0.f, 0.8f);
		glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

		drawUIRectangle(
			center,
			{ float(window_width_px), float(window_height_px) },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// Draw the dialog using the active visual theme.
		drawUISprite(
			TEXTURE_ASSET_ID::UI_DIALOG_PANEL,
			center,
			dialog_ui::panelSize(),
			ui_projection
		);

		const vec3 title_color = defeated
			? visual_theme::warningInk()
			: visual_theme::successInk();

		drawMenuLabel(
			defeated ? "GAME OVER" : "VICTORY",
			center + vec2(0.f, -115.f),
			ui_projection, 4.f, title_color
		);

		drawMenuLabel(
			defeated
			? "YOUR ROBOT WAS DEFEATED"
			: "YOU DEFEATED THE BOSS",
			center + vec2(0.f, -70.f),
			ui_projection, 2.3f, ink
		);

		// Preserve and display the completed run's score.
		drawMenuLabel(
			"FINAL SCORE: " + std::to_string(current_score),
			center + vec2(0.f, -25.f),
			ui_projection, 3.f, ink
		);

		// Defeat offers another run or a return to the main menu.
		if (defeated) {
			draw_dialog_button(0, "TRY AGAIN", "ENTER");
			draw_dialog_button(1, "MAIN MENU", "ESC");
		}
		else {
			draw_dialog_button(0, "RESTART", nullptr);
			draw_dialog_button(1, "QUIT GAME", nullptr);
		}
	}

	const ScreenState& map_screen =
		registry.screenStates.components[0];

	// Darken gameplay before drawing the map
	if (map_screen.active_menu == MenuState::Map ||
		map_screen.active_menu == MenuState::TutorialMapIntro) {

		glBlendColor(0.f, 0.f, 0.f, 0.8f);
		glBlendFunc(
			GL_CONSTANT_ALPHA,
			GL_ONE_MINUS_CONSTANT_ALPHA
		);

		drawUIRectangle(
			{ window_width_px / 2.f, window_height_px / 2.f },
			{ float(window_width_px), float(window_height_px) },
			{ 0.02f, 0.03f, 0.06f },
			ui_projection
		);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}

	// Draw the full map above the darkened gameplay
	if (map_screen.active_menu == MenuState::Map) {
		drawMap(ui_projection);
	}

	// Draw the minimap above the darkened gameplay
	else if (
		(map_screen.active_menu == MenuState::None &&
			map_screen.tutorial_stage == TutorialStage::Inactive) ||
		map_screen.active_menu == MenuState::TutorialMapIntro
		) {
		drawMap(ui_projection, true);
	}

	// Draw tutorial UI
	drawTutorialUI(ui_projection);

	// Draw the shared tutorial skip button using the active theme.
	if (TutorialSystem::canSkip(
		registry.screenStates.components[0])) {

		const vec2 center =
			TutorialSystem::skipButtonCenter();

		const vec2 size =
			TutorialSystem::skipButtonSize();

		if (visual_theme::isFoodPlanet()) {

			drawUISprite(
				TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
				center,
				size,
				ui_projection
			);

			drawMenuLabel(
				"SKIP (SPACE)",
				center + vec2(0.f, 3.f),
				ui_projection,
				2.f,
				visual_theme::buttonInk()
			);
		}
		else {

			// Preserve the original Classic skip button.
			drawUIRectangle(
				center,
				size,
				{ 1.f, 0.85f, 0.25f },
				ui_projection
			);

			drawUIRectangle(
				center,
				size - vec2(4.f),
				{ 0.48f, 0.29f, 0.65f },
				ui_projection
			);

			drawMenuLabel(
				"SKIP (SPACE)",
				center,
				ui_projection,
				2.5f
			);
		}
	}

	const ScreenState& resume_screen =
		registry.screenStates.components[0];

	if (resume_screen.active_menu == MenuState::ResumeCountdown) {
		const vec2 center = dialog_ui::panelCenter();
		const vec3 ink = visual_theme::panelInk();

		// The short blue window has 512 x 302 pixels of visible artwork.
		drawUISprite(TEXTURE_ASSET_ID::UI_COUNTDOWN_PANEL,
			center, vec2(516.f, 306.f) * (340.f / 512.f), ui_projection);

		drawMenuLabel("RESUMING IN", center + vec2(0.f, -25.f),
			ui_projection, 3.f, ink);

		// Keep the existing countdown timing; only its presentation changes.
		const int seconds =
			(int)std::ceil(resume_screen.resume_countdown_ms / 1000.f);
		drawMenuLabel(std::to_string(seconds), center + vec2(0.f, 25.f),
			ui_projection, 8.f, ink);
	}

	if (show_fps_counter &&
		!registry.screenStates.components.empty() &&
		registry.screenStates.components[0].active_menu != MenuState::StartMenu &&
		registry.screenStates.components[0].active_menu != MenuState::Settings) {
		if (food_hud) {
			// Preserve the illustrated Food Planet FPS counter.
			const vec2 center = { window_width_px - 75.f, 55.f };
			const vec3 ink = { 0.06f, 0.08f, 0.12f };

			drawUISprite(
				TEXTURE_ASSET_ID::UI_FPS_PANEL,
				center,
				vec2(260.f, 173.f) * (130.f / 256.f),
				ui_projection
			);

			drawMenuLabel(
				"FPS",
				center + vec2(0.f, -20.f),
				ui_projection, 2.f, ink
			);

			const std::string fps_text = std::to_string(current_fps);

			const float pixel_size = std::min(
				3.5f, 100.f / (fps_text.size() * 6.f - 1.f)
			);

			drawMenuLabel(
				fps_text,
				center + vec2(0.f, 14.f),
				ui_projection, pixel_size, ink
			);
		}
		else {
			// Restore the original M4 seven-segment FPS counter.
			const vec2 center = {
				window_width_px - 75.f,
				42.f
			};

			drawClassicHUDPanel(
				center,
				{ 130.f, 70.f },
				0.55f
			);

			drawMenuLabel(
				"FPS",
				center + vec2(0.f, -18.f),
				ui_projection, 2.f
			);

			drawSevenSegmentText(
				std::to_string(current_fps),
				center + vec2(0.f, -2.f),
				1.2f,
				ui_projection
			);
		}
	}

	// Truely render to the screen
	drawToScreen();

	// Present the completed frame.
	glfwSwapBuffers(window);

	// Check for rendering errors once per frame.
	gl_has_errors();
}

void RenderSystem::drawUICircle(vec2 position, float diameter, vec3 color, const mat3& projection)
{
	const GLuint program = effects[(GLuint)EFFECT_ASSET_ID::COLOURED];

	// Reuse cached locations for the coloured shader.
	const ShaderLocations& loc =
		shader_locations[(GLuint)EFFECT_ASSET_ID::COLOURED];

	glUseProgram(program);
	glBindBuffer(GL_ARRAY_BUFFER, vertex_buffers[(GLuint)GEOMETRY_BUFFER_ID::CIRCLE]);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffers[(GLuint)GEOMETRY_BUFFER_ID::CIRCLE]);
	const GLint position_loc = loc.in_position;
	glEnableVertexAttribArray(position_loc);
	glVertexAttribPointer(position_loc, 3, GL_FLOAT, GL_FALSE, sizeof(ColoredVertex), nullptr);

	Transform transform;
	transform.translate(position);
	transform.scale(vec2(diameter));
	glUniformMatrix3fv(loc.transform, 1, GL_FALSE, (float*)&transform.mat);
	glUniformMatrix3fv(loc.projection, 1, GL_FALSE, (float*)&projection);
	glUniform3fv(loc.color, 1, (float*)&color);
	// Draw using the cached circle index count.
	glDrawElements(
		GL_TRIANGLES,
		geometry_index_counts[(uint)GEOMETRY_BUFFER_ID::CIRCLE],
		GL_UNSIGNED_SHORT,
		nullptr);
	debug_gl_check();
}

void RenderSystem::drawMap(const mat3& projection, bool minimap)
{
	using namespace map_generation;
	const bool tutorial_map =
		registry.screenStates.components[0].tutorial_stage ==
		TutorialStage::MapPractice;

	// Map rendering shares the same layout and discovery logic.
	const bool food_theme = visual_theme::isFoodPlanet();

	const vec3 visited_color = food_theme
		? vec3(0.85f, 0.74f, 0.45f)
		: vec3(0.65f, 0.57f, 0.40f);

	const vec3 unexplored_color = food_theme
		? vec3(0.41f, 0.32f, 0.23f)
		: vec3(0.13f, 0.16f, 0.20f);

	const vec3 wall_color = food_theme
		? vec3(0.50f, 0.31f, 0.20f)
		: vec3(0.22f, 0.24f, 0.26f);

	if (!tutorial_map && !registry.players.entities.empty()) {
		const Entity player = registry.players.entities.front();

		if (registry.areaStates.has(player) &&
			registry.motions.has(player) &&
			registry.areaStates.get(player).current == AreaType::Overworld)
			map_player_position = registry.motions.get(player).position;
	}

	const vec2 display_position =
		tutorial_map ? map_size() / 2.f : map_player_position;

	const int player_column = std::clamp(
		(int)std::floor((display_position.x - tile_size) / cell_size),
		0, map_columns - 1
	);

	const int player_row = std::clamp(
		(int)std::floor((display_position.y - tile_size) / cell_size),
		0, map_rows - 1
	);
	const int first_column = minimap ? player_column - 1 : 0;
	const int first_row = minimap ? player_row - 1 : 0;
	const int columns = minimap ? 3 : map_columns;
	const int rows = minimap ? 3 : map_rows;
	const float cell_pixels = minimap ? 48.f : 56.f;
	const float tile_pixels = cell_pixels / cell_tiles;
	const vec2 center = minimap ? vec2(window_width_px - 110.f, window_height_px - 128.f) :
		vec2(window_width_px / 2.f, window_height_px / 2.f);
	const vec2 origin = center - vec2(columns, rows) * cell_pixels / 2.f -
		vec2(first_column, first_row) * cell_pixels;
	// Preserve the original map dimensions in both themes.
	const vec2 map_panel_size = minimap
		? vec2(184.f, 224.f)
		: vec2(850.f, 650.f);

	const vec3 map_background = food_theme
		? vec3(0.29f, 0.20f, 0.14f)
		: (minimap
			? vec3(0.12f, 0.16f, 0.22f)
			: vec3(0.07f, 0.09f, 0.12f));

	// Highlight the minimap during tutorial practice.
	if (minimap && tutorial_map) {
		drawUIRectangle(
			center,
			map_panel_size + vec2(8.f),
			{ 1.f, 0.85f, 0.25f },
			projection
		);

		drawUIRectangle(
			center,
			map_panel_size,
			map_background,
			projection
		);
	}
	else {
		glBlendColor(
			0.f, 0.f, 0.f,
			food_theme ? 0.85f : 0.5f
		);

		glBlendFunc(
			GL_CONSTANT_ALPHA,
			GL_ONE_MINUS_CONSTANT_ALPHA
		);

		if (food_theme) {
			drawUIRectangle(
				center,
				map_panel_size,
				{ 0.64f, 0.48f, 0.29f },
				projection
			);

			drawUIRectangle(
				center,
				map_panel_size - vec2(6.f),
				map_background,
				projection
			);
		}
		else {
			drawUIRectangle(
				center,
				map_panel_size,
				map_background,
				projection
			);
		}
	}

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	if (minimap) {

		const int layer = std::max(
			std::abs(player_row - map_rows / 2),
			std::abs(player_column - map_columns / 2)
		);

		drawMenuLabel(
			"LAYER " + std::to_string(layer + 1),
			{ center.x, center.y - 96.f },
			projection, 2.f
		);

		drawMenuLabel(
			tutorial_map ? "M FOR FULL MAP" :
			GameSettings::keyName(
				game_settings().key(ControlAction::Map)
			) + " FOR FULL MAP",
			{ center.x, center.y + 92.f },
			projection, 1.5f
		);
	}
	else {

		drawMenuLabel(
			tutorial_map ? "STAGE 2 - MAP PREVIEW" : "MAP",
			{ center.x, center.y - 300.f },
			projection, 3.f
		);

		if (tutorial_map) {
			drawMenuLabel(
				"READ THE MAP LEGEND",
				{ center.x, center.y - 270.f },
				projection, 2.f
			);
		}

		if (tutorial_map) {

			// Draw the map tutorial Continue button using the active theme.
			if (food_theme) {
				drawUISprite(
					TEXTURE_ASSET_ID::UI_DIALOG_BUTTON,
					{ center.x, center.y + 295.f },
					{ 360.f, 46.f },
					projection
				);

				drawMenuLabel(
					"LEFT CLICK TO CONTINUE",
					{ center.x, center.y + 298.f },
					projection,
					2.f,
					visual_theme::buttonInk()
				);
			}
			else {
				drawUIRectangle(
					{ center.x, center.y + 295.f },
					{ 360.f, 46.f },
					{ 0.70f, 0.42f, 0.30f },
					projection
				);

				drawMenuLabel(
					"LEFT CLICK TO CONTINUE",
					{ center.x, center.y + 295.f },
					projection, 2.f
				);
			}
		}
		else {
			drawMenuLabel(
				GameSettings::keyName(
					game_settings().key(ControlAction::Map)
				) + " OR ESC TO CLOSE",
				{ center.x, center.y + 310.f },
				projection, 2.f
			);
		}
	}
	const AreaType areas[] = { AreaType::Structure1, AreaType::Structure2, AreaType::Structure3 };
	bool unlocked[3] = {};
	bool completed[3] = {};
	if (!registry.players.entities.empty()) {
		const Entity player = registry.players.entities.front();
		if (registry.areaStates.has(player)) {
			for (int i = 0; i < 3; i++)
				unlocked[i] = registry.areaStates.get(player).current == areas[i];
		}
	}
	for (const Teleporter& teleporter : registry.teleporters.components) {
		for (int i = 0; i < 3; i++) {
			if (teleporter.destination_area == areas[i] && teleporter.enabled)
				unlocked[i] = true;
			if (teleporter.source_area == areas[i] && teleporter.enabled)
				completed[i] = true;
		}
	}

	// Show the initial structure states in the tutorial preview
	if (tutorial_map) {
		unlocked[0] = true;
		unlocked[1] = unlocked[2] = false;
		completed[0] = completed[1] = completed[2] = false;
	}

	for (int row = first_row; row < first_row + rows; row++) {
		for (int column = first_column; column < first_column + columns; column++) {
			if (row < 0 || row >= map_rows || column < 0 || column >= map_columns)
				continue;
			const MapCell& cell = map_cells[row * map_columns + column];
			// Reveal example cells and landmarks for map practice
			const bool visited = tutorial_map
				? (std::abs(row - map_rows / 2) <= 3 &&
					std::abs(column - map_columns / 2) <= 3) ||
				cell.structure >= 0 ||
				cell.weapon_temple ||
				cell.upgrade_temple_orb.has_value()
				: cell.visited;
			const vec2 top_left = origin + vec2(column, row) * cell_pixels;
			const vec2 cell_center = top_left + vec2(cell_pixels / 2.f);
			drawUIRectangle(
				cell_center,
				vec2(cell_pixels - 1.f),
				visited ? visited_color : unexplored_color,
				projection
			);

			if (!visited)
				continue;

			// Merge adjacent wall tiles into strips for the map preview.
			for (int y = 0; y < cell_tiles; y++) {
				for (int x = 0; x < cell_tiles; x++) {
					if (cell.tiles[y * cell_tiles + x] != '#')
						continue;
					const int first = x;
					while (x + 1 < cell_tiles && cell.tiles[y * cell_tiles + x + 1] == '#')
						x++;
					const float width = (x - first + 1) * tile_pixels;
					drawUIRectangle(
						top_left + vec2(
							first * tile_pixels + width / 2.f,
							(y + 0.5f) * tile_pixels
						),
						{ width, tile_pixels },
						wall_color,
						projection
					);
				}
			}
			if (cell.structure >= 0) {
				const int i = cell.structure;
				const vec3 color = completed[i] ? vec3(0.3f, 0.65f, 1.f) :
					unlocked[i] ? vec3(0.2f, 0.85f, 0.3f) : vec3(0.9f, 0.25f, 0.2f);
				drawUIRectangle(cell_center, vec2(24.f), color, projection);
				drawMenuLabel(std::to_string(i + 1), cell_center, projection, 2.f);
			}
			else if (cell.upgrade_temple_orb) {
				const bool available =
					tutorial_map ||
					registry.upgradeDrops.has(*cell.upgrade_temple_orb);
				const vec3 color = available ? vec3(0.2f, 0.85f, 0.3f) : vec3(0.9f, 0.25f, 0.2f);
				drawUIRectangle(cell_center, vec2(18.f), color, projection);
				drawMenuLabel("U", cell_center, projection, 2.f);
			}
			else if (cell.weapon_temple) {
				drawUIRectangle(cell_center, vec2(18.f), { 0.9f, 0.45f, 0.2f }, projection);
				drawMenuLabel("W", cell_center, projection, 2.f);
			}
		}
	}
	const vec2 player =
		origin + (display_position - vec2(tile_size)) /
		cell_size * cell_pixels;

	// Add contrast against Food Planet's brighter ground.
	if (food_theme) {
		drawUICircle(
			player, 13.f,
			{ 0.29f, 0.20f, 0.14f },
			projection
		);
	}

	drawUICircle(
		player, 9.f,
		{ 0.f, 1.f, 0.f },
		projection
	);
	if (!minimap) {
		const float left_x = center.x - 630.f;
		const float right_x = center.x + 630.f;

		// Match the map explanation panels to the active visual theme.
		const vec3 panel_color = food_theme
			? vec3(0.60f, 0.44f, 0.28f)
			: vec3(0.07f, 0.09f, 0.12f);

		const vec3 panel_ink = food_theme
			? visual_theme::panelInk()
			: vec3(1.f);

		const vec3 green = { 0.2f, 0.85f, 0.3f };
		const vec3 red = { 0.9f, 0.25f, 0.2f };
		const vec3 blue = { 0.3f, 0.65f, 1.f };
		const vec3 orange = { 0.9f, 0.45f, 0.2f };

		// Keep Food Planet panels inside the visible screen.
		const vec2 side_panel_size = food_theme
			? vec2(330.f, 650.f)
			: vec2(370.f, 650.f);

		// Draw both explanation panels.
		for (float x : { left_x, right_x }) {

			drawUIRectangle(
				{ x, center.y },
				side_panel_size,
				panel_color,
				projection
			);

			// Draw a cream interior inside the brown Food Planet frame.
			if (food_theme) {
				drawUIRectangle(
					{ x, center.y },
					side_panel_size - vec2(8.f),
					{ 0.96f, 0.92f, 0.82f },
					projection
				);
			}
		}

		// Draw readable text inside either panel style.
		auto label = [&](const std::string& text,
			float x, float y, float size = 2.f) {

				drawMenuLabel(
					text,
					{ x, center.y + y },
					projection,
					size,
					panel_ink
				);
			};

		// Draw a colored map symbol and its description
		auto legend_row = [&](float y, vec3 color,
			const std::string& symbol,
			const std::string& description,
			bool circle = false) {

				const vec2 position = {
					left_x - 145.f, center.y + y
				};

				if (circle) {
					drawUICircle(
						position, 18.f, color, projection
					);
				}
				else {
					drawUIRectangle(
						position, vec2(24.f), color, projection
					);
				}

				if (!symbol.empty()) {
					drawMenuLabel(
						symbol, position, projection, 2.f
					);
				}

				label(description, left_x + 20.f, y);
			};

		// Left panel: map legend
		label("MAP LEGEND", left_x, -280.f, 3.f);

		legend_row(-230.f, { 0.f, 1.f, 0.f },
			"", "PLAYER POSITION", true);

		// Match the legend colours to the actual map tiles.
		legend_row(-190.f, visited_color,
			"", "EXPLORED");

		legend_row(-150.f, unexplored_color,
			"", "UNEXPLORED");

		// Structures
		label("STRUCTURES 1/2/3", left_x, -98.f, 2.5f);

		legend_row(-58.f, green, "1", "OPEN");
		legend_row(-20.f, red, "2", "LOCKED");
		legend_row(18.f, blue, "1", "COMPLETE");

		// Upgrade temples
		label("UPGRADE TEMPLES", left_x, 70.f, 2.5f);

		legend_row(110.f, green, "U", "AVAILABLE");
		legend_row(148.f, red, "U", "COLLECTED");

		// Weapon temples
		label("WEAPON TEMPLES", left_x, 200.f, 2.5f);

		legend_row(240.f, orange, "W", "WEAPON PICKUP");

		label("PRESS E TO SWAP", left_x, 280.f);

		// Right panel: map layers
		const int current_layer = 1 + std::max(
			std::abs(player_row - map_rows / 2),
			std::abs(player_column - map_columns / 2)
		);

		label("MAP LAYER", right_x, -280.f, 3.f);

		label(
			"CURRENT LAYER: " + std::to_string(current_layer),
			right_x, -230.f, 2.5f
		);

		label("LAYER 1 IS THE CENTER", right_x, -185.f);
		label("LAYER 5 IS THE EDGE", right_x, -150.f);

		label("STRUCTURE 1: LAYER 3", right_x, -95.f);
		label("STRUCTURE 2: LAYER 4", right_x, -60.f);
		label("STRUCTURE 3: LAYER 5", right_x, -25.f);

		// Draw the divider using the active theme.
		drawUIRectangle(
			{ right_x, center.y + 20.f },
			{ 320.f, 2.f },
			food_theme
			? vec3(0.60f, 0.44f, 0.28f)
			: vec3(0.3f, 0.35f, 0.4f),
			projection
		);

		// Player level explanation
		label("PLAYER LEVEL", right_x, 65.f, 3.f);

		label("DEFEAT ENEMIES FOR XP", right_x, 110.f);
		label("LEVEL UP FOR", right_x, 145.f);
		label("STAT UPGRADES", right_x, 175.f);

		label("LEVEL CAP STARTS AT 5", right_x, 220.f);
		label("CLEAR STRUCTURE 1 OR 2", right_x, 260.f);
		label("+5 LEVEL CAP EACH", right_x, 290.f);
	}
}

mat3 RenderSystem::createProjectionMatrix()
{
	// Calculate the world-space size of a framebuffer pixel.
	const float pixel_x =
		static_cast<float>(window_width_px) / offscreen_w;
	const float pixel_y =
		static_cast<float>(window_height_px) / offscreen_h;

	// Align the rendered camera to the framebuffer pixel grid.
	float left = std::round(
		(camera_position.x - window_width_px / 2.f) / pixel_x
	) * pixel_x;

	float top = std::round(
		(camera_position.y - window_height_px / 2.f) / pixel_y
	) * pixel_y;

	float right = left + window_width_px;
	float bottom = top + window_height_px;

	debug_gl_check();

	float sx = 2.f / (right - left);
	float sy = 2.f / (top - bottom);
	float tx = -(right + left) / (right - left);
	float ty = -(top + bottom) / (top - bottom);
	return { { sx, 0.f, 0.f },{ 0.f, sy, 0.f },{ tx, ty, 1.f } };
}
