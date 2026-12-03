#pragma once

// internal
#include "common.hpp"

#include "render_system.hpp"
#include "enemy_spawn_system.hpp"
#include "structure_spawn_system.hpp"
#include "ability_system.hpp"
#include "tutorial_system.hpp"

// Container for all our entities and game logic. Individual rendering / update is
// deferred to the relative update() methods
class WorldSystem
{
public:
	WorldSystem();

	// Creates a window
	GLFWwindow* create_window();

	// starts the game
	void init(RenderSystem* renderer);

	// Releases all associated resources
	~WorldSystem();

	// Steps the game ahead by ms milliseconds
	bool step(float elapsed_ms);
	void update_resume_countdown(float elapsed_ms);

	// HP can reach zero during physics, before the death timer has been created.
	bool is_player_dying() const;

	// Prevent combat updates during the victory transition.
	bool is_win_fading() const { return win_fade_ms >= 0.f; }

	// Keep the death fade running even if a menu was opened on the same frame.
	// Returns true when this frame belongs to the death sequence.
	bool update_player_death(float elapsed_ms);

	// Should the game be over ?
	bool is_over()const;

	// Expose the current run's score without modifying it.
	unsigned int getScore() const { return points; }
private:
	// Input callback functions
	void on_key(int key, int, int action, int mod);

	// Handle mouse clicks on the level-up menu.
	void on_mouse_button(int button, int action, int mods);

	// restart level
	void restart_game();
	void generate_world();
	void try_teleport_player();
	void begin_resume_countdown();

	// OpenGL window handle.
	GLFWwindow* window = nullptr;

	// Number of enemies defeated, displayed in the window title
	unsigned int points;

	// Game state
	RenderSystem* renderer;
	Entity player_robot;
	EnemySpawnSystem enemy_spawner;
	StructureSpawnSystem structure_enemy_spawner;
	AbilitySystem ability_system;
	TutorialSystem tutorial_system;
	bool wait_for_left_mouse_release = false;

	// Remember the running animation's timing and current frame.
	float player_run_timer_ms = 0.f;
	int player_run_frame = 0;
	float win_fade_ms = -1.f;

	// Mix_Music* background_music; TODO background music disabled for now
};
