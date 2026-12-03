#pragma once
#include "common.hpp"
#include "tiny_ecs.hpp"

Entity createBasicEnemy(vec2 pos);
Entity createRangedEnemy(vec2 pos);
Entity createDasherEnemy(vec2 pos);
Entity createShielderEnemy(vec2 pos);
Entity createSprayerEnemy(vec2 pos);
Entity createCannoneerEnemy(vec2 pos);
Entity createSniperEnemy(vec2 pos);
Entity createBossEnemy(vec2 pos);
Entity createBossPillar(vec2 pos, float size, float max_health);