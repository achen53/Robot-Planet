#pragma once
#include <vector>

#include "tiny_ecs.hpp"
#include "components.hpp"

class ECSRegistry
{
	// Callbacks to remove a particular or all entities in the system
	std::vector<ContainerInterface*> registry_list;

public:
	// Manually created list of all components this game has
	ComponentContainer<DeathTimer> deathTimers;
	ComponentContainer<Motion> motions;
	ComponentContainer<Collision> collisions;
	ComponentContainer<Player> players;
	ComponentContainer<Wall> walls;
	ComponentContainer<UpgradeDrop> upgradeDrops;
	ComponentContainer<AreaState> areaStates;
	ComponentContainer<Teleporter> teleporters;
	ComponentContainer<Stats> stats;
	ComponentContainer<Health> healths;
	ComponentContainer<HitFlash> hitFlashes;
	#if 0 // Reserved for future OBJ-based assets.
	ComponentContainer<Mesh*> meshPtrs;
	#endif
	ComponentContainer<RenderRequest> renderRequests;
	ComponentContainer<ScreenState> screenStates;
	ComponentContainer<Projectile> projectiles;
	ComponentContainer<Collider> colliders;
	ComponentContainer<Weapon> weapons; // added weapons
	ComponentContainer<WeaponInventory> weaponInventories; // list of weapon entities an entity carries
	ComponentContainer<WeaponPickup> weaponPickups; // weapons on the ground
	ComponentContainer<vec3> colors;
	ComponentContainer<PlayerInvulnTo> player_invuln_to;

	ComponentContainer<Shockwave> shockwaves;
	ComponentContainer<FireZone> fireZones;
	ComponentContainer<Knockback> knockbacks;

	// Specific abilities
	ComponentContainer<ShieldAbility> shieldAbilities;
	ComponentContainer<RageAbility> rageAbilities;
	ComponentContainer<BigBulletAbility> bigBulletAbilities;
	ComponentContainer<ShockwaveAbility> shockwaveAbilities;
	ComponentContainer<FireZoneAbility> fireZoneAbilities;

	// All enemies reference
	ComponentContainer<Enemy> enemies;
	ComponentContainer<BossBehavior> bossBehaviours;
	ComponentContainer<DasherBehavior> dasherBehaviours;
	ComponentContainer<Boid> boids;

	ComponentContainer<GuidedMissile> guidedMissiles;

	ComponentContainer<Particle> particles;
	ComponentContainer<ParticleEmitter> particleEmitters;

	// constructor that adds all containers for looping over them
	// IMPORTANT: Don't forget to add any newly added containers!
	ECSRegistry()
	{
		registry_list.push_back(&deathTimers);
		registry_list.push_back(&motions);
		registry_list.push_back(&collisions);
		registry_list.push_back(&players);
		registry_list.push_back(&walls);
		registry_list.push_back(&upgradeDrops);
		registry_list.push_back(&areaStates);
		registry_list.push_back(&teleporters);
		registry_list.push_back(&stats);
		registry_list.push_back(&healths);
		registry_list.push_back(&hitFlashes);
		#if 0 // Reserved for future OBJ-based assets.
		registry_list.push_back(&meshPtrs);
		#endif
		registry_list.push_back(&renderRequests);
		registry_list.push_back(&screenStates);
		registry_list.push_back(&projectiles);
		registry_list.push_back(&colliders);
		registry_list.push_back(&weapons);
		registry_list.push_back(&weaponInventories);
		registry_list.push_back(&weaponPickups);
		registry_list.push_back(&colors);
		registry_list.push_back(&player_invuln_to);

		// Specific ability type
		registry_list.push_back(&shieldAbilities);
		registry_list.push_back(&rageAbilities);
		registry_list.push_back(&bigBulletAbilities);
		registry_list.push_back(&shockwaveAbilities);
		registry_list.push_back(&fireZoneAbilities);

		registry_list.push_back(&shockwaves);
		registry_list.push_back(&fireZones);
		registry_list.push_back(&knockbacks);

		// Enemies
		registry_list.push_back(&enemies);
		registry_list.push_back(&bossBehaviours);
		registry_list.push_back(&dasherBehaviours);
		registry_list.push_back(&boids);
		registry_list.push_back(&guidedMissiles);

		registry_list.push_back(&particles);
		registry_list.push_back(&particleEmitters);

	}

	// Clear all components during application shutdown.
	void clear_all_components() {
		for (ContainerInterface* reg : registry_list)
			reg->clear();
	}

	// Clear gameplay components while preserving the screen state.
	void clear_run_components() {
		for (ContainerInterface* reg : registry_list) {
			if (reg != &screenStates)
				reg->clear();
		}
	}

	void list_all_components() {
		printf("Debug info on all registry entries:\n");
		for (ContainerInterface* reg : registry_list)
			if (reg->size() > 0)
				printf("%4d components of type %s\n", (int)reg->size(), typeid(*reg).name());
	}

	void list_all_components_of(Entity e) {
		printf("Debug info on components of entity %u:\n", (unsigned int)e);
		for (ContainerInterface* reg : registry_list)
			if (reg->has(e))
				printf("type %s\n", typeid(*reg).name());
	}

	void remove_all_components_of(Entity e) {
		for (ContainerInterface* reg : registry_list)
			reg->remove(e);
	}
};

extern ECSRegistry registry;
