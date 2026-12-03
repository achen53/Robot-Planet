#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <unordered_set>
#include <optional>
#include <random>
#include "common.hpp"

// Avoid X11 None macro conflict
#ifdef None
#undef None
#endif
// Every stat the player can level up. Data for each type lives in the
// StatUpgradeInfo table in stat_upgrade_system.cpp. Keep COUNT last.
enum class StatUpgradeType
{
	Health,
	Damage,
	MoveSpeed,
	BulletSpeed,
	HealthRegen,
	FireRate,
	BulletSize,
	MaxBulletHits,
	COUNT
};

using StatUpgradeChoices =
    std::array<StatUpgradeType, (size_t)StatUpgradeType::COUNT>;

// How each stat levels up: how many times it has been levelled up, how many
// times it can be, and how much each level-up adds. Lives on the Player.
// All arrays are indexed by StatUpgradeType.
// A stat that is never given a max_level can't be levelled up. The limit only
// applies to level-ups, so temporary bonuses (like Rage) can go past it.
struct StatUpgrades
{
	std::array<int, (size_t)StatUpgradeType::COUNT> level = {};
	std::array<int, (size_t)StatUpgradeType::COUNT> max_level = {};
	std::array<float, (size_t)StatUpgradeType::COUNT> increase_per_level = {};

	// Set how much a stat gains on each level-up and how many level-ups it gets.
	void set(StatUpgradeType type, float per_level, int max)
	{
		increase_per_level[(size_t)type] = per_level;
		max_level[(size_t)type] = max;
	}
};


// Player component
struct Player
{
	static constexpr float passive_health_regen_ratio = 0.04f; // Fraction of max HP per second
	float starting_max_health = 100.f;

	float bonus_max_health(float max_health) const
	{
		return std::max(0.f, max_health - starting_max_health);
	}

	// Track the player's level and XP during the current run.
	int level = 1;

	// The highest level the player can reach for now. At the cap, XP stops
	// increasing and stat upgrades stop dropping. Set in createPlayer, and
	// raise it as the player progresses.
	int level_cap = 5;

	int current_xp = 0;
	int xp_to_next_level = 100; //TODO: placehoder

	// Store earned stat upgrades until the player chooses how to use them.
	int pending_stat_upgrades = 0;

	// How much each stat gains per level-up, how many level-ups it can take,
	// and how many have been taken. Set up in createPlayer.
	StatUpgrades upgrades;

	bool pending_ability_pick = false;
	bool pending_ability_upgrade = false;

	// The blaster has its own entity so it can rotate separately from the player's body animation.
	Entity blaster_sprite;

	float blaster_fire_timer_ms = 0.f;
};

struct Wall
{

};

enum class UpgradeDropType
{
	Stat,
	Ability
};

struct UpgradeDrop
{
	UpgradeDropType type = UpgradeDropType::Stat;
};

enum class AreaType
{
	Overworld,
	Structure1,
	Structure2,
	Structure3
};

struct AreaState
{
	AreaType current = AreaType::Overworld;
};

struct Teleporter
{
	AreaType source_area = AreaType::Overworld;
	vec2 destination = { 0.f, 0.f };
	AreaType destination_area = AreaType::Overworld;
	bool enabled = true;
};

// Shared base stats for both players and enemies.
// Default values are placeholders for M1. TODO M2
struct Stats
{
	float max_health = 100.f;
	float health_regen_ratio = 0.f; // Fraction of max HP per second
	float regen_combat_duration = 5.f; // Seconds after a hit
	float move_speed = 200.f;    // World units per second

	float damage = 10.f;          // Base damage before weapon modifiers
	float contact_damage = 10.f;  // Contact damage
	float fire_rate = 2.f;       // Firing per second
	float bullet_speed = 400.f;  // World units per second
	float bullet_size = 12.f;     // Full bullet width in world units
	float max_bullet_hits = 1.f;  // Enemies a bullet hits before disappearing; negative = infinite
};


// BOSS TESTING: For a build with some stat upgrades
//struct Stats
//{
//	float max_health = 140.f;
//	float health_regen = 0.f;    // HP per second (TODO)
//	float move_speed = 250.f;    // World units per second
//
//	float damage = 22.f;          // Base damage before weapon modifiers
//	float contact_damage = 10.f;  // Contact damage
//	float fire_rate = 2.f;       // Firing per second
//	float bullet_speed = 400.f;  // World units per second
//	float bullet_size = 12.f;     // Full bullet width in world units
//};

// Shared current health usable for both players and enemies.
struct Health
{
	// Initialize from the entity's Stats.max_health when spawning it.
	float current_hp = 0.f;
	float regen_suppression_remaining_ms = 0.f;
};

// A short colour flash when an entity takes damage.
// The counter determines how long the effect stays visible, without changing
// the entity's original colour. Shared for both players and enemies.
struct HitFlash
{
	float counter_ms = 200.f;
};

// Attached to an enemy while the player is temporarily immune to contact from it.
struct PlayerInvulnTo
{
	float counter_ms = 500.f;
};

// All data relevant to the shape and motion of entities
struct Motion {
	vec2 position = { 0, 0 };
	float angle = 0;
	vec2 velocity = { 0, 0 };
	vec2 scale = { 10, 10 };
};

enum class ProjectileOwner { Player, Enemy };

struct Projectile
{
	ProjectileOwner owner;

	// Keep the actual shooter as well as its team. An empty value means unknown.
	std::optional<Entity> shooter = std::nullopt;

	float damage = 1.f;

	// Visual tumbling does not change the projectile's travel direction.
	float visual_rotation = 0.f;

	// Tomato textures use a white tint; the impact keeps its own jam colour.
	vec3 jam_color = { 0.78f, 0.10f, 0.06f };

	// Mark projectiles created by the Big Bullet ability.
	// Normal bullets will keep this set to false. This only controls the
	// Big Bullet kill refund; piercing is controlled by hits_remaining.
	bool is_big_bullet = false;

	// How many more enemies this bullet can hit. Each new enemy hit uses one,
	// and the bullet is removed when the last is used. negative = hits every enemy.
	int hits_remaining = 1;

	// Remember which enemies this bullet has already hit.
	// This will prevent repeated damage while it passes through enemies.
	// Only filled for piercing bullets. A vector is faster than a set at this size.
	std::vector<Entity> hit_enemies;
};

// Every kind of weapon in the game, usable by the player or enemies.
// Stats for each type live in the WeaponInfo table in weapon_system.cpp.
// Keep COUNT last.
enum class WeaponType
{
	Gun,
	MachineGun,
	Shotgun,
	Sniper,
	Cannon,
	Sprayer,
	COUNT
};

// How a shooter's sprite fires any weapon:
// where the muzzle is and which animation plays.
// Data lives in the WeaponAnimationInfo table in weapon_system.cpp.
// Keep COUNT last.
enum class WeaponAnimationProfile
{
	Default,          // Body-edge muzzle, no animation.
	PlayerBlaster,    // The player's separate blaster sprite.
	RangedEnemySoda,    // Food Planet: the soda aims its straw.
	RangedEnemyCannon,  // Classic: the original rotating robot cannon.
	COUNT
};

// Per-entity weapon state. Shared data is looked up with
// WeaponSystem::getInfo and WeaponSystem::getAnimationInfo.
struct Weapon
{
	WeaponType type = WeaponType::Gun;
	WeaponAnimationProfile animation = WeaponAnimationProfile::Default;

	// Start between 250 ms and 500 ms so newly spawned enemies
	// do not all shoot immediately or fire in perfect sync.
	float cooldown_ms = random_initial_cooldown_ms();

	static float random_initial_cooldown_ms()
	{
		static std::mt19937 engine(std::random_device{}());
		return std::uniform_real_distribution<float>(
			250.f, 500.f)(engine);
	}
};

// The weapons an entity carries. The registry holds one component of a type
// per entity, so each carried weapon is its own entity with a Weapon component
// and this list points at them. Enemies don't use this: they keep a single
// Weapon directly on themselves.
struct WeaponInventory
{
    static constexpr size_t MAX_WEAPONS = 2;
    std::vector<Entity> slots; // weapon entities, at most MAX_WEAPONS
    size_t active = 0;         // index into slots
    float swap_cooldown_ms = 0.f;
};

// A weapon lying on the ground. The player swaps it with their own weapon
// by pressing E next to it.
struct WeaponPickup
{
	WeaponType type = WeaponType::Gun;
};

enum class ColliderType { Circle, Mesh };

// Half-size of the player used for the boss overload clamp
// and teleporter overlap checks.
// The player's actual collision shape uses Collider::vertices.
constexpr vec2 PLAYER_HALF_EXTENTS = { 25.f, 25.f };

struct Collider
{
	ColliderType type;
	float radius = 0.f;

	// Local vertices allocated only for mesh colliders.
	std::vector<vec2> vertices;

	bool is_rotated = true;

	explicit Collider(ColliderType collider_type = ColliderType::Mesh)
		: type(collider_type)
	{
		// Preserve the default rectangular mesh.
		if (type == ColliderType::Mesh)
		{
			vertices = {
				{ -0.5f, -0.5f },
				{ -0.5f,  0.5f },
				{ 0.5f,  0.5f },
				{ 0.5f, -0.5f }
			};
		}
	}
};

// Stucture to store collision information
struct Collision
{
	// Note, the first object is stored in the ECS container.entities
	Entity other; // the second object involved in the collision
	Collision(Entity& other) { this->other = other; };
};

// Different menus that can appear during gameplay.
// StartMenu and Preparation added before normal gameplay.
// Added Tutorial option for Menu
enum class MenuState
{
	None,
	StartMenu,
	Settings,
	Preparation,
	AbilitySelection,
	AbilityUpgradeSelection,
	TutorialAbilitySelection,
	LevelUp,
	RestartConfirm,
	Pause,
	Map,
	GameEnded,
	GameOver,
	ResumeCountdown,
	TutorialChoice,
	TutorialIntro,
	TutorialShootIntro,
	TutorialEnemyIntro,
	TutorialStage3Choice,
	TutorialStage3Retry,
	TutorialCombatComplete,
	TutorialStage4Intro,
	TutorialStage4Next,
	TutorialStage4Complete,
	TutorialStage5Intro,
	TutorialStage5Complete,
	TutorialStage6Intro,
	TutorialStage6EntranceGuide,
	TutorialStage6UnlockGuide,
	TutorialStage6Complete,
	TutorialMapIntro,
	TutorialWeaponSelection,
	TutorialWeaponSwapGuide,
	TutorialBehaviorIntro,
	TutorialBehaviorResult
};

// Tutorial stages
enum class TutorialStage
{
	Inactive,
	Stage1,
	Stage2,
	Stage3,
	Stage4,
	Stage5,
	Stage6,
	MapPractice,
	WeaponPractice,
	EnemyBehavior
};

// Tutorial tasks
enum class TutorialTask
{
	Inactive,
	Move,
	Aim,
	Shoot,
	Countdown,
	Stage3InspectHP,
	Stage3InspectScore,
	Stage3Combat,
	Stage3ContactHit,
	Stage3BulletHit,
	InspectCooldown,
	UseAbility,
	AfterFirstUse,
	CooldownStarted,
	WaitCooldown,
	CooldownReady,
	UseAbilityAgain,
	ClearWave2,
	Stage5InspectXP,
	Stage5EarnXP,
	Stage5FirstKill,
	Stage5XPFull,
	Stage5Review,
	Stage5PostUpgradeXP,
	Stage5PostUpgradeHP,
	Stage5SecondWave,
	Stage6FindEntrance,
	Stage6ClearRoom,
	Stage6CollectReward,
	Stage6FindExit,
	Stage6UnlockNext,
	Stage6FindNextEntrance,
	Stage6AbilityCombat,
	WeaponCombat,

	// Enemy behavior (alert) tutorial. Each task is followed by a short "Done" message.
	BehaviorSight,     // get seen by an enemy standing behind a wall
	BehaviorSightDone,
	BehaviorShoot,     // shoot one enemy of a group, without moving
	BehaviorShootDone,
	BehaviorHide,      // stay out of sight until the enemy loses track
	BehaviorHideDone,

	Complete
};
// Robot types available in the preparation screen for now.
// Robot 2 is reserved for future implementation.
enum class RobotType
{
	Robot1,
	Robot2
};

// Base abilities offered after collecting an ability drop.
enum class AbilityChoice
{
	None,
	Shield,
	Rage,
	BigBullet,
	Shockwave,
	FireZone
};

// The player chooses one upgrade for their equipped ability during a run.
enum class AbilityUpgrade
{
	None,

	ShieldPower,
	ShieldReflection,
	ShieldRecovery,

	RageEndless,
	RageFrenzy,
	RageLastStand,

	BigBulletHeavy,
	BigBulletMagazine,
	BigBulletDoubleShot,

	ShockwaveBulletClear,
	ShockwaveEpicenter,
	ShockwaveAftershock,

	FireZoneSlowBurn,
	FireZoneRekindle,
	FireZoneWildfire
};

struct Knockback {
	vec2 velocity = { 0.f, 0.f };
	float drag = 1.0f;
	float mass = 1.f; // Relative to a basic enemy.
};

struct ShockwaveEffect {
	static constexpr float target_health_cap = 100.f;
	float max_health_damage_ratio = 0.5f; // At the origin, before distance falloff.
	float min_damage = 12.f; // Applied after distance falloff.
	float bonus_per_level = 0.075f;
	bool clears_enemy_projectiles = false;
	float radius_multiplier = 1.f;
};

struct Shockwave {
	ShockwaveEffect effect;
	vec2 origin;
	float radius = 0.f;
	float maxRadius = 200.f;
	float expansionSpeed = 400.f; // units/second
	float maxStrength = 1000.f;   // added velocity, units/second

	std::unordered_set<unsigned int> hitEntities;
};

// Store the player's equipped ability and its current effects.
// The gameplay logic will be added after the preparation menu is finished.
struct Ability
{
	// None means the player has not used their one ability upgrade yet.
	AbilityUpgrade upgrade = AbilityUpgrade::None;

	// Time left until the ability can be used again.
	// Default ability cooldown is 20 seconds.
	float cooldown_remaining_ms = 0.f;
	float cooldown_ms = 20000.f;

	// Multi-charge upgrades use the cooldown to recharge one cast at a time.
	int max_charges = 1;
	int charges = 1;

	// Runtime duration state for abilities with temporary effects.
	float effect_remaining_ms = 0.f;
	// A positive value caps total active time. Zero means no duration cap.
	float effect_max_ms = 0.f;
	float effect_elapsed_ms = 0.f;
};

struct ShieldAbility : Ability
{
	// 10 second cooldown
	ShieldAbility() { cooldown_ms = 10000.f; }

	// Base shield gained per cast, before bonus max HP scaling.
	float shield_gain = 15.f;
	float base_capacity = 30.f;
	float capacity_health_ratio = 0.10f;

	float capacity(const Player& player, float max_health) const
	{
		return base_capacity + capacity_health_ratio * player.bonus_max_health(max_health);
	}

	// Extra health provided by Shield.
	float shield_hp = 0.f;

	// Shield Power adds this much base attack damage per point of current shield.
	float attack_damage_per_shield = 0.f;

	// Reflection returns absorbed damage to the attacker.
	float reflection_ratio = 0.f;

	// Recovery grants more shield at low HP and can spend shield to heal.
	// A zero gain or healing cost keeps those features disabled for other upgrades.
	float low_health_gain = 0.f;
	float gain_peak_health_ratio = 0.4f;
	float shield_per_heal_hp = 0.f;
};

struct RageAbility : Ability
{
	RageAbility()
	{
		effect_max_ms = 10000.f;
	}

	float activation_duration_ms = 5000.f;
	float kill_extension_ms = 500.f;
	float movement_speed_multiplier = 1.5f;
	float fire_rate_multiplier = 1.5f;
	float projectile_speed_multiplier = 1.5f;
	// Frenzy grows stronger as HP falls. A zero peak boost disables scaling.
	float low_health_boost_multiplier = 0.f;
	float boost_peak_health_ratio = 0.35f;
	float lifesteal_ratio = 0.f;

	// Exact stat changes applied for this activation, removed when Rage ends.
	float applied_move_speed_bonus = 0.f;
	float applied_fire_rate_bonus = 0.f;
	float applied_projectile_speed_bonus = 0.f;
	bool stat_bonuses_applied = false;
};

struct BigBulletAbility : Ability {
	BigBulletAbility() { cooldown_ms = 5000.f; }

	float projectile_size_multiplier = 3.f;
	float projectile_speed_multiplier = 0.8f;
	float projectile_damage_multiplier = 2.f;
	float projectile_pierce_multiplier = 2.f;
	float kill_cooldown_refund_ms = 500.f;

	// Speed (units per second) the player is pushed back, opposite the aim,
	// for each shot. The same kind of recoil as WeaponInfo::recoil.
	float recoil = 190.f;

	// Double Shot restores this fraction of maximum HP for each enemy kill.
	float kill_heal_ratio = 0.f;

	// Double Shot remembers the follow up until its short delay finishes.
	// Capture its aim and projectile stats when the first shot is fired.
	bool second_shot_pending = false;

	// Start the follow-up timer after the update in which the cast was queued.
	bool second_shot_just_queued = false;

	float second_shot_remaining_ms = 0.f;
	vec2 second_shot_direction = { 0.f, 0.f };
	float second_shot_size = 0.f;
	float second_shot_speed = 0.f;
	float second_shot_damage = 0.f;
	int second_shot_hits = 1;
};

struct ShockwaveAbility : Ability {
	ShockwaveAbility() { cooldown_ms = 10000.f; }
	ShockwaveEffect effect;
	int aftershocks_remaining = 0;
	float time_to_aftershock_ms = 0.f;
};

struct FireZoneAbility : Ability {
	FireZoneAbility() { cooldown_ms = 10000.f; }
	float radius = 160.f;
	float damage_multiplier = 2.f;
};

struct FireZoneBurn {
	Entity caster;
	float radius;
	float damage_per_tick;
	int tick_count = 3;
	float tick_interval_ms = 1500.f;
	float follow_speed = 0.f; // World units per second.
	int max_tick_count = 3;
	int ticks_applied = 0;

	float duration_ms() const { return tick_count * tick_interval_ms; }
};

struct FireZone {
	static constexpr float fade_ms = 500.f;
	float age_ms = 0.f;
	std::optional<FireZoneBurn> burn;

	float lifetime_ms() const {
		return (burn ? burn->duration_ms() : 0.f) + fade_ms;
	}
};

// Stores the current screen and menu state.
struct ScreenState
{
	float darken_screen_factor = -1;

	// Track which menu is currently open.
	MenuState active_menu = MenuState::None;
	float resume_countdown_ms = 0.f;

	// Tutorial progress
	TutorialStage tutorial_stage = TutorialStage::Inactive;
	TutorialTask tutorial_task = TutorialTask::Inactive;
	int tutorial_move_count = 0;

	// Weapon tutorial progress
	WeaponType tutorial_weapon_preview = WeaponType::Gun;
	int tutorial_weapon_kills = 0;

	// Stage 4 ability progress
	int tutorial_ability_index = 0;
	bool tutorial_ability_used = false;

	// Count successful ability uses in Stage 4
	int tutorial_stage4_ability_uses = 0;

	// Track Stage 4 enemy waves and kills
	int tutorial_stage4_wave = 0;
	int tutorial_stage4_kills = 0;

	// Time left before showing cooldown instruction
	float tutorial_stage4_post_use_ms = 0.f;

	// Time remaining before Stage 2
	float tutorial_countdown_ms = 0.f;

	// Briefly highlight enemy HP after a Stage 4 hit
	float tutorial_enemy_health_highlight_ms = 0.f;

	// Time remaining before returning to the main menu
	float tutorial_complete_ms = 0.f;

	// Stage 2 kills
	int tutorial_kills = 0;

	// Enemy behavior tutorial: time left before a finished task opens its popup (so the alert icon can be
	// seen first), whether the enemy has been aware yet in the hide task, and how long it has
	// been out of sight.
	float tutorial_behavior_popup_delay_ms = 0.f;
	bool tutorial_behavior_seen_aware = false;
	float tutorial_behavior_hidden_ms = 0.f;

	// Show each Stage 3 damage guide only once
	bool tutorial_stage3_contact_seen = false;
	bool tutorial_stage3_bullet_seen = false;
	float tutorial_stage3_lost_hp = 0.f;

	// Stage 5 upgrade result
	StatUpgradeType tutorial_stage5_choice = StatUpgradeType::COUNT; // COUNT = none yet
	float tutorial_stage5_before = 0.f;
	float tutorial_stage5_after = 0.f;

	// Remember the previous menu when opening restart confirmation.
	// This lets us return to the level-up screen if the player cancels.
	MenuState menu_before_restart = MenuState::None;

	// Robot 1 is selected by default since Robot 2 is not available yet.
	RobotType selected_robot = RobotType::Robot1;

	// Record the ability chosen from the reward menu.
	AbilityChoice selected_ability = AbilityChoice::None;
	bool choosing_starting_loadout = false;
	// Only tutorial practice uses a preview followed by the EQUIP button.
	AbilityChoice preview_ability = AbilityChoice::None;

	// Roll three distinct base abilities once when their reward is collected.
	// Keep them here so drawing or cancelling restart cannot reroll the offer.
	std::array<AbilityChoice, 3> ability_choices = {
		AbilityChoice::None,
		AbilityChoice::None,
		AbilityChoice::None
	};

	// Offer all five base abilities during the structure tutorial.
	inline static constexpr std::array<AbilityChoice, 5> tutorial_ability_choices = {
		AbilityChoice::Shield,
		AbilityChoice::Rage,
		AbilityChoice::BigBullet,
		AbilityChoice::Shockwave,
		AbilityChoice::FireZone
	};

	bool is_tutorial_ability_reward() const {
		return tutorial_stage == TutorialStage::Stage6 &&
			tutorial_task == TutorialTask::Stage6CollectReward;
	}

	// Check whether the player is in the Room 2 trial
	bool is_tutorial_ability_trial() const {
		return tutorial_stage == TutorialStage::Stage6 &&
			tutorial_task == TutorialTask::Stage6AbilityCombat;
	}

	// Both tutorial menus offer all five abilities
	bool uses_tutorial_ability_choices() const {
		return is_tutorial_ability_reward() ||
			is_tutorial_ability_trial();
	}

	size_t ability_offer_count() const {
		return uses_tutorial_ability_choices()
			? tutorial_ability_choices.size()
			: ability_choices.size();
	}

	AbilityChoice ability_offer_at(size_t index) const {
		return uses_tutorial_ability_choices()
			? tutorial_ability_choices[index]
			: ability_choices[index];
	}

	// Share the original card layout between rendering and mouse input.
	float ability_offer_card_width() const {
		return uses_tutorial_ability_choices() ? 270.f : 350.f;
	}

	float ability_offer_card_x(size_t index) const {
		const float spacing =
			uses_tutorial_ability_choices() ? 290.f : 370.f;

		return window_width_px / 2.f +
			(float(index) - (float(ability_offer_count()) - 1.f) / 2.f)
			* spacing;
	}

	// The stat upgrades offered on the level-up menu, left to right.
	// COUNT means an empty card. All empty means not rolled yet: the
	// StatUpgradeSystem rolls them once when the menu opens, and they are
	// cleared after each pick. Both drawing and clicking read this, so they
	// always agree, and cancelling restart cannot reroll the offer.
	StatUpgradeChoices stat_choices = [] {
		StatUpgradeChoices choices;
		choices.fill(StatUpgradeType::COUNT);
		return choices;
	}();

	size_t stat_offer_count() const {
		return tutorial_stage != TutorialStage::Inactive
			? stat_choices.size()
			: 3;
	}
};

// A timer associated with a dying player before the game restarts
struct DeathTimer
{
	float counter_ms = 3000;
};

// Single Vertex Buffer element for non-textured meshes
struct ColoredVertex
{
	vec3 position;
	vec3 color;
};

// Single Vertex Buffer element for textured sprites (textured.vs.glsl)
struct TexturedVertex
{
	vec3 position;
	vec2 texcoord;
};

// Reserved for future OBJ-based assets.
#if 0
#include <string>
#include <vector>

struct Mesh
{
	static bool loadFromOBJFile(std::string obj_path, std::vector<ColoredVertex>& out_vertices, std::vector<uint16_t>& out_vertex_indices, vec2& out_size);
	vec2 original_size = { 1, 1 };
	std::vector<ColoredVertex> vertices;
	std::vector<uint16_t> vertex_indices;
};
#endif

/**
 * The following enumerators represent global identifiers refering to graphic
 * assets. For example TEXTURE_ASSET_ID are the identifiers of each texture
 * currently supported by the system.
 *
 * So, instead of referring to a game asset directly, the game logic just
 * uses these enumerators and the RenderRequest struct to inform the renderer
 * how to structure the next draw command.
 *
 * There are 2 reasons for this:
 *
 * First, game assets such as textures and meshes are large and should not be
 * copied around as this wastes memory and runtime. Thus separating the data
 * from its representation makes the system faster.
 *
 * Second, it is good practice to decouple the game logic from the render logic.
 * Imagine, for example, changing from OpenGL to Vulkan, if the game logic
 * depends on OpenGL semantics it will be much harder to do the switch than if
 * the renderer encapsulates all asset data and the game logic is agnostic to it.
 *
 * The final value in each enumeration is both a way to keep track of how many
 * enums there are, and as a default value to represent uninitialized fields.
 */

enum class TEXTURE_ASSET_ID {
	// Keep the texture path array in the same order as this enum.
	// Animation sequences must remain contiguous.

	// Common: Player idle sprite.
	PLAYER = 0,

	// Food theme: Basic enemy (Burger) idle.
	ENEMY_BASIC,

	// Food theme: Ranged enemy (Soda) base frame.
	ENEMY_RANGED,

	// Common: Player running animation.
	PLAYER_RUN_01,
	PLAYER_RUN_02,
	PLAYER_RUN_03,
	PLAYER_RUN_04,
	PLAYER_RUN_05,
	PLAYER_RUN_06,
	PLAYER_RUN_07,

	// Food theme: Cheese floor.
	FLOOR_SAND,

	// Classic theme: Steel floor and wall tiles.
	FLOOR_STEEL,
	WALL_BLOCK,

	// Classic theme: Straight wall tiles.
	WALL_STRAIGHT_H,
	WALL_STRAIGHT_V,

	// Classic theme: Wall corner tiles.
	WALL_CORNER_NW,
	WALL_CORNER_NE,
	WALL_CORNER_SE,
	WALL_CORNER_SW,

	// Classic theme: Map boundary edges.
	BOUNDARY_N,
	BOUNDARY_E,
	BOUNDARY_S,
	BOUNDARY_W,

	// Classic theme: Map boundary corners.
	BOUNDARY_CORNER_NW,
	BOUNDARY_CORNER_NE,
	BOUNDARY_CORNER_SE,
	BOUNDARY_CORNER_SW,

	// Common: Gun animation.
	BLASTER_IDLE,
	BLASTER_HOLD,
	BLASTER_FIRE_01,
	BLASTER_FIRE_02,
	BLASTER_FIRE_03,
	BLASTER_RECOVER,

	// Food theme: Player portrait.
	PLAYER_AVATAR,

	// Food theme: Burger running animation.
	ENEMY_BASIC_RUN_01,
	ENEMY_BASIC_RUN_02,
	ENEMY_BASIC_RUN_03,
	ENEMY_BASIC_RUN_04,
	ENEMY_BASIC_RUN_05,
	ENEMY_BASIC_RUN_06,

	// Food theme: Soda animation frames.
	ENEMY_RANGED_RUN_02,
	ENEMY_RANGED_RUN_03,
	ENEMY_RANGED_RUN_05,

	// Classic theme: Boss fallback sprite.
	BOSS_IDLE,

	// Classic theme: Structure exteriors.
	STRUCTURE_DEFENSE_BUNKER,
	STRUCTURE_REACTOR_HUB,
	STRUCTURE_COMMAND_CORE,

	// Food theme: Onion Dasher idle and running animation.
	ENEMY_DASHER,
	ENEMY_DASHER_RUN_01,
	ENEMY_DASHER_RUN_02,
	ENEMY_DASHER_RUN_03,
	ENEMY_DASHER_RUN_04,
	ENEMY_DASHER_RUN_05,
	ENEMY_DASHER_RUN_06,

	// Classic theme: Boss pillar.
	BOSS_PILLAR,

	// Food theme: Start menu background.
	UI_START_MENU,

	// Food theme: Preparation menu assets.
	UI_PANEL_WOOD,
	UI_PANEL_BROWSER,
	UI_BUTTON_GREEN,
	UI_ROBOT_CARD,

	// Food theme: Level-up panel and stat cards.
	UI_LEVEL_UP_PANEL,
	UI_UPGRADE_HEALTH,
	UI_UPGRADE_DAMAGE,
	UI_UPGRADE_SPEED,

	// Food theme: Health and experience HUD panel.
	UI_HUD_PANEL,

	// Food theme: Health bar frames (0-10).
	UI_HUD_HP_00,
	UI_HUD_HP_01,
	UI_HUD_HP_02,
	UI_HUD_HP_03,
	UI_HUD_HP_04,
	UI_HUD_HP_05,
	UI_HUD_HP_06,
	UI_HUD_HP_07,
	UI_HUD_HP_08,
	UI_HUD_HP_09,
	UI_HUD_HP_10,

	// Food theme: Experience bar frames (0-10).
	UI_HUD_XP_00,
	UI_HUD_XP_01,
	UI_HUD_XP_02,
	UI_HUD_XP_03,
	UI_HUD_XP_04,
	UI_HUD_XP_05,
	UI_HUD_XP_06,
	UI_HUD_XP_07,
	UI_HUD_XP_08,
	UI_HUD_XP_09,
	UI_HUD_XP_10,

	// Food theme: Tomato projectiles.
	BULLET_TOMATO_GREEN,
	BULLET_TOMATO_RED,
	BULLET_TOMATO_YELLOW,

	// Common: Dialogs and information panels.
	UI_DIALOG_PANEL,
	UI_DIALOG_BUTTON,
	UI_FPS_PANEL,
	UI_COUNTDOWN_PANEL,

	// Food theme: Additional stat upgrade icons.
	UI_UPGRADE_BULLET_SPEED,
	UI_UPGRADE_HEALTH_REGEN,
	UI_UPGRADE_FIRE_RATE,
	UI_UPGRADE_BULLET_SIZE,
	UI_UPGRADE_PIERCE,

	// Classic theme: Basic enemy idle and running animation.
	CLASSIC_BASIC,
	CLASSIC_BASIC_RUN_01,
	CLASSIC_BASIC_RUN_02,
	CLASSIC_BASIC_RUN_03,
	CLASSIC_BASIC_RUN_04,
	CLASSIC_BASIC_RUN_05,
	CLASSIC_BASIC_RUN_06,

	// Classic theme: Dasher idle and running animation.
	CLASSIC_DASHER,
	CLASSIC_DASHER_RUN_01,
	CLASSIC_DASHER_RUN_02,
	CLASSIC_DASHER_RUN_03,
	CLASSIC_DASHER_RUN_04,
	CLASSIC_DASHER_RUN_05,
	CLASSIC_DASHER_RUN_06,
	CLASSIC_DASHER_RUN_07,
	CLASSIC_DASHER_RUN_08,

	// Classic theme: Ranged enemy firing animation.
	CLASSIC_RANGED,
	CLASSIC_RANGED_RECOIL,
	CLASSIC_RANGED_RECOVER,

	// Classic theme: Sand floor.
	CLASSIC_FLOOR_SAND,

	// Classic theme: Player portrait.
	CLASSIC_PLAYER_AVATAR,

	// Food theme: Map boundaries.
	FOOD_BOUNDARY_HORIZONTAL,
	FOOD_BOUNDARY_VERTICAL,

	// Classic theme: Stat upgrade icons.
	CLASSIC_UPGRADE_HEALTH,
	CLASSIC_UPGRADE_DAMAGE,
	CLASSIC_UPGRADE_MOVE_SPEED,
	CLASSIC_UPGRADE_BULLET_SPEED,
	CLASSIC_UPGRADE_HEALTH_REGEN,
	CLASSIC_UPGRADE_FIRE_RATE,
	CLASSIC_UPGRADE_BULLET_SIZE,
	CLASSIC_UPGRADE_PIERCE,

	// Classic theme: Base ability icons.
	CLASSIC_ABILITY_SHIELD,
	CLASSIC_ABILITY_RAGE,
	CLASSIC_ABILITY_BIG_BULLET,
	CLASSIC_ABILITY_SHOCKWAVE,
	CLASSIC_ABILITY_FIRE_ZONE,

	// Classic theme: Shield upgrades.
	CLASSIC_SHIELD_POWER,
	CLASSIC_SHIELD_REFLECTION,
	CLASSIC_SHIELD_RECOVERY,

	// Classic theme: Rage upgrades.
	CLASSIC_RAGE_ENDLESS,
	CLASSIC_RAGE_FRENZY,
	CLASSIC_RAGE_LAST_STAND,

	// Classic theme: Big Bullet upgrades.
	CLASSIC_BIG_BULLET_HEAVY,
	CLASSIC_BIG_BULLET_MAGAZINE,
	CLASSIC_BIG_BULLET_DOUBLE_SHOT,

	// Classic theme: Shockwave upgrades.
	CLASSIC_SHOCKWAVE_BULLET_CLEAR,
	CLASSIC_SHOCKWAVE_EPICENTER,
	CLASSIC_SHOCKWAVE_AFTERSHOCK,

	// Classic theme: Fire Zone upgrades.
	CLASSIC_FIRE_ZONE_SLOW_BURN,
	CLASSIC_FIRE_ZONE_REKINDLE,
	CLASSIC_FIRE_ZONE_WILDFIRE,

	// Food theme: Structure exteriors.
	FOOD_STRUCTURE_01,
	FOOD_STRUCTURE_02,
	FOOD_STRUCTURE_03,

	// Food theme: Burger Boss body frames.
	FOOD_BOSS_01,
	FOOD_BOSS_02,
	FOOD_BOSS_03,
	FOOD_BOSS_04,

	// Food theme: Boss cannon attachments.
	FOOD_BOSS_TUBE_01,
	FOOD_BOSS_TUBE_02,
	FOOD_BOSS_TUBE_03,
	FOOD_BOSS_TUBE_04,
	FOOD_BOSS_TUBE_05,

	// Food theme: Boss transition frames.
	FOOD_BOSS_BETWEEN_01_02,
	FOOD_BOSS_BETWEEN_02_03,
	FOOD_BOSS_BETWEEN_03_04,
	FOOD_BOSS_BETWEEN_04_01,

	// Classic theme: Boss cannon attachment.
	CLASSIC_BOSS_TUBE,

	// Common: Machine Gun animation and pickup.
	WEAPON_MACHINE_GUN_IDLE,
	WEAPON_MACHINE_GUN_FIRE_03,
	WEAPON_MACHINE_GUN_FIRE_02,
	WEAPON_MACHINE_GUN_FIRE_01,
	WEAPON_MACHINE_GUN_RECOVER,
	WEAPON_MACHINE_GUN_PICKUP,

	// Common: Shotgun animation and pickup.
	WEAPON_SHOTGUN_IDLE,
	WEAPON_SHOTGUN_FIRE_03,
	WEAPON_SHOTGUN_FIRE_02,
	WEAPON_SHOTGUN_FIRE_01,
	WEAPON_SHOTGUN_RECOVER,
	WEAPON_SHOTGUN_PICKUP,

	// Common: Sniper animation and pickup.
	WEAPON_SNIPER_IDLE,
	WEAPON_SNIPER_FIRE_03,
	WEAPON_SNIPER_FIRE_02,
	WEAPON_SNIPER_FIRE_01,
	WEAPON_SNIPER_RECOVER,
	WEAPON_SNIPER_PICKUP,

	// Common: Cannon animation and pickup.
	WEAPON_CANNON_IDLE,
	WEAPON_CANNON_FIRE_03,
	WEAPON_CANNON_FIRE_02,
	WEAPON_CANNON_FIRE_01,
	WEAPON_CANNON_RECOVER,
	WEAPON_CANNON_PICKUP,

	// Common: Sprayer animation and pickup.
	WEAPON_SPRAYER_IDLE,
	WEAPON_SPRAYER_FIRE_03,
	WEAPON_SPRAYER_FIRE_02,
	WEAPON_SPRAYER_FIRE_01,
	WEAPON_SPRAYER_RECOVER,
	WEAPON_SPRAYER_PICKUP,

	// Classic theme: Shielder idle sprite.
	CLASSIC_SHIELDER_IDLE,

	// Classic theme: Shielder walking animation.
	CLASSIC_SHIELDER_WALK_01,
	CLASSIC_SHIELDER_WALK_02,
	CLASSIC_SHIELDER_WALK_03,
	CLASSIC_SHIELDER_WALK_04,
	CLASSIC_SHIELDER_WALK_05,
	CLASSIC_SHIELDER_WALK_06,
	CLASSIC_SHIELDER_WALK_07,
	CLASSIC_SHIELDER_WALK_08,

	// Classic theme: Sprayer body animation.
	CLASSIC_SPRAYER_BODY_IDLE,
	CLASSIC_SPRAYER_BODY_WALK_01,
	CLASSIC_SPRAYER_BODY_WALK_02,
	CLASSIC_SPRAYER_BODY_WALK_03,
	CLASSIC_SPRAYER_BODY_WALK_04,
	CLASSIC_SPRAYER_BODY_WALK_05,
	CLASSIC_SPRAYER_BODY_WALK_06,
	CLASSIC_SPRAYER_BODY_WALK_07,
	CLASSIC_SPRAYER_BODY_WALK_08,

	// Classic theme: Sprayer weapon animation.
	CLASSIC_SPRAYER_WEAPON_IDLE,
	CLASSIC_SPRAYER_WEAPON_FIRE,
	CLASSIC_SPRAYER_WEAPON_RECOVER,

	// Classic theme: Cannoneer body animation.
	CLASSIC_CANNONEER_BODY_IDLE,
	CLASSIC_CANNONEER_BODY_WALK_01,
	CLASSIC_CANNONEER_BODY_WALK_02,
	CLASSIC_CANNONEER_BODY_WALK_03,
	CLASSIC_CANNONEER_BODY_WALK_04,
	CLASSIC_CANNONEER_BODY_WALK_05,
	CLASSIC_CANNONEER_BODY_WALK_06,
	CLASSIC_CANNONEER_BODY_WALK_07,
	CLASSIC_CANNONEER_BODY_WALK_08,

	// Classic theme: Cannoneer weapon animation.
	CLASSIC_CANNONEER_WEAPON_IDLE,
	CLASSIC_CANNONEER_WEAPON_FIRE,
	CLASSIC_CANNONEER_WEAPON_RECOVER,

	// Classic theme: Sniper body animation.
	CLASSIC_SNIPER_BODY_IDLE,
	CLASSIC_SNIPER_BODY_WALK_01,
	CLASSIC_SNIPER_BODY_WALK_02,
	CLASSIC_SNIPER_BODY_WALK_03,
	CLASSIC_SNIPER_BODY_WALK_04,
	CLASSIC_SNIPER_BODY_WALK_05,
	CLASSIC_SNIPER_BODY_WALK_06,
	CLASSIC_SNIPER_BODY_WALK_07,
	CLASSIC_SNIPER_BODY_WALK_08,

	// Classic theme: Sniper weapon animation.
	CLASSIC_SNIPER_WEAPON_IDLE,
	CLASSIC_SNIPER_WEAPON_FIRE,
	CLASSIC_SNIPER_WEAPON_RECOVER,

	// Food theme: Croissant Shielder walking animation.
	FOOD_SHIELDER_WALK_01,
	FOOD_SHIELDER_WALK_02,
	FOOD_SHIELDER_WALK_03,
	FOOD_SHIELDER_WALK_04,
	FOOD_SHIELDER_WALK_05,
	FOOD_SHIELDER_WALK_06,
	FOOD_SHIELDER_WALK_07,
	FOOD_SHIELDER_WALK_08,
	FOOD_SHIELDER_WALK_09,
	FOOD_SHIELDER_WALK_10,

	// Food theme: Croissant Shielder dash animation.
	FOOD_SHIELDER_DASH_WINDUP,
	FOOD_SHIELDER_DASH_PRESS,
	FOOD_SHIELDER_DASH_LAUNCH,
	FOOD_SHIELDER_DASH_TRAVEL,
	FOOD_SHIELDER_DASH_BURST,
	FOOD_SHIELDER_DASH_RECOVER,

	// Food theme: Sushi Sniper body animation.
	FOOD_SNIPER_BODY_IDLE,
	FOOD_SNIPER_BODY_WALK_01,
	FOOD_SNIPER_BODY_WALK_02,
	FOOD_SNIPER_BODY_WALK_03,
	FOOD_SNIPER_BODY_WALK_04,
	FOOD_SNIPER_BODY_WALK_05,
	FOOD_SNIPER_BODY_WALK_06,
	FOOD_SNIPER_BODY_WALK_07,
	FOOD_SNIPER_BODY_WALK_08,
	FOOD_SNIPER_BODY_WALK_09,
	FOOD_SNIPER_BODY_WALK_10,
	FOOD_SNIPER_BODY_WALK_11,
	FOOD_SNIPER_BODY_WALK_12,
	FOOD_SNIPER_BODY_WALK_13,

	// Food theme: Sushi Sniper weapon arm.
	FOOD_SNIPER_ARM_IDLE,
	FOOD_SNIPER_ARM_FIRE,
	FOOD_SNIPER_ARM_RECOVER,

	// Food theme: Fry Cannoneer idle and rolling animation.
	FOOD_CANNONEER_IDLE,
	FOOD_CANNONEER_ROLL_01,
	FOOD_CANNONEER_ROLL_02,
	FOOD_CANNONEER_ROLL_03,
	FOOD_CANNONEER_ROLL_04,
	FOOD_CANNONEER_ROLL_05,
	FOOD_CANNONEER_ROLL_06,
	FOOD_CANNONEER_ROLL_07,
	FOOD_CANNONEER_ROLL_08,
	FOOD_CANNONEER_ROLL_09,
	FOOD_CANNONEER_ROLL_10,
	FOOD_CANNONEER_ROLL_11,
	FOOD_CANNONEER_ROLL_12,
	FOOD_CANNONEER_ROLL_13,
	FOOD_CANNONEER_ROLL_14,
	FOOD_CANNONEER_ROLL_15,
	FOOD_CANNONEER_ROLL_16,

	// Food theme: Cannoneer head firing animation.
	FOOD_CANNONEER_FIRE_HEAD_01,
	FOOD_CANNONEER_FIRE_HEAD_02,
	FOOD_CANNONEER_FIRE_HEAD_03,
	FOOD_CANNONEER_FIRE_HEAD_04,
	FOOD_CANNONEER_FIRE_HEAD_05,
	FOOD_CANNONEER_FIRE_HEAD_06,

	// Food theme: Cannoneer bottom firing animation.
	FOOD_CANNONEER_FIRE_BOTTOM_01,
	FOOD_CANNONEER_FIRE_BOTTOM_02,
	FOOD_CANNONEER_FIRE_BOTTOM_03,
	FOOD_CANNONEER_FIRE_BOTTOM_04,
	FOOD_CANNONEER_FIRE_BOTTOM_05,
	FOOD_CANNONEER_FIRE_BOTTOM_06,

	// Food theme: Donut Sprayer body animation.
	FOOD_SPRAYER_BODY_IDLE,
	FOOD_SPRAYER_BODY_WALK_01,
	FOOD_SPRAYER_BODY_WALK_02,
	FOOD_SPRAYER_BODY_WALK_03,
	FOOD_SPRAYER_BODY_WALK_04,
	FOOD_SPRAYER_BODY_WALK_05,
	FOOD_SPRAYER_BODY_WALK_06,
	FOOD_SPRAYER_BODY_WALK_07,
	FOOD_SPRAYER_BODY_WALK_08,
	FOOD_SPRAYER_BODY_WALK_09,
	FOOD_SPRAYER_BODY_WALK_10,
	FOOD_SPRAYER_BODY_WALK_11,
	FOOD_SPRAYER_BODY_WALK_12,
	FOOD_SPRAYER_BODY_WALK_13,

	// Food theme: Donut Sprayer fork animation.
	FOOD_SPRAYER_FORK_IDLE,
	FOOD_SPRAYER_FORK_FIRE_01,
	FOOD_SPRAYER_FORK_FIRE_02,
	FOOD_SPRAYER_FORK_FIRE_03,
	FOOD_SPRAYER_FORK_FIRE_04,
	FOOD_SPRAYER_FORK_FIRE_05,
	FOOD_SPRAYER_FORK_FIRE_06,

	// Food theme: Boss sauce pillars.
	FOOD_PILLAR_KETCHUP,
	FOOD_PILLAR_MUSTARD,
	FOOD_PILLAR_MAYO,
	FOOD_PILLAR_BBQ,

	// Classic theme: Boss body animation.
	CLASSIC_BOSS_BASE_01,
	CLASSIC_BOSS_BASE_02,
	CLASSIC_BOSS_BASE_03,
	CLASSIC_BOSS_BASE_04,

	// Common: Gun pickup sprite.
	WEAPON_GUN_PICKUP,

	// Food theme: Structure entrances.
	FOOD_ENTRANCE_KETCHUP,
	FOOD_ENTRANCE_CHEESE,

	// Food theme: Upgrade rewards.
	FOOD_DROP_BISCUIT,
	FOOD_DROP_SUSHI,

	// Food theme: Base ability icons.
	FOOD_ABILITY_SHIELD,
	FOOD_ABILITY_RAGE,
	FOOD_ABILITY_BIG_BULLET,
	FOOD_ABILITY_SHOCKWAVE,
	FOOD_ABILITY_FIRE_ZONE,

	// Food theme: Shield upgrade icons.
	FOOD_SHIELD_POWER,
	FOOD_SHIELD_REFLECTION,
	FOOD_SHIELD_RECOVERY,

	// Food theme: Rage upgrade icons.
	FOOD_RAGE_ENDLESS,
	FOOD_RAGE_FRENZY,
	FOOD_RAGE_LAST_STAND,

	// Food theme: Big Bullet upgrade icons.
	FOOD_BIG_BULLET_HEAVY,
	FOOD_BIG_BULLET_MAGAZINE,
	FOOD_BIG_BULLET_DOUBLE_SHOT,

	// Food theme: Shockwave upgrade icons.
	FOOD_SHOCKWAVE_BULLET_CLEAR,
	FOOD_SHOCKWAVE_EPICENTER,
	FOOD_SHOCKWAVE_AFTERSHOCK,

	// Food theme: Fire Zone upgrade icons.
	FOOD_FIRE_ZONE_SLOW_BURN,
	FOOD_FIRE_ZONE_REKINDLE,
	FOOD_FIRE_ZONE_WILDFIRE,

	// Total number of registered textures.
	TEXTURE_COUNT
};

const int texture_count = (int)TEXTURE_ASSET_ID::TEXTURE_COUNT;

enum class EFFECT_ASSET_ID {
	COLOURED = 0,
	CIRCLE = COLOURED + 1,
	RING = CIRCLE + 1,
	PARTICLE = RING + 1,
	TEXTURED = PARTICLE + 1,
	SCREEN = TEXTURED + 1,
	FIRE = SCREEN + 1,
	EFFECT_COUNT = FIRE + 1
};
const int effect_count = (int)EFFECT_ASSET_ID::EFFECT_COUNT;

enum class GEOMETRY_BUFFER_ID {
	SPRITE = 0,
	CIRCLE = SPRITE + 1,
	RECTANGLE = CIRCLE + 1,
	SCREEN_TRIANGLE = RECTANGLE + 1,
	GEOMETRY_COUNT = SCREEN_TRIANGLE + 1
};
const int geometry_count = (int)GEOMETRY_BUFFER_ID::GEOMETRY_COUNT;

struct RenderRequest {
	TEXTURE_ASSET_ID used_texture = TEXTURE_ASSET_ID::TEXTURE_COUNT;
	EFFECT_ASSET_ID used_effect = EFFECT_ASSET_ID::EFFECT_COUNT;
	GEOMETRY_BUFFER_ID used_geometry = GEOMETRY_BUFFER_ID::GEOMETRY_COUNT;
	int layer = 1;
};

// enemies, always add new basic enemy before Count and Boss
enum class EnemyType
{
	Basic = 0,
	Ranged = Basic + 1,
	Dasher = Ranged + 1,
	Shielder = Dasher + 1,
	Sprayer = Shielder + 1,
	Cannoneer = Sprayer + 1,
	Sniper = Cannoneer + 1,
	Boss = Sniper + 1,
	BossPillar = Boss + 1,
	Count = BossPillar + 1,
};

const int EnemyTypeCount = (int)EnemyType::Count;
const int BasicEnemyTypeCount = (int)EnemyType::Boss;

// Food artwork shared by the base enemies and M4 variants.
// Keep factories, animation, rendering and muzzle selection consistent.
inline bool is_burger_enemy_type(EnemyType type)
{
	return type == EnemyType::Basic ||
		type == EnemyType::Shielder;
}

inline bool is_soda_enemy_type(EnemyType type)
{
	return type == EnemyType::Ranged ||
		type == EnemyType::Sprayer ||
		type == EnemyType::Cannoneer ||
		type == EnemyType::Sniper;
}

// Existing visual multiplier for enemies without a dedicated drawing size.
constexpr float ENEMY_SPRITE_SCALE = 1.4f;

// Draw the base burger slightly larger than the player's sprite.
constexpr float BASIC_ENEMY_SPRITE_SIZE = 104.f;

// The onion uses its existing 105 x 105 drawing size directly.
constexpr float DASHER_SPRITE_SIZE = 105.f;

// Keep the base soda close to the burger's drawing size.
constexpr float RANGED_SPRITE_SIZE = 104.f;

// Restore M4's original 50-unit ranged sprite with its visual multiplier.
constexpr float CLASSIC_RANGED_DRAW_SCALE =
	(50.f * ENEMY_SPRITE_SCALE) / RANGED_SPRITE_SIZE;

// The symbol shown next to an enemy that has just noticed the player or lost track of them.
enum class AlertIcon { None, Exclamation, Question };

struct Enemy
{
	EnemyType type = EnemyType::Basic;

	// Current movement FSM state.
	std::size_t current_movement_state = 0;

	// Time spent in the current movement state.
	// M4 uses this to prevent rapid switching between movement states.
	float ms_in_current_movement_state = 0.f;

	// Current attack FSM state.
	std::size_t current_attack_state = 0;

	// XP awarded when this enemy is defeated.
	int xp_reward = 0;

	// How many of a bullet's remaining hits this enemy consumes.
	// Positive N: consume N hits.
	// Zero: consume no hits.
	// Negative: consume the whole bullet, including unlimited-pierce bullets.
	int projectile_consumption = 1;

	// Each enemy keeps its own animation progress.
	float run_timer_ms = 0.f;
	int run_frame = 0;

	float fire_timer_ms = 0.f;

	// Remember which end of the Fry Cannoneer is firing.
	bool cannoneer_fire_from_head = false;

	// Highlight this enemy's HP after taking damage in the tutorial.
	float tutorial_hp_highlight_ms = 0.f;


	// Within this many units, with a clear line of sight, the enemy chases the player. Otherwise it
	// flocks with boids steering.
	float sight_radius = 400.f;

	// While above zero, the enemy acts as if it can see the player. Reset to player_vision_memory_ms
	// whenever it sees the player and whenever a bullet hits it, and it counts down while out of sight.
	float has_player_vision_ms = 0.f;
	static constexpr float player_vision_memory_ms = 3000.f;

	// Whether has_player_vision_ms was above zero last frame, to spot changes. A '!' shows when it goes
	// from unaware to aware (once, until the vision runs out) and a '?' when it runs out.
	bool was_aware_of_player = false;
	AlertIcon alert_icon = AlertIcon::None;
	float alert_icon_ms = 0.f;
	static constexpr float alert_icon_duration_ms = 1000.f;
};

// Boid types. Each type's steering params are defined in boids.cpp; add an entry there
// for every id added here.
enum class BoidType
{
	Swarm,
	Count,
};
constexpr std::size_t BoidTypeCount = static_cast<std::size_t>(BoidType::Count);

// Makes the entity a boid of `type` (see boids.hpp). Movement FSM states opt in to flocking
// by calling AISystem::flock (or AISystem::chaseWithBoids, which flocks until the enemy is aware
// of the player).
struct Boid
{
	BoidType type = BoidType::Swarm;
};

// Matches the state order of the boss attack FSM.
enum class AttackType
{
	Burst,
	GuidedMissile,
	BurstRetract,
	Orbit,
	OrbitEntry,
	Overload,
	// Melee
};

struct BossBehavior
{
	float spawn_cooldown_ms = 10000.f;
	float projectile_timer_ms = 0.f;
	float spawn_timer_ms = 0.f;

	// Burst attack state
	std::optional<float> projectile_cooldown_ms;
	int bursts_remaining = 0;
	float burst_timer_ms = 0.f;

	// Guided missile attack state
	float missile_cooldown_ms = 0.f;

	float attack_phase_elapsed_ms = 0.f;
	float attack_phase_start_hp = 0.f;
	bool empowered = false;
	bool pillars_ready_for_phase = false;
	static constexpr int pillar_count = 4;
	std::array<std::optional<Entity>, pillar_count> pillars{};
	float pillar_fire_cooldown_ms = 0.f;
	float pillar_spiral_degrees = 0.f;
	std::size_t next_pillar_index = 0;
	std::optional<Entity> orbit_warning_pillar;
	float orbit_pillar_warning_ms = 0.f;

	// Track the boss's idle animation.
	float visual_timer_ms = 0.f;
	int visual_frame = 0;

	// Food Planet's visual-only tube deployment progress.
	float food_straight_extension = 0.f;
	float food_angled_extension = 0.f;
	float food_launcher_extension = 0.f;

	// Deployment progress of the four rotating wall cannons.
	float food_wall_extension = 0.f;

	// Independent deployment progress for Classic's rotating cannons.
	float classic_wall_extension = 0.f;

	// Classic boss modular fan and tracking launcher.
	float classic_fan_extension = 0.f;
	float classic_launcher_extension = 0.f;

	// Keep the fan aligned with the current attack and fired volley.
	float classic_fan_aim = 0.f;
	float classic_fan_spacing_degrees = 18.f;

	// Synchronize the wall cannons with the actual AI attack.
	float wall_visual_angle = 0.f;
	bool wall_visual_deploy = false;

	// Only play the firing effect when a missile is created.
	float tracking_fire_timer_ms = 0.f;

	// Play the radial cannon flashes when the boss fires a burst.
	float burst_fire_timer_ms = 0.f;

	// Deploy the cannons at the end of the invulnerable switch to spread.
	static constexpr float cannon_deploy_duration_ms = 650.f;
	static constexpr float spread_switch_duration_ms = 2000.f;
	float spread_entry_remaining_ms = cannon_deploy_duration_ms;

	// Return to center while the cannons retract and the collider is detached.
	float burst_retract_elapsed_ms = 0.f;
	float next_wall_volley_ms = 0.f;
	vec2 return_start = { 0.f, 0.f };
	Collider return_collider{};

	float orbit_entry_remaining_ms = 0.f;
	float orbit_angle = 0.f;
	float orbit_fire_cooldown_ms = 0.f;

	static constexpr float overload_link_width = 18.f;
	float overload_radius = 0.f;
	float overload_entry_remaining_ms = 0.f;
	float overload_remaining_ms = 0.f;
	std::size_t overload_volley_index = 0;
	vec2 overload_player_start = { 0.f, 0.f };
	vec2 overload_player_destination = { 0.f, 0.f };

	vec2 clamp_overload_offset(vec2 offset, float margin) const
	{
		const float distance = std::abs(offset.x) + std::abs(offset.y);
		const float limit = std::max(0.f, overload_radius - margin);
		return distance > limit ? offset * (limit / distance) : offset;
	}

	bool holds_position(AttackType attack) const
	{
		// if (attack == AttackType::Melee) return true;
		return attack == AttackType::GuidedMissile || attack == AttackType::Orbit ||
			attack == AttackType::OrbitEntry || attack == AttackType::Overload ||
			(attack == AttackType::Burst && spread_entry_remaining_ms > 0.f);
	}

	bool is_invulnerable(AttackType attack) const
	{
		return attack == AttackType::BurstRetract || attack == AttackType::OrbitEntry || attack == AttackType::Overload ||
			(attack == AttackType::Burst && spread_entry_remaining_ms > 0.f);
	}

	/*
	// Play a short claw-swing animation whenever the boss hits the player.
	float melee_hit_anim_ms = 0.f;

	// Keep track of the boss's melee attack.
	float melee_attack_cooldown_ms = 0.f;
	bool melee_hit_applied = false;
	*/
};

// State for dasher enemies. Timers are counted down by the dasher's FSM actions.
struct DasherBehavior
{
	float dash_remaining_ms = 0.f;
	float flee_remaining_ms = 0.f;
	// Direction of the dash, aimed at the player while the dasher slows down.
	vec2 dash_direction = { 1.f, 0.f };
};

struct GuidedMissile
{
	Entity target;
	float tracking_speed;
	float lifetime = 0.f;
	bool heading_locked = false;
};

struct ParticleEmitter {
	float spawnRate = 80.0f;
	float spawnTimer = 0.0f;

	float spawnOffset = 15.0f;

	bool active = true;
};

struct Particle {
	float age = 0.0f;
	float lifetime = 1.5f;
	float drag = 1.2f;

	float startRadius = 4.0f;
	float endRadius = 16.0f;

	float startOpacity = 0.5f;
	// Soft smoke by default; jam droplets use a much firmer edge.
	float edge_softness = 0.9f;

	// A non-square aspect makes an elliptical jam blob.
	vec2 aspect = { 1.f, 1.f };
};
