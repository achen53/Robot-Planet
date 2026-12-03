#pragma once

#include <array>
#include <functional>
#include <utility>
#include <vector>

#include "tiny_ecs_registry.hpp"
#include "common.hpp"

// A transition condition and the index of the node to enter when it succeeds.
using Transition = std::pair<std::function<bool (Entity)>, std::size_t>;

struct State
{
	std::function<void (Entity)> action;
	std::vector<Transition> transitions;
};

// States are stored in order and referenced by index. Keep the current state
// index per enemy so multiple enemies can share the same FSM.
// The initial state is always index 0.
using FSM = std::vector<State>;

using EnemyFSMList = std::array<FSM, EnemyTypeCount>;

// Tuning constants for enemies
struct EnemyConstants
{
	// Ranged enemies go back to chasing once farther than this multiple of their target distance
	float ranged_chase_distance_ratio = 1.2f;
	// ...but only once their knockback speed (recoil) has dropped to this or below
	float knockback_settle_speed = 10.f;

	// Ranged. target_distance is the distance the enemy tries to hold from the player.
	// bias_strength is how strongly the firing bias steers its chase (see chaseWithBias).
	float ranged_target_distance = 300.f;
	float ranged_bias_strength = 3.f;
	int ranged_search_radius = 2; // Cells searched around the enemy for the firing bias

	// Sprayer
	float sprayer_target_distance = 300.f;
	float sprayer_bias_strength = 5.f;
	int sprayer_search_radius = 3;

	// Cannoneer
	float cannoneer_target_distance = 250.f;
	float cannoneer_bias_strength = 3.f;
	int cannoneer_search_radius = 2;

	// Sniper
	float sniper_target_distance = 400.f;
	float sniper_bias_strength = 5.f;
	int sniper_search_radius = 4;

	// Shielder: sprints at move_speed * multiplier until within end_distance of the player with a
	// clear path, then eases down to move_speed and chases until it loses sight of player
	float shielder_sprint_speed_multiplier = 1.7f;
	float shielder_sprint_end_distance = 300.f;
	float shielder_deceleration = 150.f; // Units per second squared

	// Dasher
	float dasher_trigger_range = 400.f;
	float dasher_windup_deceleration = 300.f;
	float dasher_dash_speed = 750.f;
	float dasher_dash_ms = 300.f;
	float dasher_dash_deceleration = 700.f;
};
inline constexpr EnemyConstants ENEMY_CONSTANTS{};

// AI system applies specific movement patterns per enemy type
// Holds its own helper functions for common movement patterns.
class AISystem
{
public:
	AISystem();
	void step(float elapsed_ms);

	// Makes the enemy aware of the player (refreshes its has_player_vision_ms). Call it when the enemy sees
	// the player or is hit by a bullet. If it was unaware, it first alerts the boids around it so they
	// become aware too. It alerts once and then has to lose track of the player before it can alert again.
	static void notifyAwareOfPlayer(Entity enemy);

private:
	// Alerts the boids within alert_radius of `enemy` (see ai_system.cpp) so they act as if they can see
	// the player for a while. Does nothing if the enemy is already aware (has_player_vision_ms above 0).
	static void alertNearbyBoids(Entity enemy);
	// These helpers are static so fsms can use them during initialization.
	static vec2 getPlayerPos();
	static vec2 getVecToPlayer(Entity enemy);
	// Normalized direction to the player, or {0, 0} if the enemy is on top of the player.
	static vec2 getDirToPlayer(Entity enemy);

	// Time of the current frame, set at the start of step() for FSM actions that run timers.
	inline static float frame_dt_ms = 0.f;

	// Movement helpers
	// Move toward the player at move_speed along the vector field.
	static void chase(Entity enemy);
	// Like chase, but the direction is the vector field direction plus bias * bias_strength,
	// normalized. The field direction has length 1, so a strength above 1 lets the bias win
	// against it.
	static void chaseWithBias(Entity enemy, vec2 bias, float bias_strength);
	// Chases the player if canSeePlayer, otherwise flocks.
	static void chaseWithBoids(Entity enemy);
	// True while the enemy is aware of the player: it saw them within its sight_radius with a clear line
	// of sight, was hit by a bullet or was alerted, and its has_player_vision_ms hasn't run out.
	static bool canSeePlayer(Entity enemy);
	// Updates has_player_vision_ms and the alert icons. Runs every frame for every boid, whatever its
	// movement state, so awareness doesn't freeze during states like a dasher's dash.
	static void updatePlayerAwareness(Entity enemy);
	// Moves with boids steering (see boids.hpp), and chases instead outside the overworld.
	static void flock(Entity enemy);
	static void maintainDistance(Entity enemy, float target_distance);
	// Movement FSM shared by Ranged and its variants, which only differ by preferred distance.
	static FSM rangedFSM(float target_distance, float bias_strength, int search_radius = 2);
	static void turnTowardsPlayer(Entity enemy, float turn_rate);
	static void decelerate(Entity enemy, float deceleration, float target_speed = 0.f);
	static bool isPathToPlayerClear(Entity enemy);
	// True if no wall cell lies on the straight line from `from` to the player. `width` is the
	// thickness of what must fit through (e.g. a bullet's size); 0 tests a thin line.
	static bool hasLineOfSightFrom(vec2 from, float width = 0.f);
	// Unit vector toward nearby "firing cells", for an enemy that has no line of sight to the player.
	// {0, 0} if the enemy already has one, or if there are no such cells, so callers can fall back
	// to chasing. Firing cells are cells from whose center a bullet of `bullet_width` would reach the
	// player, that the enemy can reach in a straight line, and that are no closer to the player than
	// the enemy is. They are searched in square rings of cells around the enemy, up to `radius`
	// rings out; the first ring with any firing cell decides the result (the sum of directions to
	// that ring's firing cells, or {0, 0} if they cancel out).
	// Local only: it fixes small angle problems (peeking), not hiding behind a long wall.
	static vec2 getFiringBias(Entity enemy, float bullet_width, int radius = 2);
	// Width of the enemy's bullets, for line-of-sight checks.
	static float getBulletWidth(Entity enemy);

	// Attack helpers
	static void shootAtPlayer(Entity enemy);
	// shootAtPlayer, but only when a bullet fired at the player would not hit a wall, and the enemy is aware of the player (has_player_vision_ms above zero).
	static void shootIfPathClear(Entity enemy);

	static void shootProjectileFan(Entity boss, int volley_index);
	static void shootRotatingBossWalls(Entity boss, BossBehavior& behavior, float elapsed_since_arrival_ms);

	void handleBurstAttack(Entity boss, BossBehavior& behavior, float elapsed_ms);
	void handleGuidedMissileAttack(Entity boss, BossBehavior& behavior, float elapsed_ms);
	static void handleOrbitAttack(Entity boss, BossBehavior& behavior, float elapsed_ms);
	void updateGuidedMissiles(float elapsed_ms);

	/*
	static bool tryStartBossMelee(Entity boss);
	static void handleBossMeleeAttack(Entity boss);
	*/

	void runFSM(Entity enemy, const EnemyFSMList& enemy_fsms, std::size_t& current_state_index);
	const EnemyFSMList movement_fsms;
	const EnemyFSMList attack_fsms;
};
