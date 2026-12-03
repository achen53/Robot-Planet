# Robot Planet stats before balance testing 1

Snapshot of `M4/balance-testing-1` at `b8030cf`. Values come from gameplay code for a normal run. Damage is per hit or projectile unless specified, distances and projectile widths are in world units, and rates are per second.

## Player stats and progression

| Stat | Start | Gain per upgrade | Upgrade cap | Stat at cap |
| --- | ---: | ---: | ---: | ---: |
| Max HP | 100 | +30 | 5 | 250 |
| Base damage | 10 | +2 | 5 | 20 |
| Move speed | 200 | +40 | 5 | 400 |
| Projectile speed | 400 | +80 | 5 | 800 |
| HP regeneration | 1 HP/s | +0.3 HP/s | 5 | 2.5 HP/s |
| Fire rate | 2 shots/s | +0.4 shots/s | 5 | 4 shots/s |
| Projectile width | 12 | +2.4 | 5 | 24 |
| Projectile hit budget | 1 | +1 | 2 | 3 |

The player starts at level 1 with a Gun and 0 XP. The first level-up costs 100 XP, and each subsequent one costs 50 more. Level caps are 5 at the start, 10 after Structure 1, and 15 after Structure 2. Health upgrades also heal by the amount of max HP gained. Column caps are for each stat individually.

Sources: [player setup](../src/world_init.cpp), [stat defaults and player level](../src/components.hpp), [upgrade application](../src/stat_upgrade_system.cpp), [XP and level caps](../src/world_system.cpp).

## Weapons

Each weapon multiplies the shooter's current damage, fire rate, projectile speed, width, and hit budget. Time between shots is `1 / effective fire rate`. For finite pierce, the hit budget is rounded down after multiplying and has a minimum of 1. Cannon has unlimited pierce. Each projectile can damage a given target once, and the target consumes its own hit budget cost. Shield Power adds its damage bonus before applying the weapon's damage multiplier. Active Rage modifies the shooter's fire rate and projectile speed.

| Weapon | Damage × | Rate × | Speed × | Width × | Pierce × | Projectiles per shot | Spread and recoil |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Gun | 1 | 1 | 1 | 1 | 1 | 1 | Straight |
| Machine Gun | 0.6 | 2 | 1.1 | 0.9 | 1 | 1 | Random aim error ±0.2 rad (±11.5°) |
| Shotgun | 0.4 | 0.55 | 0.9 | 0.8 | 0.9 | 6 | 0.3 rad (~17.2°) total fan, ±20% projectile speed jitter, 100 recoil |
| Sniper | 2 | 0.6 | 2 | 1 | 2 | 1 | Straight, 100 recoil |
| Cannon | 3.5 | 0.35 | 0.8 | 3 | Unlimited | 1 | Straight, 190 recoil |
| Sprayer | 0.4 | 0.45 | 0.7 | 1 | 1 | 7 | 1.3 rad (~74.5°) total fan, 100 recoil |

### What those multipliers mean for the player

| Weapon | Starting damage per projectile | Max-stat damage per projectile | Starting interval | Max-stat interval | Starting speed / width | Starting → max hit budget | Starting → max DPS |
| --- | ---: | ---: | ---: | ---: | --- | --- | ---: |
| Gun | 10 | 20 | 0.500 s | 0.250 s | 400 / 12 | 1 → 3 | 20 → 80 |
| Machine Gun | 6 | 12 | 0.250 s | 0.125 s | 440 / 10.8 | 1 → 3 | 24 → 96 |
| Shotgun | 4 | 8 | 0.909 s | 0.455 s | 360 / 9.6 | 1 → 2 | 26.4 → 105.6 |
| Sniper | 20 | 40 | 0.833 s | 0.417 s | 800 / 12 | 2 → 6 | 24 → 96 |
| Cannon | 35 | 70 | 1.429 s | 0.714 s | 320 / 36 | Unlimited | 24.5 → 98 |
| Sprayer | 4 | 8 | 1.111 s | 0.556 s | 280 / 12 | 1 → 3 | 25.2 → 100.8 |

DPS assumes continuous firing, every projectile hitting the same target, and no ability buffs. Max-stat speed and width are twice their starting values. Recoil is a velocity kick opposite the aim, applied once per shot. Weapon pickups are collected within 90 units. The player can carry two weapons with independent cooldowns. Swapping a ground weapon into a full inventory keeps that slot's current cooldown. A fresh weapon starts with a random 0.25–0.5 s initial cooldown.

Sources: [weapon definitions, firing, and inventory](../src/weapon_system.cpp), [weapon state](../src/components.hpp), [hit budgets and damage](../src/physics_system.cpp).

## Abilities and upgrades

### Shield

| Ability | Cooldown | Effect and scaling |
| --- | ---: | --- |
| Shield | 10 s | Gain 10% of max HP as shield, capped at 20% of max HP. Shield absorbs damage before HP. |
| Shield Power | 5 s | Gain 50% of max HP per cast, capped at 300% of max HP. Add 0.1 base weapon damage per point of current shield, before the weapon multiplier. |
| Shield Reflection | 5 s | Gain 30% of max HP per cast with no shield cap. Reflect 100% of absorbed damage back to the attributed enemy. |
| Shield Recovery | 5 s shared | Gain 50% of max HP at full health, scaling linearly to 100% at or below 40% HP. Shield cap is 300% of max HP. While shield remains, fire rate is ×1.3. Shift + right-click spends 2 shield per 1 HP healed, up to missing HP. |

### Rage

| Ability | Cooldown | Move speed | Fire rate / projectile speed | Duration and healing |
| --- | ---: | ---: | ---: | --- |
| Rage | 20 s | ×1.5 | ×1.5 / ×1.5 | 5 s, +0.5 s per active kill, 15 s total cap |
| Endless Rage | 20 s | ×2 | ×2 / ×2 | 5 s, +1 s per active kill, no duration cap |
| Frenzy | 20 s | ×1.5 | ×3 / ×3 | 5 s, +0.5 s per active kill, 15 s cap. Active kills heal 3% of max HP. |
| Last Stand | 20 s | ×1.5 | ×1.5 to ×4 for both | 5 s, +0.5 s per active kill, 15 s cap. Lifesteal starts at 2% and reaches 10% at or below 25% HP. |

Last Stand's fire rate, projectile speed, and lifesteal interpolate linearly from full HP to 25% HP. Lifesteal uses actual enemy HP removed, excluding excess damage on a killing blow. Rage does not directly multiply damage per projectile. Cooldown starts at activation, and active Rage blocks a recast.

### Big Bullet

Multipliers apply to the player's raw stats. Each projectile pierces without spending a finite hit budget and applies 190 recoil. A killing blow from a Big Bullet projectile refunds 0.5 s toward the next available cast or charge.

| Ability | Cooldown | Damage per projectile | Speed / width | Extra effects |
| --- | ---: | --- | --- | --- |
| Big Bullet | 10 s | ×2, 20 at start | ×0.8 / ×3 | One projectile |
| Heavy Shot | 5 s | ×4, 40 at start | ×0.8 / ×6 | One projectile |
| Magazine | 5 s per charge | ×2, 20 at start | ×0.8 / ×3 | Starts with three charges and recharges them sequentially. |
| Double Shot | 5 s | ×2 each, 40 total at start | ×0.8 / ×3 | Two shots 0.35 s apart using the same aim and projectile stats. All processed enemy kills heal 3% of max HP while equipped. |

### Shockwave

Each wave expands at 400 units/s. At level `L`, its radius and base knockback strength grow by `1 + 0.10 × (L - 1)`. Damage to a target at distance `d` is `min(target max HP, 100) × damage ratio × (1 - d / effective radius)`. Knockback uses the same distance falloff and divides by the target's mass. The base strength before those modifiers is 1,000. Each wave hits a target once and checks enemies with a knockback component, which excludes boss pillars.

| Ability | Cooldown | Level-1 radius | Damage ratio / max damage per wave | Extra effects |
| --- | ---: | ---: | --- | --- |
| Shockwave | 10 s | 200 | 50% / 50 | Cast at the player |
| Bullet Clear | 10 s | 120 | 50% / 50 | Clears enemy projectiles touched by the wave. Radius is 60% of base at every level. |
| Epicenter | 10 s | 200 | 75% / 75 | Cast at the cursor |
| Aftershock | 20 s | 200 | 55% / 55 | One wave on cast plus five more every 2 s for 10 s. Each starts at the player's position at the time it fires. |

### Fire Zone

All variants cast at the cursor. Radius is `base radius × (1 + 0.02 × (L - 1))`. Damage is flat per target. Burn ticks check each enemy's center against the current zone radius. A burn's visuals fade over 0.5 s after the final damage tick.

| Ability | Cooldown | Level-1 radius | Damage and effects |
| --- | ---: | ---: | --- |
| Fire Zone | 10 s | 160 | 20 on cast |
| Slow Burn | 10 s | 160 | Stationary zone, 15 damage once per second for three ticks, up to 45 per target |
| Rekindle | 10 s per charge | 240 | 20 on cast. Stores two casts and heals the player for 10% of max HP only if inside the radius at cast time. |
| Wildfire | 10 s | 160 | Follows the cursor at up to 400 units/s, dealing 10 damage once per second for four ticks, up to 40 per target |

Sources: [ability defaults](../src/components.hpp), [upgrade, activation, and timing logic](../src/ability_system.cpp), [Shockwave scaling](../src/world_init.cpp), [Shockwave hits and knockback](../src/physics_system.cpp), [shield absorption and lifesteal](../src/damage_system.cpp).

## Enemies

Values below are normal-run factory stats. Contact damage has a 0.5 s cooldown per enemy. Movement describes chase speed before special movement or knockback. Boss and pillar attacks use their own projectile stats below. Pierce cost is paid after a player projectile hits, so Dashers and Shielders can stop a finite-pierce shot after a single hit.

| Enemy | HP | Move speed | Contact damage | XP | Pierce cost | Knockback mass / drag | Ranged attack |
| --- | ---: | ---: | ---: | ---: | ---: | --- | --- |
| Basic | 40 | 125 | 10 | 10 | 1 | 1 / 1 | — |
| Ranged | 30 | 125 | 10 | 20 | 1 | 1 / 1 | Gun |
| Dasher | 100 | 220 | 15 | 50 | 3 | 2 / 1 | — |
| Shielder | 150 | 150 | 10 | 30 | 10 | 3 / 1 | — |
| Sprayer | 45 | 125 | 10 | 30 | 1 | 2 / 3 | Sprayer |
| Cannoneer | 70 | 125 | 10 | 50 | 1 | 2 / 3 | Cannon |
| Sniper | 30 | 125 | 10 | 30 | 1 | 2 / 3 | Sniper |
| Boss | 3,000 | 100 when chasing | 5 effective | 0 | 1 | 100 / 1 | Fan, homing, and orbit |
| Boss pillar | 80 | 0 | 0 | 0 | 1 | — | Pattern depends on boss phase |

| Enemy weapon | Damage per projectile | Projectiles per shot | Interval | Projectile speed / width | Preferred distance |
| --- | ---: | ---: | ---: | --- | ---: |
| Ranged Gun | 10 | 1 | 1.000 s | 400 / 12 | 300 |
| Sprayer | 8 | 7 | 2.222 s | 280 / 9.6 | 300 |
| Cannoneer | 35 | 1 | 2.857 s | 320 / 36 | 250 |
| Sniper | 20 | 1 | 1.667 s | 800 / 16 | 400 |

- **Dasher:** Winds up within 400 units, then dashes at 750 units/s for 0.3 s. Windup braking is 300 units/s² and recovery braking is 700 units/s².
- **Shielder:** Starts at 300 units/s. At 300 units with a clear path, it slows at 150 units/s² until it reaches its normal 150 units/s chase.
- **Ranged movement:** Backs away at 70% of move speed when too close. It can resume chasing past 120% of preferred distance or when the path is blocked, after knockback settles. Sprayer, Cannoneer, and Sniper also check the firing path before taking a shot.
- **Boss contact:** The underlying contact stat is 10 and the collision system halves it to 5 on contact. The boss's base damage stat of 50 is separate from the fixed projectile damage in its attack patterns.

### Overworld enemy scaling

| Enemy | Unlocks after | Initial cap | Initial batch | Base spawn interval | Tiers per +1 cap and batch |
| --- | --- | ---: | ---: | ---: | ---: |
| Basic | Start | 11 | 2 | 5 s | 3 |
| Ranged | Start | 3 | 1 | 10 s | 3 |
| Dasher | Structure 1 | 3 | 1 | 20 s | 4 |
| Shielder | Start | 0 | 0 | 20 s | 4 |
| Sprayer | Start | 0 | 0 | 30 s | 4 |
| Cannoneer | Structure 1 | 1 | 1 | 30 s | 4 |
| Sniper | Structure 1 | 1 | 1 | 30 s | 6 |

Each player level-up advances one difficulty tier for currently unlocked types and multiplies their spawn interval by 0.97, to a minimum of 1.5 s. Enemy HP and damage are set by their factories. Structure waves use predefined lineups.

Sources: [enemy factories](../src/enemy_init.cpp), [movement constants](../src/ai_system.hpp), [combat AI](../src/ai_system.cpp), [overworld spawner](../src/enemy_spawn_system.hpp), [difficulty scaling](../src/enemy_spawn_system.cpp), [structure waves](../src/structure_spawn_system.cpp).

## Boss attacks

The boss starts in Fan. Active phases switch after 15 s or after losing 15% of max HP during that phase (450 HP), whichever comes first. A switch randomly chooses one of the other two attacks. Reaching 50% HP triggers a one-time immediate switch and enables the empowered pillars. Four pillars sit one tile from the wall at the cardinal points. Destroyed pillars return at the next empowered phase, and survivors keep their HP.

| Attack | Damage | Speed / width | Cadence and pattern |
| --- | ---: | --- | --- |
| Boss fan | 10 | 250 / 20 | Three five-shot fans, 0.3 s apart, then 1 s between bursts. 18° between bullets. The volleys lead player movement by 0, 0.25, and 0.5 s. |
| Rotating bullet walls | 55 | 125 / 45 | One shot in each of four directions every 0.2 s. Pattern rotates at 12°/s. |
| Homing missile | 20 | ~333.3 / 20 | One every 0.8 s, up to 8 s lifetime. Locks its heading within 130 units and deals damage on direct contact. |
| Boss orbit | 10 | 250 / 20 | Five inward shots every 0.45 s, 12° apart. Boss circles at 36°/s on a 400-unit radius, reduced to 350 when empowered. |
| Fan pillars | 6 | 180 / 14 | All living pillars shoot every 0.4 s. Each volley rotates their firing direction by 30°. |
| Homing pillars | 12 | 140 / 20 | One living pillar at a time fires an inward three-shot fan every 1.1 s, with 15° spacing. |
| Orbit pillars | 8 | 260 / 16 | The next living pillar flashes when the boss is 45° away, then fires four inward shots after 0.1 s. Bullet spacing is 12°. |
| Overload pillars | 8 | 100 / 15 | Opposite pairs alternate every 1.1 s. Each pillar fires 5 bullets over 72°. Volleys rotate by 0°, +6°, then −6°. |

- **Fan entry:** A switch into Fan is invulnerable for 2 s, with the cannon deployment in the final 0.65 s. At the start of the encounter, the initial deployment is followed by a 2 s wait before the first volley.
- **Homing entry:** The boss takes 2 s to return to center. It starts building the bullet walls on arrival and starts firing missiles 3 s later. The boss is invulnerable until that first missile.
- **Orbit entry:** The boss takes 2 invulnerable seconds to move to the nearest cardinal point on the orbit. From the center it goes left.
- **Reactor Overload:** A lethal hit leaves the boss at 1 HP. It returns to center over 2 s and brings the player inside the diamond. The boss and pillars are invulnerable throughout the final phase. Pillars explode after their last volley, and the links seal the player inside until the 15 s timer expires. The boss then dies automatically.

Sources: [boss timers and projectiles](../src/ai_system.cpp), [boss state](../src/components.hpp), [lethal-hit transition](../src/damage_system.cpp), [arena geometry](../src/map_generation_system.hpp).
