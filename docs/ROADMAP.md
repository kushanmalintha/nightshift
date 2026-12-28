# NIGHTSHIFT: Roadmap

Work one milestone at a time. A milestone is done only when every acceptance criterion passes, the build is clean, the tests pass, and `docs/PROGRESS.md` is updated.

## Definition of done (every milestone)

- Builds with no warnings in debug and release.
- All unit tests pass. New logic has new tests.
- The game runs at 60 fps or better on the target machine.
- No tuning numbers hard-coded (they are in `data/`).
- `docs/PROGRESS.md` and `docs/DECISIONS.md` updated. A commit made.

## Vertical slice (Milestones 0 to 10)

### M0: Project setup
Goal: an empty but correct project.
- CMake presets (`windows-debug`, `windows-release`), vcpkg manifest, folders from `CLAUDE.md`.
- Static library per module, test executable, logger, assertion macros.
- Acceptance: `cmake --preset windows-debug`, build and `ctest` all succeed. A test runs and passes. Logger writes to console and file.

### M1: Window and a lit cube
Goal: the rendering foundation.
- GLFW window with an OpenGL 4.5 context, GLAD, shader loader, fixed timestep loop, ImGui overlay (frame time, FPS).
- A spinning cube with a procedural texture and Blinn-Phong lighting from one light.
- Acceptance: 60 fps or better. Window resize works. Closes cleanly. No GL errors in debug. Shader reload works with a key.

### M2: First-person camera and greybox world
Goal: walk around a space.
- Mouse look and WASD movement with captured cursor. Free camera first.
- Level loader reading JSON boxes. A greybox of 3 rooms and a corridor, defined in `data/` and in code.
- Procedural concrete, carpet and metal textures.
- Acceptance: the greybox loads from JSON. Camera moves smoothly. Invalid JSON gives a clear error, not a crash.

### M3: Collision and player movement
Goal: a real player controller.
- Capsule versus box collision with sliding along walls. Step-up of 0.3 m. Gravity, jump, crouch (changes capsule height, blocks standing under low ceilings).
- Doors that open and close.
- Acceptance: unit tests prove the player cannot pass walls, slides along them, steps up small ledges, and cannot stand up in a low space. Movement speeds match `data/player.json`.

### M4: Shadow-mapped lighting
Goal: lights that cast shadows.
- Spot light shadow maps and point light cube maps. Up to 4 shadow-casting lights. PCF filtering. Light on/off and flicker.
- Debug view for shadow maps.
- Acceptance: shadows are correct on boxes and floors, no obvious acne or peter-panning, 60 fps with 4 lights in the greybox.

### M5: Visibility meter
Goal: the player knows how visible they are.
- Visibility function as in `docs/ARCHITECTURE.md` section 5, using the same lights and shadow rays.
- HUD meter and band label (hidden, dim, lit). Stance and noise meter shown.
- Acceptance: unit tests for lit, shadowed, and crouched positions. Walking from a lit area into a shadow changes the meter as expected. The meter matches what the eye sees.

### M6: Patrolling guard
Goal: a guard that walks a route.
- Navigation grid generated from geometry. A* with smoothing. Guard body (blocky humanoid) with walking animation by code and a flashlight cone.
- Routes with waypoints and waits from the level JSON.
- Acceptance: tests show the guard follows its route, goes around obstacles, and loops. Deterministic for a fixed seed. Doors on the route are handled.

### M7: Senses
Goal: guards see and hear.
- Vision: cone, raycast, detection build-up using the visibility value and distance. Close awareness at 3 m.
- Hearing: noise events with radius, walls and doors attenuating.
- Debug overlays for view cones, noise rings, and detection values. Awareness indicator over the guard (ring and question mark).
- Acceptance: scenario tests (player in shadow at 4 m is not detected, in light at 5 m is detected in about 0.8 s, running is heard at 18 m, a thrown coin draws a guard). Debug overlays match the numbers.

### M8: Alert state machine
Goal: believable guard behaviour.
- States: Calm, Suspicious, Searching, Alert, Returning, with timers from `data/guards.json`. Guards alert each other. Alarm, lockdown, failure conditions, checkpoints.
- Acceptance: tests cover every transition. A scripted scenario goes Calm to Suspicious to Searching to Returning to Calm. Alarm for 60 s triggers lockdown. Three guards seeing the player triggers failure. Checkpoint restore works.

### M9: Interactions, gadgets and audio
Goal: the toolset.
- Interaction system with prompts. Lockpicking, terminal hacking, takedown from behind, body hiding.
- Inventory and gadgets: stun baton, dart pistol, lockpick, coins. HUD gadget slots.
- Synthesized audio: footsteps by surface, doors, coin, dart, alarm, ambient hum, 3D positional.
- Acceptance: each tool works as in the GDD with the right noise. Tests for inventory limits, takedown rules, dart effects. Sounds are positional and attenuate.

### M10: Mission 1 playable
Goal: the vertical slice.
- Meridian Tower level data (6 floors, 6 guards, 4 entry points, vault, data core), objectives and optional goals.
- Main menu, briefing screen, loadout, pause, debrief, save and load. Security camera enemy.
- Acceptance: a full playthrough from menu to debrief is possible in about 15 to 25 minutes. All optional goals can be earned or failed. Runs at 60 fps. No crashes in 5 consecutive playthroughs.
- Accepted 2026-12-28 at about 9 minutes; the length target was dropped for Mission 1 (D-055).

## After the slice

### M11: Missions 2 and 3
Camera and jammer, smoke bomb, grappling hook, laser grids and alarm sensors. Two new levels.

### M12: Missions 4 to 6
Supervisors and radio check-ins, guard dogs, outdoor areas, heavy guards, sleep grenade. Three new levels.

### M12.5: Visual upgrade
PBR textures, clear coat, emissive bloom and color grading, restrained so that the game stays dark and stylised (D-073). No change to how the game plays.
- Acceptance: no OpenGL errors in debug. At least 60 fps in release at 1920x1080. Shadowed areas stay about as dark as before. The visibility value, noise and guard behaviour are unchanged. The user judges the look.

### M13: Progression and polish
Money, upgrades, medals, difficulty modes, settings (key bindings, volume, graphics), accessibility options, performance pass, bug fixing.
Built in three parts (D-078): 1 settings and accessibility, 2 shop, money, medals and difficulty, 3 performance and bug fixing.

### M14: Release preparation
Installer or zip, release build checks, README, final balance pass, crash logging. A zip was chosen (D-089).

## Parking lot (not scheduled)

Gamepad support, replays, additional missions, new enemy types, language options.
