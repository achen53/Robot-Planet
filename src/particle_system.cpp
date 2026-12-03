#include "particle_system.hpp"
#include "visual_theme.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <tiny_ecs_registry.hpp>

ParticleSystem particle_system;

static std::mt19937 rng(std::random_device{}());

static float randomFloat(float min, float max) {
	std::uniform_real_distribution<float> dist(min, max);
	return dist(rng);
}

static glm::vec2 randomDirection() {
	float angle = randomFloat(0.0f, 6.2831853f);

	return glm::vec2(
		std::cos(angle),
		std::sin(angle)
	);
}

void ParticleSystem::spawnParticle(const glm::vec2& position, const glm::vec2& direction) {

	Entity e = Entity();
	Particle& p = registry.particles.emplace(e);
	Motion& motion = registry.motions.emplace(e);

	// Slightly randomize spawn position
	motion.position = position + randomDirection() * randomFloat(0.0f, 3.0f);

	// Smoke initially travels backward
	motion.velocity = -direction * randomFloat(10.0f, 20.0f) + randomDirection() * randomFloat(0.0f, 5.0f);

	p.age = 0.0f;
	p.lifetime = randomFloat(0.6f, 1.1f);

	p.startRadius = randomFloat(3.0f, 5.0f);
	p.endRadius = randomFloat(8.0f, 12.0f);

	p.startOpacity = randomFloat(0.6f, 0.85f);
	motion.scale = vec2(2.f * p.startRadius) * p.aspect;

	registry.renderRequests.insert(
		e,
		{
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::PARTICLE,
			GEOMETRY_BUFFER_ID::SPRITE
		});

	float shade = randomFloat(0.08f, 0.22f);
	registry.colors.insert(e, { shade, shade, shade });
}

void ParticleSystem::emit(
	ParticleEmitter& emitter,
	glm::vec2 position,
	glm::vec2 direction,
	float dt
) {
	if (!emitter.active || emitter.spawnRate <= 0.0f)
		return;

	float maxDt = 0.1f;
	emitter.spawnTimer += std::min(dt, maxDt);

	float interval = 1.0f / emitter.spawnRate;
	int maxSpawnsPerCall = 8;
	int spawned = 0;

	while (emitter.spawnTimer >= interval && spawned < maxSpawnsPerCall) {
		emitter.spawnTimer -= interval;
		spawnParticle(position - direction * emitter.spawnOffset, direction);
		spawned++;
	}

	if (emitter.spawnTimer >= interval)
		emitter.spawnTimer = 0.0f;
}

void ParticleSystem::updateEmitters(float elapsed_ms) {
	for (auto& entity : registry.particleEmitters.entities) {
		ParticleEmitter& emitter = registry.particleEmitters.get(entity);
		Motion& motion = registry.motions.get(entity);

		float speed = glm::length(motion.velocity);

		if (speed < 0.001f) continue;

		glm::vec2 direction = motion.velocity / speed;

		float dt = elapsed_ms / 1000.f;
		emit(emitter, motion.position, direction, dt);
	}
}

void ParticleSystem::step(float elapsed_ms)
{
	// Reuse the removal buffer without reallocating memory.
	to_remove.clear();

	const float dt = std::max(0.f, elapsed_ms) / 1000.f;

	for (auto& entity : registry.particles.entities) {
		Particle& p = registry.particles.get(entity);
		Motion& motion = registry.motions.get(entity);

		p.age += dt;

		motion.position += motion.velocity * dt;
		motion.velocity *= std::exp(-p.drag * dt);

		// The sprite spans -0.5 to 0.5, so scale is its diameter.
		const float progress = glm::clamp(
			p.age / std::max(p.lifetime, 0.0001f),
			0.f, 1.f);

		const float radius = glm::mix(
			p.startRadius, p.endRadius, progress);

		motion.scale = vec2(2.f * radius) * p.aspect;

		if (p.age >= p.lifetime)
			to_remove.push_back(entity);
	}

	// Remove expired particles and all associated components.
	for (const auto& entity : to_remove)
		registry.remove_all_components_of(entity);

	to_remove.clear();
}

void ParticleSystem::projectileImpact(Entity projectile)
{
	if (!registry.projectiles.has(projectile) ||
		!registry.motions.has(projectile))
		return;

	// Creating particles can reallocate the Motion and Color containers.
	// Keep values rather than references to the projectile while spawning.
	const Motion source = registry.motions.get(projectile);

	// Classic uses the original M4 explosion effect.
	// Return before spawning the Food Planet jam particles.
	if (!visual_theme::isFoodPlanet()) {
		explode(source.position, 1.f);
		return;
	}

	const vec3 jam_color =
		registry.projectiles.get(projectile).jam_color;

	const float diameter = std::max(
		std::abs(source.scale.x),
		std::abs(source.scale.y));

	const float scale =
		std::clamp(diameter / 12.f, 0.65f, 2.5f);

	const float speed = glm::length(source.velocity);
	const vec2 incoming = speed > 0.0001f
		? source.velocity / speed
		: vec2(1.f, 0.f);

	const auto spawn_drop = [&](
		vec2 offset,
		vec2 velocity,
		float radius,
		float end_radius,
		float lifetime,
		float drag,
		vec2 aspect,
		float angle)
		{
			Entity e;

			Particle& p = registry.particles.emplace(e);
			p.lifetime = lifetime;
			p.drag = drag;
			p.startRadius = radius;
			p.endRadius = end_radius;
			p.startOpacity = 0.95f;
			p.edge_softness = 0.08f;
			p.aspect = aspect;

			Motion& motion = registry.motions.emplace(e);
			motion.position = source.position + offset;
			motion.velocity = velocity;
			motion.angle = angle;
			motion.scale = vec2(2.f * p.startRadius) * p.aspect;

			registry.colors.insert(e, jam_color);

			registry.renderRequests.insert(e, {
				TEXTURE_ASSET_ID::TEXTURE_COUNT,
				EFFECT_ASSET_ID::PARTICLE,
				GEOMETRY_BUFFER_ID::SPRITE,
				11 // Above normal actors and the boss on layer 10.
				});
		};

	// Overlapping stationary blobs form the sticky centre.
	for (int i = 0; i < 5; ++i) {
		const vec2 offset = i == 0
			? vec2(0.f)
			: randomDirection() * randomFloat(2.f, 5.f) * scale;

		const float radius =
			(i == 0 ? 7.f : randomFloat(3.f, 5.f)) * scale;

		spawn_drop(
			offset,
			vec2(0.f),
			radius,
			radius * 1.12f,
			randomFloat(0.65f, 0.9f),
			0.f,
			{
				randomFloat(1.05f, 1.35f),
				randomFloat(0.7f, 0.95f)
			},
			randomFloat(0.f, 6.2831853f));
	}

	// Thick droplets spread outward and quickly settle.
	for (int i = 0; i < 8; ++i) {
		const vec2 direction = glm::normalize(
			randomDirection() + incoming * 0.3f);

		const float radius =
			randomFloat(1.5f, 3.f) * scale;

		spawn_drop(
			direction * randomFloat(1.f, 3.f) * scale,
			direction * randomFloat(25.f, 90.f) * scale,
			radius,
			radius * 0.65f,
			randomFloat(0.3f, 0.55f),
			randomFloat(10.f, 16.f),
			{ 1.35f, 0.85f },
			std::atan2(direction.y, direction.x));
	}
}

void ParticleSystem::explode(glm::vec2 position, float scale)
{
	const int sparkCount = 14;
	for (int i = 0; i < sparkCount; i++) {
		Entity e = Entity();
		Particle& p = registry.particles.emplace(e);
		Motion& motion = registry.motions.emplace(e);

		motion.position = position;
		motion.velocity = randomDirection() * randomFloat(80.f, 200.f) * scale;

		p.age = 0.f;
		p.lifetime = randomFloat(0.2f, 0.45f);
		p.drag = randomFloat(4.f, 6.f);
		p.startRadius = randomFloat(2.f, 4.f) * scale;
		p.endRadius = 1.f * scale;
		p.startOpacity = 1.0f;
		motion.scale = vec2(2.f * p.startRadius) * p.aspect;

		registry.renderRequests.insert(e, {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::PARTICLE,
			GEOMETRY_BUFFER_ID::SPRITE 
		});

		registry.colors.insert(e, { 1.0f, randomFloat(0.4f, 0.9f), 0.1f });
	}

	const int smokeCount = 5;
	for (int i = 0; i < smokeCount; i++) {
		Entity e = Entity();
		Particle& p = registry.particles.emplace(e);
		Motion& motion = registry.motions.emplace(e);

		motion.position = position + randomDirection() * randomFloat(0.f, 6.f) * scale;
		motion.velocity = randomDirection() * randomFloat(10.f, 35.f) * scale;

		p.age = 0.f;
		p.lifetime = randomFloat(0.5f, 0.9f);
		p.drag = 2.0f;
		p.startRadius = randomFloat(6.f, 9.f) * scale;
		p.endRadius = randomFloat(16.f, 24.f) * scale;
		p.startOpacity = 0.6f;
		motion.scale = vec2(2.f * p.startRadius) * p.aspect;

		registry.renderRequests.insert(e, {
			TEXTURE_ASSET_ID::TEXTURE_COUNT,
			EFFECT_ASSET_ID::PARTICLE,
			GEOMETRY_BUFFER_ID::SPRITE 
		});

		float shade = randomFloat(0.1f, 0.25f);
		registry.colors.insert(e, { shade, shade, shade });
	}
}