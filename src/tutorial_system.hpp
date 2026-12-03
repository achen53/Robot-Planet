#pragma once
#include <array>
#include "components.hpp"

class RenderSystem;

enum class TutorialUpdateResult {
	Running,
	CompletionInProgress,
	Finished
};

// Handle tutorial menu input
class TutorialSystem {
public:
    // Handle tutorial mouse clicks
    bool handleMouseClick(
        ScreenState& screen,
        double mouse_x,
        double mouse_y,
		Entity player,
		RenderSystem& renderer
    );

    // Handle tutorial keyboard input
    bool handleKey(
        ScreenState& screen,
        int key,
        int action,
		Entity player,
		RenderSystem& renderer
    );

	TutorialUpdateResult step(
		ScreenState& screen,
		Entity player,
		RenderSystem& renderer,
		float elapsed_ms
	);

	bool canPlayerShoot(const ScreenState& screen) const;

    // Count enemy kills for stage 2 and 3
    void onTutorialEnemyKilled(ScreenState& screen) const;

    // Restart Stage 4 after player death
    void startStage4(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Start or restart Stage 5
    void startStage5(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Start Structure practice
    void startStage6(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Reset the ability practice encounter in Structure 2
    void resetStage6AbilityTrial(
        ScreenState& screen,
        Entity player,
        RenderSystem& renderer
    );
    
    // Weapon practice
    void startWeaponPractice(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Enemy behavior practice (enemy alerts), which follows the Stage 3 combat practice
    void startEnemyBehavior(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Lowest y the player may reach in the current practice arena (the first stages leave room for
    // the instruction panel).
    static float playerMinY(const ScreenState& screen);

    static bool canSkip(const ScreenState& screen);
    static vec2 skipButtonCenter();
    static vec2 skipButtonSize();
    static vec2 weaponCardCenter(int index);
    static vec2 weaponEquipCenter();

    // Shared positions for tutorial gameplay and rendering
    static vec2 practiceCenter();
    static vec2 movementTarget();

private:

    void skipCurrentStage(
        ScreenState& screen,
        Entity player,
        RenderSystem& renderer
    );

    void equipPracticeWeapon(ScreenState& screen, Entity player);

    void finishWeaponPractice(
        ScreenState& screen, Entity player, RenderSystem& renderer
    );

    void startStage6NextStructure(
        ScreenState& screen,
        Entity player,
        RenderSystem& renderer
    );

	void updatePracticeArena(ScreenState& screen, Entity player);
	void startStage1(ScreenState& screen, Entity player, RenderSystem& renderer);
	void startStage2(ScreenState& screen, Entity player, RenderSystem& renderer);
    void startStage3(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Enemy behavior tasks: each rebuilds the arena for its task.
    void startBehaviorSight(ScreenState& screen, Entity player, RenderSystem& renderer);
    void startBehaviorShoot(ScreenState& screen, Entity player, RenderSystem& renderer);
    void startBehaviorHide(ScreenState& screen, Entity player, RenderSystem& renderer);
    void updateEnemyBehavior(ScreenState& screen, Entity player, RenderSystem& renderer, float elapsed_ms);
    void advanceBehaviorResult(ScreenState& screen, Entity player, RenderSystem& renderer);

    // Spawn 10 enemies for each Stage 4 wave
    void spawnStage4Wave();

    // Spawn Stage 5 enemies for either wave
    void spawnStage5Wave(bool second_wave);

    std::array<bool, 4> movement_done = {
        false, false, false, false
    };

    vec2 aim_start = { 0.f, 0.f };

};
