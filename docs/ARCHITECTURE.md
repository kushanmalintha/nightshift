# NIGHTSHIFT: Architecture

This describes how the code is organised. If you change a structural rule, record it in `docs/DECISIONS.md` and update this file.

## 1. Overview

One executable. A single-threaded main loop at first. The mission being played is a `game::Session` (world, guards, player and rules), which runs without a window so that tests can drive it. An `App` object (`src/app.cpp`, part of the executable, not a module) owns the session, the window and the renderer. There is no engine layer and no ECS library. Entities are simple structs held in typed vectors.

```
                 +-----------------------------+
                 |            game             |  player, gadgets, missions, states
                 +--+--------+--------+-----+--+
                    |        |        |     |
        +-----------+  +-----+--+  +--+---+ +--------+
        |  render   |  | world  |  |  ai  | | audio  |
        +-----+-----+  +---+----+  +--+---+ +----+---+
              |            |          |          |
              +------------+----+-----+----------+
                                |
                      +---------+---------+
                      |  core    platform |
                      +-------------------+
                      ui sits beside game, drawing HUD through render
```

## 2. Dependency rules

- `platform` and `core` depend on nothing else in the project.
- `render`, `world`, `ai`, `audio` depend only on `core` (and `platform` where needed). `ai` may read `world` (geometry, navigation, lights). `render` may read `world` (to draw it).
- `game` depends on all of the above.
- `ui` depends on `render`, `core` and reads state from `game` through plain data structs.
- `tools` (level editor) depends on `world`, `render`, `ui`.
- No cycles. Systems talk to each other through the event bus or through read-only state structs, not by calling into each other's internals.

## 3. Main loop

Fixed timestep for logic, variable rate for rendering.

```
accumulator += frameTime (clamped to 0.25 s)
while accumulator >= 1/60:
    input.snapshot()
    game.update(1/60)         // see update order below
    accumulator -= 1/60
alpha = accumulator * 60
renderer.draw(game.state, alpha)   // interpolate transforms
ui.draw()
window.swap()
```

### Update order (per tick)

1. Input to player intent (move, look, actions)
2. Player movement and collision
3. Interactions and gadgets (may emit noise events and world changes)
4. World update (doors, lights, flicker, timers)
5. Visibility system (compute the player's visibility value)
6. Noise events are dispatched
7. AI update (senses, state machine, navigation, movement)
8. Mission update (objectives, alarm, lockdown, checkpoints)
9. Audio update (listener and emitters)

## 4. Modules

### platform
Window and OpenGL context (GLFW), the names of the keys, keyboard, mouse and gamepad state, high-resolution timer, file reading, crash reports (`crash`, D-090), the error window and the console (`system`). No game logic.

### core
Math helpers over GLM, logger, assertions, config loading (JSON), seeded RNG, fixed timestep, PNG encoding, event bus (typed, synchronous), small utilities (handle types, ring buffers). Everything here is unit tested.

### render
- Forward renderer: shadow maps are drawn first, then a depth-only pass, then the lit pass with the lamps that reach into the view (at most 32) and the guard flashlights (D-053).
- Shadow maps: spot lights use a 2D depth map. Point lights use a cube map. Every shadow-casting light keeps its map, redrawn only when something within its range moves (D-022, D-028). Guard flashlights are lights that move. Percentage-closer filtering.
- Meshes are built in code (box, plane, cylinder, capsule, blocky humanoid). Batching by material.
- Procedural textures are generated at startup (noise, stripes, panels) and uploaded once: for each material a colour, normal and surface map (roughness, metalness, clear coat).
- Shading is physically based (GGX) with a clear coat lobe (D-075). There are no environment reflections.
- The scene is drawn in linear light into a floating point target. `PostProcess` adds bloom, applies the tone curve, gamma and colour grade, and writes the picture and depth to the back buffer (D-074). Smoke, debug lines, HUD and overlay are drawn after it. The CPU mirror of the colour maths is `render/color.cpp`: change both together.
- 2D batch renderer and bitmap font for the HUD.
- Debug draw: lines, spheres, cones (used by the AI and noise debug views).
- Shader sources live in `shaders/` and are hot-reloadable in debug builds.

### world
- Level loading from JSON into a scene: static boxes, doors, lights, props, guards' routes, entry points, triggers.
- Collision geometry: axis-aligned boxes. Stairs and ramps become boxes when a level loads (the spatial grid for broadphase is still to come).
- Raycasts and capsule sweeps used by the player, guards, and the visibility system.
- Navigation grid (0.5 m cells) generated from the geometry at load time, layered so that one grid covers every floor (D-047). Cells in doorways are marked with their door.
- Light data (position, colour, intensity, range, cone, shadow flag, on/off state).

### ai
- A* with path smoothing over the navigation grid. Locked doors are not passed.
- Guard brain: perception (vision and hearing), memory (last known position, alert level), state machine (see GDD section 8), steering along paths. `AlertBrain` decides which state a guard is in and `Guard` what it does there (D-034).
- Vision: view wedge test, then raycasts through the world, then detection builds up by `visibility x distanceFactor x motionFactor` (D-030).
- Hearing: receives noise events, reduces the radius by walls and doors along the straight line (D-033).
- Guard communication: alerts spread to nearby guards by event.
- Cameras (`ai/camera`, D-050) use the same perception code with their own parameters from `data/guards.json`; dogs will too.

### audio
miniaudio device, a small mixer, a library of sounds synthesized at startup (footsteps per surface, doors, alarm, hum, radio tones), 3D positional playback with distance attenuation and a simple low-pass for occlusion. It knows nothing of the game: `game::Soundscape` decides what plays (D-044).

### game
The mission loop (`Session`), health, alarm, checkpoints, player controller, gadgets, interaction system, inventory, mission and objective logic, which screen is up (`flow`), objectives (`mission`), pay and the save file (`progress`), the minimap (`minimap`), laser gates and sensors (`security`), the hook's path (`grapple`), which missions are open (`campaign`), the player's settings and the screen that changes them (`user_settings`, `settings_page`), captions for sounds (`subtitles`), what the shop sells (`upgrades`) and what each difficulty changes (`difficulty`). Smoke and jamming live in `world`, so checkpoints keep them. `Session` is split in two files: `session.cpp` runs the tick and `session_tools.cpp` the interactions and gadgets. A tick leaves behind sound cues that `Soundscape` plays.

### ui
HUD (see `docs/UI_SPEC.md`), menus, briefing screen. Dear ImGui is used for debug panels and the level editor only. The player-facing UI is drawn with the 2D batch and bitmap font.

### tools
In-game level editor (ImGui): place boxes, lights, doors, guards and routes, and save to the level JSON.

## 5. Key systems

### Visibility
```
visibility(feet, height, crouched, moving):
    for each sample height on the body:
        sum += ambient
        for each light that reaches the point:
            if light.shadowFlag and raycast(light, point) is blocked: skip
            sum += luminance(light.colour) * light.intensity * light.level * falloff(distance) * coneFactor
    (guards' bodies block light like any solid, except from their own flashlight)
    sum /= number of samples
    profile = crouched ? profileCrouched : 1.0
    profile *= moving ? 1.0 : profileStill
    return clamp(sum * profile / fullLightLevel, 0, 1) * 100
```
The HUD meter and the AI read the same function (`world::visibility`, D-024). Evaluate it once per tick for the player and cache the result.

### Noise events
```
struct NoiseEvent { vec3 position; float radius; NoiseSource source; }   // world/noise_event.h
```
Emitted by movement, gadgets and interactions. The AI decides if a guard hears it. Debug mode draws the rings.

### Guard state machine
States: Calm, Suspicious, Searching, Alert, Returning. Transitions and timers come from `data/guards.json`. Each guard stores `awareness` (0 to 1), `lastKnownPlayerPos`, and `routeIndex`.

### Save data
Mission state, unlocked tools, money, settings. Plain JSON in the user's save folder.

A mission left part way is its last checkpoint (`game/suspended`, D-087). Every class that changes during play lists its changing fields in a `serialize` member, and `core::Archive` writes or reads them in that order. **A new field of such a class goes into its list, and the layout number in `game/suspended.cpp` goes up.**

## 6. Data flow

```
data/*.json  ->  core::Config  ->  world / ai / game (read-only parameters)
level json   ->  world::Level  ->  render (draw), ai (nav, lights), game (triggers)
input        ->  game::Player  ->  noise events, interactions
game state   ->  ui (HUD) and render (interpolated transforms)
```

## 7. Error handling and logging

- Assertions in debug builds. Fail fast on programmer errors.
- Load errors (bad JSON, missing file) are logged with file and field, and the game exits to the menu with a message. Never crash on bad data.
- Logger levels: trace, debug, info, warn, error. Write to console and `logs/nightshift.log` beside `data/`, or in `%LOCALAPPDATA%\nightshift` if the game may not write there.
- An error that ends the game is logged and shown in a window, unless `--frames` is given. A crash, a failed assertion included, writes a report beside the log (D-090).

## 8. Performance budget

- 60 fps at 1080p on a mid-range GPU. Frame budget 16.6 ms.
- Update tick under 3 ms. Render under 10 ms.
- At most 64 lights in a level (32 lamps drawn at once, 24 flashlights), 20 guards on hard and their reinforcements, 12 cameras.
- Profile with Tracy (optional) before optimising. Do not optimise without a measurement.

## 9. Determinism

Seed the RNG per mission. The AI must produce the same behaviour for the same inputs and seed. This makes scenario tests and bug reproduction possible (see `docs/TESTING.md`).

## 10. Build structure

One static library per module, plus the executable and one test executable. Targets: `nightshift_core`, `nightshift_platform`, `nightshift_render`, `nightshift_world`, `nightshift_ai`, `nightshift_audio`, `nightshift_game`, `nightshift_ui`, `nightshift` (exe), `nightshift_tests`, `nightshift_crash_probe` (crashes for the tests). Warnings as errors in debug (`/W4 /WX`). `packaging/package.cmake` says what goes into the zip for players (D-089).
