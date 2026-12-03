#define GL3W_IMPLEMENTATION
#include <gl3w.h>

// stlib
#include <chrono>
#include <thread>
// Improve FPS cap precision
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#endif

#include "game_settings.hpp"

// internal
#include "physics_system.hpp"
#include "render_system.hpp"
#include "world_system.hpp"
#include "ai_system.hpp"
#include "particle_system.hpp"
#include "stat_upgrade_system.hpp"
#include "tiny_ecs_registry.hpp"

using Clock = std::chrono::steady_clock;

// Entry point
int main()
{
	// Load saved display options and key bindings before creating the window.
	game_settings().load();

	// Global systems
	WorldSystem world;
	RenderSystem renderer;
	PhysicsSystem physics;
	AISystem ai;

	// Initializing window
	GLFWwindow* window = world.create_window();
	if (!window) {
		// Time to read the error message
		printf("Press any key to exit");
		getchar();
		return EXIT_FAILURE;
	}

	// Initialize the renderer before starting the world.
	if (!renderer.init(window)) {
		fprintf(stderr, "Failed to initialize renderer.\n");
		return EXIT_FAILURE;
	}

	world.init(&renderer);

#ifdef _WIN32
	const bool timer_resolution_enabled =
		timeBeginPeriod(1) == TIMERR_NOERROR;
#endif

	// variable timestep loop
	auto t = Clock::now();
	while (!world.is_over()) {
		// Measure the complete frame, including rendering and buffer swapping.
		const auto frame_start = Clock::now();

		// Processes system messages, if this wasn't present the window would become unresponsive
		glfwPollEvents();

		// Measure the time between consecutive frame starts.
		// Include gameplay, rendering, VSync and FPS limiter waiting time.
		const float elapsed_ms =
			std::chrono::duration<float, std::milli>(
				frame_start - t
			).count();

		t = frame_start;
		const bool resume_countdown_frame =
			registry.screenStates.components[0].active_menu == MenuState::ResumeCountdown;
		world.update_resume_countdown(elapsed_ms);

		// Menus pause normal gameplay, but must never pause the death fade.
		if ((!resume_countdown_frame && registry.screenStates.components[0].active_menu == MenuState::None) ||
			world.is_player_dying()) {

			world.step(elapsed_ms);

			// Check again in case the player leveled up during world.step().
			const ScreenState& screen = registry.screenStates.components[0];

			// Freeze AI and physics during the Stage 1 score reminder.
			const bool stage1_score_overlay =
				screen.tutorial_stage == TutorialStage::Stage1 &&
				screen.tutorial_task == TutorialTask::Countdown;

			// Freeze Stage 3 AI and physics during HP guides
			const bool stage3_overlay =
				screen.tutorial_stage == TutorialStage::Stage3 &&
				(screen.tutorial_task == TutorialTask::Stage3InspectHP ||
				screen.tutorial_task == TutorialTask::Stage3InspectScore ||
				screen.tutorial_task == TutorialTask::Stage3ContactHit ||
				screen.tutorial_task == TutorialTask::Stage3BulletHit);

			// Pause training while the cooldown HUD is highlighted
			const bool stage4_overlay =
				screen.tutorial_stage == TutorialStage::Stage4 &&
				(screen.tutorial_task == TutorialTask::InspectCooldown ||
				screen.tutorial_task == TutorialTask::CooldownStarted ||
				screen.tutorial_task == TutorialTask::CooldownReady);

			// Pause physics during Stage 5 XP instructions
			const bool stage5_overlay =
				screen.tutorial_stage == TutorialStage::Stage5 &&
				(screen.tutorial_task == TutorialTask::Stage5InspectXP ||
				screen.tutorial_task == TutorialTask::Stage5FirstKill ||
				screen.tutorial_task == TutorialTask::Stage5XPFull ||
				screen.tutorial_task == TutorialTask::Stage5Review ||
				screen.tutorial_task == TutorialTask::Stage5PostUpgradeXP ||
				screen.tutorial_task == TutorialTask::Stage5PostUpgradeHP);

			// Freeze combat during death, victory and tutorial overlays.
			if (!world.is_player_dying() &&
				!world.is_win_fading() &&
				screen.active_menu == MenuState::None &&
				!stage1_score_overlay &&
				!stage3_overlay &&
				!stage4_overlay &&
				!stage5_overlay &&
				!((screen.tutorial_stage == TutorialStage::Stage2 ||
				screen.tutorial_stage == TutorialStage::Stage3) &&
				screen.tutorial_task == TutorialTask::Complete)) {
							ai.step(elapsed_ms);
							physics.step(elapsed_ms);

							world.update_player_death(0.f);
						}
					}

		// Roll the level-up offer once the menu opens, before it is drawn.
		stat_upgrade_system.step();

		particle_system.updateEmitters(elapsed_ms);
		particle_system.step(elapsed_ms);

		renderer.setScore(world.getScore());
		renderer.draw(elapsed_ms);

		// Apply the selected FPS limit to the complete frame.
		const int cap = game_settings().fps_limit;

		if (cap > 0) {
			const auto target_duration =
				std::chrono::ceil<Clock::duration>(
					std::chrono::duration<double>(1.0 / cap)
				);

			const auto deadline = frame_start + target_duration;

			// Sleep for most of the remaining time to reduce CPU usage.
			const auto sleep_margin = std::chrono::milliseconds(2);

			if (Clock::now() + sleep_margin < deadline) {
				std::this_thread::sleep_until(deadline - sleep_margin);
			}

			// Yield during the final short interval for more precise timing.
			while (Clock::now() < deadline) {
				std::this_thread::yield();
			}
		}
	}

	// Restore the original timer resolution when the game exits.
	#ifdef _WIN32
		if (timer_resolution_enabled)
			timeEndPeriod(1);
	#endif

	return EXIT_SUCCESS;
}
