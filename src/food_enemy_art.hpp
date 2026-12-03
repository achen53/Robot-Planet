#pragma once

#include "components.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace food_enemy_art {

	inline bool isRangedVariant(EnemyType type)
	{
		return type == EnemyType::Sniper;
	}

	inline bool isVariant(EnemyType type)
	{
		return type == EnemyType::Shielder ||
			isRangedVariant(type);
	}

	inline bool isMoving(const Motion& motion)
	{
		return glm::dot(motion.velocity, motion.velocity) > 0.01f;
	}

	inline float facing(const Motion& motion, vec2 target)
	{
		return target.x < motion.position.x ? -1.f : 1.f;
	}

	// Croissant Shielder helpers

	inline vec2 shielderDrawSize(const Motion& motion)
	{
		return vec2(
			std::abs(motion.scale.x),
			std::abs(motion.scale.y)
		) * 1.2f;
	}

	inline vec2 shielderDrawOffset(const Motion& motion)
	{
		return vec2(
			0.f,
			-78.f / 1024.f * shielderDrawSize(motion).y
		);
	}

	inline float shielderTopExtent(const Motion& motion)
	{
		return 381.f / 1024.f *
			shielderDrawSize(motion).y;
	}

	inline TEXTURE_ASSET_ID shielderFrame(
		const Enemy& enemy,
		const Motion& motion)
	{
		const float elapsed =
			std::max(0.f, enemy.ms_in_current_movement_state);

		if (glm::dot(motion.velocity, motion.velocity) <= 0.01f)
			return TEXTURE_ASSET_ID::FOOD_SHIELDER_WALK_01;

		// State 0: sprint
		if (enemy.current_movement_state == 0) {

			if (elapsed < 90.f)
				return TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_WINDUP;

			if (elapsed < 170.f)
				return TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_PRESS;

			if (elapsed < 235.f)
				return TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_LAUNCH;

			const float cycle = std::fmod(
				elapsed - 235.f, 125.f
			);

			return cycle < 60.f
				? TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_TRAVEL
				: TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_BURST;
		}

		// State 1: recovery then walk
		if (elapsed < 100.f)
			return TEXTURE_ASSET_ID::FOOD_SHIELDER_DASH_RECOVER;

		constexpr float frame_duration = 80.f;
		constexpr int frame_count = 10;

		const int frame = static_cast<int>(
			std::fmod(
				elapsed - 100.f,
				frame_duration * frame_count
			) / frame_duration
			);

		return static_cast<TEXTURE_ASSET_ID>(
			static_cast<int>(
				TEXTURE_ASSET_ID::FOOD_SHIELDER_WALK_01
				) + frame
			);
	}

	// Sushi Sniper helpers

	inline vec2 sniperDrawSize(const Motion& motion)
	{
		// Slightly larger than the raw gameplay scale,
		// but still visually lighter than the Croissant Shielder.
		return glm::abs(motion.scale) * 1.18f;
	}

	inline vec2 drawSize(const Motion& motion, EnemyType type)
	{
		if (type == EnemyType::Shielder)
			return shielderDrawSize(motion);

		if (type == EnemyType::Sniper)
			return sniperDrawSize(motion);

		return glm::abs(motion.scale);
	}

	inline const std::array<int, 24>& sniperWalkSequence()
	{
		static const std::array<int, 24> sequence = {
			1, 2, 3, 4, 5, 6, 7,
			8, 9, 10, 11, 12, 13,
			12, 11, 10, 9, 8, 7,
			6, 5, 4, 3, 2
		};

		return sequence;
	}

	inline void advanceWalk(
		Enemy& enemy,
		const Motion& motion,
		float elapsed_ms)
	{
		if (!isMoving(motion)) {
			enemy.run_timer_ms = 0.f;
			enemy.run_frame = 0;
			return;
		}

		enemy.run_timer_ms += std::max(0.f, elapsed_ms);

		constexpr float frame_ms = 65.f;
		const int frame_count =
			static_cast<int>(sniperWalkSequence().size());

		while (enemy.run_timer_ms >= frame_ms) {
			enemy.run_timer_ms -= frame_ms;
			enemy.run_frame =
				(enemy.run_frame + 1) % frame_count;
		}
	}

	inline int sniperWalkFrameNumber(const Enemy& enemy)
	{
		const auto& sequence = sniperWalkSequence();
		const int index = std::clamp(
			enemy.run_frame,
			0,
			static_cast<int>(sequence.size()) - 1
		);

		return sequence[index];
	}

	inline TEXTURE_ASSET_ID sniperBodyFrame(
		const Enemy& enemy,
		const Motion& motion)
	{
		if (!isMoving(motion))
			return TEXTURE_ASSET_ID::FOOD_SNIPER_BODY_IDLE;

		const int frame_number = sniperWalkFrameNumber(enemy);

		return static_cast<TEXTURE_ASSET_ID>(
			static_cast<int>(TEXTURE_ASSET_ID::FOOD_SNIPER_BODY_IDLE) +
			frame_number
			);
	}

	inline const std::array<vec2, 14>& sniperMountsPx()
	{
		// Index 0 = idle body mount
		// Indices 1..13 = smoother walk frame mounts
		static const std::array<vec2, 14> mounts = {
			vec2(818.0f, 692.0f),

			vec2(818.0f, 692.0f),
			vec2(831.5f, 684.5f),
			vec2(845.0f, 677.0f),
			vec2(843.5f, 665.75f),
			vec2(842.0f, 654.5f),
			vec2(845.75f, 645.5f),
			vec2(849.5f, 636.5f),
			vec2(848.0f, 619.25f),
			vec2(846.5f, 602.0f),
			vec2(837.5f, 589.25f),
			vec2(828.5f, 576.5f),
			vec2(836.75f, 581.75f),
			vec2(845.0f, 587.0f)
		};

		return mounts;
	}

	inline const std::array<vec2, 3>& sniperMuzzlePx()
	{
		// 0 idle, 1 fire, 2 recover
		static const std::array<vec2, 3> muzzle = {
			vec2(375.55f, 256.f),
			vec2(370.77f, 256.f),
			vec2(367.18f, 256.f)
		};

		return muzzle;
	}

	struct WeaponPose {
		TEXTURE_ASSET_ID texture = TEXTURE_ASSET_ID::TEXTURE_COUNT;
		vec2 center = { 0.f, 0.f };
		vec2 size = { 0.f, 0.f };
		vec2 muzzle = { 0.f, 0.f };
		vec2 direction = { 1.f, 0.f };
		float angle = 0.f;
	};

	inline vec2 rotate(vec2 offset, float angle)
	{
		const float c = std::cos(angle);
		const float s = std::sin(angle);

		return {
			c * offset.x - s * offset.y,
			s * offset.x + c * offset.y
		};
	}

	inline WeaponPose weaponPose(
		const Enemy& enemy,
		const Motion& motion,
		vec2 target,
		float firing_ms)
	{
		WeaponPose pose;

		if (enemy.type != EnemyType::Sniper)
			return pose;

		const int arm_frame =
			firing_ms > 80.f ? 1 :
			firing_ms > 0.f ? 2 : 0;

		const TEXTURE_ASSET_ID arm_texture =
			arm_frame == 1 ? TEXTURE_ASSET_ID::FOOD_SNIPER_ARM_FIRE :
			arm_frame == 2 ? TEXTURE_ASSET_ID::FOOD_SNIPER_ARM_RECOVER :
			TEXTURE_ASSET_ID::FOOD_SNIPER_ARM_IDLE;

		const vec2 body_size = sniperDrawSize(motion);

		const int mount_index = sniperWalkFrameNumber(enemy);

		const vec2 mount_px =
			sniperMountsPx()[mount_index];

		// Match the forearm attachment to the current body frame.
		vec2 mount_offset =
			(mount_px - vec2(512.f, 512.f)) *
			body_size / 1024.f;

		// Mirror the elbow position whenever the body flips.
		mount_offset.x *= facing(motion, target);

		const vec2 mount =
			motion.position + mount_offset;

		const vec2 aim = target - mount;
		const float distance = glm::length(aim);

		const float arm_size = body_size.y * 0.5f;
		const float flip = aim.x < 0.f ? -1.f : 1.f;

		const vec2 pivot_px = { 256.f, 256.f };

		vec2 muzzle_offset =
			(sniperMuzzlePx()[arm_frame] - pivot_px) *
			(arm_size / 512.f);

		muzzle_offset.y *= flip;

		float angle = distance > 0.0001f
			? std::atan2(aim.y, aim.x)
			: motion.angle;

		if (distance > glm::length(muzzle_offset)) {
			angle -= std::asin(std::clamp(
				muzzle_offset.y / distance,
				-1.f,
				1.f
			));
		}

		pose.texture = arm_texture;
		pose.center = mount;
		pose.size = { arm_size, arm_size * flip };
		pose.muzzle = mount + rotate(muzzle_offset, angle);
		pose.direction = { std::cos(angle), std::sin(angle) };
		pose.angle = angle;

		return pose;
	}

	// Fry Cannoneer helpers

	constexpr float cannoneer_fire_duration_ms = 285.f;

	// Animate the wheels independently of firing progress.
	inline void advanceCannoneerRoll(
		Enemy& enemy,
		const Motion& motion,
		float elapsed_ms)
	{
		if (!isMoving(motion)) {
			enemy.run_timer_ms = 0.f;
			enemy.run_frame = 0;
			return;
		}

		enemy.run_timer_ms += std::max(0.f, elapsed_ms);

		constexpr float frame_ms = 60.f;
		constexpr int frame_count = 16;

		while (enemy.run_timer_ms >= frame_ms) {
			enemy.run_timer_ms -= frame_ms;
			enemy.run_frame =
				(enemy.run_frame + 1) % frame_count;
		}
	}

	// Five 45 ms firing frames followed by a 60 ms recovery.
	inline int cannoneerFireFrameIndex(const Enemy& enemy)
	{
		const float elapsed = std::max(
			0.f,
			cannoneer_fire_duration_ms - enemy.fire_timer_ms
		);

		return std::clamp(
			static_cast<int>(elapsed / 45.f),
			0,
			5
		);
	}

	// Select the full-body texture for the current animation.
	inline TEXTURE_ASSET_ID cannoneerFrame(
		const Enemy& enemy,
		const Motion& motion)
	{
		if (enemy.fire_timer_ms > 0.f) {

			const auto first_frame =
				enemy.cannoneer_fire_from_head
				? TEXTURE_ASSET_ID::FOOD_CANNONEER_FIRE_HEAD_01
				: TEXTURE_ASSET_ID::FOOD_CANNONEER_FIRE_BOTTOM_01;

			return static_cast<TEXTURE_ASSET_ID>(
				static_cast<int>(first_frame) +
				cannoneerFireFrameIndex(enemy)
				);
		}

		if (!isMoving(motion))
			return TEXTURE_ASSET_ID::FOOD_CANNONEER_IDLE;

		return static_cast<TEXTURE_ASSET_ID>(
			static_cast<int>(
				TEXTURE_ASSET_ID::FOOD_CANNONEER_ROLL_01
				) + std::clamp(enemy.run_frame, 0, 15)
			);
	}

	// Muzzle positions measured on the 1024 x 1024 artwork.
	inline vec2 cannoneerMuzzlePx(const Enemy& enemy)
	{
		static const std::array<float, 6> head_y = {
			136.f, 122.f, 108.f,
			97.f, 86.f, 91.f
		};

		static const std::array<float, 6> bottom_y = {
			835.f, 849.f, 863.f,
			874.f, 885.f, 880.f
		};

		if (enemy.fire_timer_ms > 0.f) {

			const int frame = cannoneerFireFrameIndex(enemy);

			return {
				518.5f,
				enemy.cannoneer_fire_from_head
				? head_y[frame]
				: bottom_y[frame]
			};
		}

		return {
			518.5f,
			enemy.cannoneer_fire_from_head
			? 91.f : 880.f
		};
	}

	// Rotate the complete Cannoneer around its central axle.
	inline vec2 aimCannoneer(
		Enemy& enemy,
		Motion& motion,
		vec2 target)
	{
		const vec2 aim = target - motion.position;

		// Select the nearest firing end outside the recoil animation.
		if (enemy.fire_timer_ms <= 0.f) {
			enemy.cannoneer_fire_from_head =
				target.y < motion.position.y;
		}

		// Unlike Soda, the Fry does not require sprite mirroring.
		motion.scale = glm::abs(motion.scale);

		const vec2 local_muzzle =
			(cannoneerMuzzlePx(enemy) - vec2(512.f)) *
			motion.scale / 1024.f;

		if (glm::dot(aim, aim) > 0.0001f) {

			const float target_angle =
				std::atan2(aim.y, aim.x);

			const float source_angle =
				std::atan2(local_muzzle.y, local_muzzle.x);

			motion.angle = target_angle - source_angle;
		}

		// Return the muzzle in world coordinates.
		return motion.position +
			rotate(local_muzzle, motion.angle);
	}

	// Start recoil only when the weapon successfully fires.
	inline vec2 startCannoneerFire(
		Enemy& enemy,
		Motion& motion,
		vec2 target)
	{
		enemy.cannoneer_fire_from_head =
			target.y < motion.position.y;

		enemy.fire_timer_ms =
			cannoneer_fire_duration_ms;

		return aimCannoneer(enemy, motion, target);
	}

	// Donut Sprayer animation and fork layout.
	constexpr float sprayer_fire_duration_ms = 285.f;

	// The original armed side is image-left.
	inline float sprayerFacing(const Motion& motion, vec2 target)
	{
		return target.x < motion.position.x ? 1.f : -1.f;
	}

	// Keep the original gameplay scale.
	inline vec2 sprayerDrawSize(const Motion& motion)
	{
		return glm::abs(motion.scale);
	}

	// Play the 13 body frames forward and backward.
	inline int sprayerWalkFrameNumber(const Enemy& enemy)
	{
		const int step = std::clamp(enemy.run_frame, 0, 23);

		return step <= 12
			? step + 1
			: 25 - step;
	}

	inline TEXTURE_ASSET_ID advanceSprayerWalk(
		Enemy& enemy,
		const Motion& motion,
		float elapsed_ms)
	{
		if (!isMoving(motion)) {
			enemy.run_timer_ms = 0.f;
			enemy.run_frame = 0;

			return TEXTURE_ASSET_ID::FOOD_SPRAYER_BODY_IDLE;
		}

		enemy.run_timer_ms += std::max(0.f, elapsed_ms);

		constexpr float frame_ms = 70.f;

		while (enemy.run_timer_ms >= frame_ms) {
			enemy.run_timer_ms -= frame_ms;
			enemy.run_frame = (enemy.run_frame + 1) % 24;
		}

		return static_cast<TEXTURE_ASSET_ID>(
			static_cast<int>(
				TEXTURE_ASSET_ID::FOOD_SPRAYER_BODY_IDLE
				) + sprayerWalkFrameNumber(enemy)
			);
	}

	// Attachment points measured at the left arm opening.
	inline const std::array<vec2, 13>& sprayerMountsPx()
	{
		static const std::array<vec2, 13> mounts = {
			vec2(120.f, 614.f),
			vec2(117.f, 596.5f),
			vec2(114.f, 579.f),
			vec2(112.f, 561.5f),
			vec2(110.f, 544.f),
			vec2(114.5f, 510.5f),
			vec2(119.f, 477.f),
			vec2(124.f, 457.5f),
			vec2(129.f, 438.f),
			vec2(134.5f, 422.f),
			vec2(140.f, 406.f),
			vec2(130.f, 434.5f),
			vec2(120.f, 463.f)
		};

		return mounts;
	}

	// Index 0 is idle; indices 1 to 6 are firing frames.
	inline int sprayerForkFrameIndex(float firing_ms)
	{
		if (firing_ms <= 0.f)
			return 0;

		const float elapsed = std::max(
			0.f,
			sprayer_fire_duration_ms - firing_ms
		);

		return 1 + std::clamp(
			static_cast<int>(elapsed / 45.f),
			0,
			5
		);
	}

	// Store the rendered fork pose and all three projectile origins.
	struct SprayerForkPose {
		TEXTURE_ASSET_ID texture =
			TEXTURE_ASSET_ID::FOOD_SPRAYER_FORK_IDLE;

		vec2 center = vec2(0.f);
		vec2 size = vec2(0.f);
		vec2 direction = vec2(1.f, 0.f);
		std::array<vec2, 3> muzzles{};
		float angle = 0.f;
	};

	// Shared by rendering and projectile creation.
	inline SprayerForkPose sprayerForkPose(
		const Enemy& enemy,
		const Motion& motion,
		vec2 target,
		float firing_ms)
	{
		SprayerForkPose pose;

		const int frame =
			sprayerForkFrameIndex(firing_ms);

		pose.texture = static_cast<TEXTURE_ASSET_ID>(
			static_cast<int>(
				TEXTURE_ASSET_ID::FOOD_SPRAYER_FORK_IDLE
				) + frame
			);

		const vec2 body_size = sprayerDrawSize(motion);

		// Use the stored body frame rather than checking velocity again.
		const int body_frame =
			sprayerWalkFrameNumber(enemy) - 1;

		vec2 mount_offset =
			(sprayerMountsPx()[body_frame] - vec2(512.f)) *
			body_size / 1024.f;

		// Keep the fork attached to the same arm when the body flips.
		mount_offset.x *= sprayerFacing(motion, target);

		pose.center = motion.position + mount_offset;

		const vec2 aim = target - pose.center;
		const float distance = glm::length(aim);

		// Preserve the approved fork-to-body proportions.
		const float fork_size = body_size.y * 0.5f;
		const float flip = aim.x < 0.f ? -1.f : 1.f;

		pose.size = {
			fork_size,
			fork_size * flip
		};

		// Actual fork prong tips measured on each 512 x 512 texture.
		static const vec2 muzzle_px[7][3] = {
			{
				{ 376.96f, 220.97f },
				{ 387.49f, 254.02f },
				{ 379.00f, 290.11f }
			},
			{
				{ 365.14f, 218.97f },
				{ 375.04f, 253.35f },
				{ 367.05f, 290.88f }
			},
			{
				{ 358.00f, 219.14f },
				{ 367.57f, 253.95f },
				{ 359.85f, 291.96f }
			},
			{
				{ 366.32f, 220.06f },
				{ 376.29f, 253.99f },
				{ 368.25f, 291.04f }
			},
			{
				{ 373.46f, 219.90f },
				{ 383.75f, 253.39f },
				{ 375.45f, 289.95f }
			},
			{
				{ 380.54f, 220.81f },
				{ 391.21f, 253.43f },
				{ 382.60f, 289.03f }
			},
			{
				{ 376.96f, 220.97f },
				{ 387.49f, 254.02f },
				{ 379.00f, 290.11f }
			}
		};

		const vec2 pivot_px = vec2(256.f);

		// Correct the aim using the middle prong.
		const vec2 middle_offset =
			(muzzle_px[frame][1] - pivot_px) *
			pose.size / 512.f;

		pose.angle = distance > 0.0001f
			? std::atan2(aim.y, aim.x)
			: motion.angle;

		if (distance > glm::length(middle_offset)) {
			pose.angle -= std::asin(std::clamp(
				middle_offset.y / distance,
				-1.f,
				1.f
			));
		}

		pose.direction = {
			std::cos(pose.angle),
			std::sin(pose.angle)
		};

		// Transform every prong using the same rotation and scale as the visible fork.
		for (int i = 0; i < 3; ++i) {

			// Keep muzzle order consistent with the bullet spread
			// even when the fork is mirrored.
			const int prong = flip < 0.f ? 2 - i : i;

			const vec2 offset =
				(muzzle_px[frame][prong] - pivot_px) *
				pose.size / 512.f;

			pose.muzzles[i] =
				pose.center + rotate(offset, pose.angle);
		}

		return pose;
	}
}