# Robot Planet

**A 2D top-down roguelike shooter built with C++ and OpenGL.**

Developed by Team Phive, Robot Planet combines fast-paced combat, procedural world generation, enemy encounters, and customizable character progression. Explore hostile environments, discover weapons, unlock powerful abilities, and fight your way toward the final boss.

| Classic — Robot Planet | Food Planet |
| :---: | :---: |
| ![Classic Menu](images/classic_menu.png) | ![Food Planet Menu](images/food_menu.png) |

## Overview

Robot Planet is an action roguelike featuring an explorable world with procedurally generated environments and handcrafted combat arenas.

Players develop unique builds through experience-based progression, weapon combinations, and branching ability upgrades. Each run presents different encounters, rewards, and opportunities to experiment with combat strategies.

The objective is to complete increasingly challenging structures, unlock new abilities, and defeat the Core.

## Visual Themes

Robot Planet features two distinct visual themes built around the same core gameplay systems.

### Classic — Robot Planet

A science-fiction world populated by hostile robots, mechanical structures, and industrial environments.

The Classic theme features AI-generated artwork created and integrated by Robin Chen, with custom sprite animations, rendering systems, and visual effects.

### Food Planet

A playful food-themed interpretation of Robot Planet, featuring food-inspired enemies, weapons, environments, interface elements, and an animated Burger Boss.

All Food Planet artwork is originally hand-drawn by Zhuoqi (QiQi) Liu and integrated into the game by Robin Chen.

The two themes share the underlying gameplay architecture while providing distinct visual identities, character designs, animations, environments, and interface styles.

## Game Features

- Procedurally generated overworld
- Two distinct visual themes
- Real-time combat with manual aiming
- Multiple weapons with unique firing patterns
- Dual-weapon inventory and weapon switching
- Experience-based character progression
- Branching ability upgrade paths
- Dynamic enemy spawning
- Advanced enemy pathfinding and swarm behaviour
- Wave-based combat arenas
- Multi-phase final boss
- Interactive tutorials and practice encounters
- Minimap and explorable world map
- Customizable input bindings
- Animated sprites and particle effects
- Fullscreen, VSync, and FPS display options

## Gameplay

### Exploration and Combat

Explore the overworld, fight enemy swarms, use environmental obstacles for cover, and discover temples containing weapons and stat upgrades.

Enemy encounters and available rewards vary between runs, encouraging different combat strategies and character builds.

| Classic Combat | Food Planet Combat |
| :---: | :---: |
| ![Classic Combat](images/classic_combat.png) | ![Food Combat](images/food_combat.png) |

### Weapons and Progression

Players earn experience by defeating enemies and improve their combat capabilities through stat upgrades.

Different weapons provide unique attack patterns, projectile behaviours, and combat opportunities. Players can carry two weapons and switch between them during gameplay.

### Abilities and Upgrades

Abilities are unlocked through structure completion and can be further developed through branching upgrade paths.

The ability system includes:

- **Shield** — Damage absorption, reflection, additional weapon damage, and healing.
- **Rage** — Temporary combat enhancements, improved fire rate, and kill-based effects.
- **Big Bullet** — Powerful projectiles with piercing, additional shots, and cooldown mechanics.
- **Shockwave** — Area-of-effect attacks, knockback, and projectile-related upgrades.
- **Fire Zone** — Persistent area damage with alternative targeting and healing upgrades.

### Structures and Boss Battles

Complete the Defense Bunker and Reactor Hub to obtain abilities and ability upgrades.

Enter the Command Core and fight a multi-phase boss featuring projectile volleys, guided missiles, rotating bullet walls, and an empowered final phase.

| The Core | Burger Boss |
| :---: | :---: |
| ![Classic Boss](images/classic_boss.png) | ![Food Planet Boss](images/food_boss.png) |

### Character Progression and Interface

Players can customize their builds through stat upgrades,
ability selection, and branching ability upgrades.
The Food Planet interface features original hand-drawn
artwork integrated into the game's UI rendering system.

| Stat Upgrades | Ability Selection |
| :---: | :---: |
| ![Stat Upgrades](images/food_stat_upgrade.png) | ![Ability Selection](images/food_abilities.png) |

## Technical Highlights

### Rendering and Animation

- Custom 2D OpenGL rendering
- GLSL shaders and visual effects
- Layered sprite rendering
- Character, enemy, weapon, and boss animations
- Theme-specific textures and interface elements
- Camera transformations and interpolation
- Particle effects, explosions, and projectile trails
- Dynamic HUD and menu rendering
- Off-screen rendering culling

### Artificial Intelligence

- Finite-state machines for enemy behaviour
- Vector-field pathfinding
- BOIDS-based swarm behaviour
- Dynamic enemy spawning and despawning
- Enemy-specific movement and attack patterns
- Multi-phase boss attack state machines

### Physics and Collision Detection

- Circle-circle and circle-AABB collision detection
- Mesh-based collision detection
- Separating Axis Theorem (SAT)
- Spatial grid partitioning
- Projectile collision handling
- Knockback and collision response

### Gameplay Architecture

- Entity Component System (ECS)
- Modular weapon and ability systems
- Shared health, damage, and stat components
- Experience and character progression systems
- Procedural map generation using reusable environment templates
- Structure-based progression and rewards
- Interactive tutorial systems

### Performance and Memory Management

- Shared texture caching to prevent redundant GPU allocations
- Reduced heap allocations during collision detection
- Reusable spatial grid and collision candidate storage
- Optimized mesh collision calculations
- Elimination of unnecessary mesh allocations for circular colliders
- Rendering culling and layer management
- Optimized vector-field updates
- ECS resource and restart cleanup
- Texture, shader, and framebuffer resource handling
- Real-time FPS monitoring

## Technologies

| Technology | Purpose |
|---|---|
| C++17 | Core game development |
| OpenGL | Graphics rendering |
| GLSL | Shaders and visual effects |
| GLFW | Window management and input |
| GL3W | OpenGL function loading |
| GLM | Mathematical operations |
| SDL2 | Multimedia support |
| SDL2_mixer | Audio playback |
| stb_image | Image loading |
| CMake | Build configuration |
| Git | Version control |

## Getting Started

### Requirements

- Visual Studio with Desktop development with C++
- CMake
- Git
- OpenGL-compatible graphics hardware

### Build and Run on Windows

1. Clone the repository:

   `git clone https://github.com/achen53/Robot-Planet.git`

2. Open the cloned project folder in Visual Studio.
3. Allow CMake to configure the project and resolve its dependencies.
4. Select an x64 Release configuration.
5. Build and run the `robotplanet` executable.

The project also contains build configuration for Linux and macOS, although platform-specific dependencies and compatibility may require additional setup.

## Controls

| Input | Action |
|---|---|
| W / A / S / D | Move |
| Mouse | Aim |
| Left Click | Shoot / Select |
| Right Click | Activate ability |
| Shift + Right Click | Convert shield into health with Shield Recovery |
| E | Interact / Pick up or exchange weapons |
| Q | Switch between carried weapons |
| M | Toggle world map |
| Esc | Pause / Resume / Back |
| R | Open restart confirmation |
| Enter | Confirm |
| Space | Continue or skip supported tutorial stages |
| F | Toggle FPS display |
| F11 | Toggle borderless fullscreen |
| V | Toggle VSync |

Supported input bindings can be customized in the settings menu.

## Project Structure

| Directory | Description |
|---|---|
| `src/` | Core game source code and gameplay systems |
| `shaders/` | GLSL shaders |
| `data/` | Textures, sprites, audio, and game resources |
| `ext/` | External libraries and dependencies |
| `doc/` | Technical documentation and development artwork |
| `images/` | Gameplay screenshots |
| `balance-testing/` | Gameplay balancing documentation |

## Development Team

Robot Planet is a collaborative game development project created by Team Phive.

### Robin Chen — Rendering, UI, Gameplay Systems & Optimization

- Player movement, mouse aiming, and shared health and stat components
- Damage handling and hit-flash effects
- XP progression, level-up systems, health regeneration, and player HUD
- Shield, Rage, and Big Bullet abilities and their branching upgrade systems
- Ability selection, structure reward interfaces, and cooldown displays
- Start, preparation, pause, and settings menus
- Score tracking and FPS counter
- Player, enemy, weapon, environment, and boss sprite integration
- Sprite animation systems and theme-specific rendering
- Food Planet artwork integration and interface adaptation
- Texture caching, GPU resource handling, and memory allocation optimization
- Collision candidate storage and spatial grid memory optimization
- Collision calculation optimization and gameplay bug fixes

### Steven Bian — Enemy AI, Gameplay Systems & Performance

- Enemy AI and finite-state machines
- Vector-field pathfinding and BOIDS swarm behaviour
- Spatial grid architecture and collision optimization
- Dynamic enemy spawning and enemy archetypes
- Weapon system development and refactoring
- Dual-weapon inventory and weapon switching
- Stat upgrade systems and progression balancing
- Rendering culling and layer optimization
- Fullscreen, VSync, and rendering resolution improvements
- Gameplay testing and system refactoring

### Qinying (Carina) Li — Weapons & Tutorial Systems

- Weapon components, firing cooldowns, and projectile spawning
- Projectile management and cleanup
- Interactive tutorial architecture
- Movement, aiming, shooting, combat, and progression tutorials
- Weapon switching and map interaction guides
- Structure encounters and ability practice rooms
- Tutorial UI, navigation, and gameplay guidance
- Tutorial progression, bug fixes, and performance improvements

### Brian Wu — World Generation, Progression & Boss Design

- Procedural world generation and reusable environment templates
- Wall systems and environmental layouts
- Camera control and interpolation
- Structure entrances, exits, teleportation, and progression
- Upgrade drops and encounter rewards
- Minimap implementation
- Boss attack patterns, state machines, and empowered phases
- Gameplay balancing and encounter design
- Wall rendering improvements

### Jordan Yang — Physics, Combat Effects & Boss Mechanics

- Collision detection and collider components
- Circle-based and mesh-based collision systems
- Projectile and environmental collision handling
- Knockback physics
- Shockwave ability and its upgrade branches
- Fire Zone ability and its upgrade branches
- Boss combat mechanics and guided missiles
- Particle systems, projectile smoke trails, and explosions
- Game restart and end-game interfaces

## Artwork Credits

**Zhuoqi (QiQi) Liu — Food Planet Artist**

Original hand-drawn artwork for the Food Planet theme, including character designs, enemies, bosses, weapons, environments, icons, and interface artwork.

**Robin Chen — Classic Theme Artwork & Technical Art**

AI-generated artwork for the Classic theme, asset preparation, sprite integration, animation implementation, visual effects, and rendering support across both visual themes.

Third-party libraries, resources, and framework components retain their respective ownership and licensing terms.

## Development Status

The core game is playable, with continued development focused on visual polish, rendering improvements, gameplay balancing, performance optimization, and overall player experience.

## Licensing

A project-wide distribution license has not yet been selected. Third-party components remain subject to their respective licenses.

## Acknowledgements

Special thanks to every developer and artist who contributed to Robot Planet.

Developed by Team Phive.