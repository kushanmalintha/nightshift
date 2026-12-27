# NIGHTSHIFT: Progress

Claude Code: read this file at the start of every session and update it at the end. Keep it short and current. Move finished detail into the session log, not the status block.

## Status

- Current milestone: **M3: Collision and player movement**
- State: not started (M2 complete)
- Last updated: 2026-12-27
- Build: debug and release build with no warnings (VS 2026 Build Tools, MSVC 19.52, CMake 4.5.2)
- Tests: 42 of 42 pass in debug and release

## Milestone checklist

- [x] M0 Project setup
- [x] M1 Window and a lit cube
- [x] M2 First-person camera and greybox world
- [ ] M3 Collision and player movement
- [ ] M4 Shadow-mapped lighting
- [ ] M5 Visibility meter
- [ ] M6 Patrolling guard
- [ ] M7 Senses
- [ ] M8 Alert state machine
- [ ] M9 Interactions, gadgets and audio
- [ ] M10 Mission 1 playable
- [ ] M11 Missions 2 and 3
- [ ] M12 Missions 4 to 6
- [ ] M13 Progression and polish
- [ ] M14 Release preparation

## In progress

Nothing yet.

## Next step

Start M3. Capsule versus box collision with sliding, step-up of 0.3 m, gravity, jump and crouch, doors, and `data/player.json` for the movement numbers.

## Known issues

| ID | Description | How to reproduce | Priority | Status |
|---|---|---|---|---|
| K-001 | The project is inside OneDrive, so `build/` is synced too. This can slow builds or lock files. | Build with OneDrive sync running | low | Open |
| K-002 | No test covers a failing `NS_ASSERT` (it aborts the process). | n/a | low | Open |
| K-003 | The picture freezes while the window edge is being dragged (Windows blocks the event loop). | Drag the window border | low | Open |
| K-004 | Light passes through walls and furniture because there are no shadows yet (D-018). | Look at the server room ceiling | low | Fix in M4 |
| K-005 | The free camera flies through walls. | Walk into a wall | low | Fix in M3 |

## Open questions

1. Mission 1, entry point 2 (window ledge) needs the grappling hook, which unlocks in Mission 3. Options: give the hook in Mission 1, or replace entry 2 with a service lift. Decide and record in `DECISIONS.md`.
2. Bitmap font style for the HUD: generate in code from a small embedded pixel font. Confirm the look against `docs/ui/`.

## Session log

Add the newest entry at the top.

### 2026-12-27: M2 First-person camera and greybox world
- Free camera with mouse look and WASD (the M1 cube scene is gone).
- Level loader in `world` for boxes, lights and entry points. `data/missions/greybox.json`: a corridor and three rooms.
- Tileable concrete, carpet, metal and glass textures. Up to 16 unshadowed point and spot lights.
- Checked: screenshots of all four areas, movement by key messages, broken level files give clear errors, about 140 fps.
- Not checked by automation: mouse look with a captured cursor.
- Decisions D-017 to D-019.
- Next: begin M3.

### 2026-12-27: M1 Window and a lit cube
- GLFW window with OpenGL 4.5, GLAD, shader loader with reload (Ctrl+R), 60 Hz fixed timestep, ImGui overlay (F1), F9 screenshot.
- Spinning cube with a procedural panel texture and Blinn-Phong light. Settings in `data/app.json`.
- Checked on an RTX 2050: about 140 fps with vsync, resize, minimise, shader reload (including a broken shader), clean close, 0 OpenGL errors.
- Decisions D-014 to D-016.
- Added a root `README.md`. Keep its progress table current; M14 turns it into the release version.
- Next: begin M2.

### 2026-12-27: M0 Project setup
- Installed VS 2026 Build Tools, CMake and vcpkg (`VCPKG_ROOT` is a user variable).
- Added CMake presets, vcpkg manifest with a pinned baseline, one static library per module, logger, `NS_ASSERT` and 7 tests.
- Initialised the git repository (branch `main`).
- Decision D-013: the logger is an object, not a global.
- Next: begin M1.

### (date): Project documents created
- Wrote CLAUDE.md, GDD, ARCHITECTURE, ROADMAP, PROGRESS, DECISIONS, TESTING, DATA_FORMATS and UI_SPEC.
- Added UI mockup images to `docs/ui/`.
- Next: begin M0.
