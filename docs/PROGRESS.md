# NIGHTSHIFT: Progress

Claude Code: read this file at the start of every session and update it at the end. Keep it short and current. Move finished detail into the session log, not the status block.

## Status

- Current milestone: **M5: Visibility meter**
- State: not started (M4 complete)
- Last updated: 2026-12-27
- Build: debug and release build with no warnings (VS 2026 Build Tools, MSVC 19.52, CMake 4.5.2)
- Tests: 76 of 76 pass in debug and release

## Milestone checklist

- [x] M0 Project setup
- [x] M1 Window and a lit cube
- [x] M2 First-person camera and greybox world
- [x] M3 Collision and player movement
- [x] M4 Shadow-mapped lighting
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

Start M5. One visibility function in the world, used by the HUD meter and later by guards (D-009): the same falloff and cone as `lit.frag`, current lamp brightness, and a raycast for shadow. Then the F2 debug view and the first HUD element.

## Known issues

| ID | Description | How to reproduce | Priority | Status |
|---|---|---|---|---|
| K-001 | The project is inside OneDrive, so `build/` is synced too. This can slow builds or lock files. An incremental debug build once failed with `LNK1235` (corrupt library); `--clean-first` fixed it. | Build with OneDrive sync running | low | Open |
| K-002 | No test covers a failing `NS_ASSERT` (it aborts the process). | n/a | low | Open |
| K-003 | The picture freezes while the window edge is being dragged (Windows blocks the event loop). | Drag the window border | low | Open |
| K-006 | `stairs` and `ramp` level geometry are not loaded. Steps are built from boxes. | Use `type: stairs` | medium | Needed by M10 |
| K-007 | The "open door" prompt appears only in the debug panel, so release builds show none. | Run a release build | low | Fix with the HUD (M5, M9) |
| K-008 | No fall damage yet. | Fall from a height | low | With health (M8) |
| K-009 | Only the first 16 lights of a level are used (a warning is logged). | Load a level with 17 lights | medium | Check in M10 |
| K-010 | Lamps have no visible fixture, so light and reflections have no visible source. | Look up in any room | low | Open |

## Open questions

1. Mission 1, entry point 2 (window ledge) needs the grappling hook, which unlocks in Mission 3. Options: give the hook in Mission 1, or replace entry 2 with a service lift. Decide and record in `DECISIONS.md`.
2. Bitmap font style for the HUD: generate in code from a small embedded pixel font. Confirm the look against `docs/ui/`.

## Session log

Add the newest entry at the top.

### 2026-12-27: M4 Shadow-mapped lighting
- Shadow maps for every lamp (up to 16), cached and redrawn only when a door moves in range: flat maps for spots, cube maps for points, 3x3 filtering. F6 shows the maps.
- Wall switches (E) and flickering lamps. `data/app.json` version 4 holds the shadow and flicker settings.
- Fixed while checking: the F6 viewer caused OpenGL undefined-behaviour warnings, and a switch could be used through a closed door.
- Checked in the running game by screenshots and key messages: all rooms, switch off and on, door opening, both kinds of map, shader reload.
- Speed without vsync on an RTX 2050, 8 shadowed lamps: 562 fps debug and 972 release at 1280x720; 472 and 608 in a window about 1920 wide.
- Not checked by automation: mouse look, so also using a switch at its real height (looking down at it).
- Decisions D-022 and D-023.
- Next: begin M5.

### 2026-12-27: M3 Collision and player movement
- Capsule collision in `world` (slide, step up 0.3 m, gravity, jump, crouch with headroom check), sliding doors with a locked state.
- `Player` in `game` with speeds from `data/player.json`. The free camera is now on F5.
- Greybox gained four doors (one locked), steps, a jump block and a duct to crouch under.
- Tests found a snag where wall pieces meet; fixed by resolving the deepest overlap first.
- Checked in the running game by key messages: open a door, walk through, climb the steps, crouch, free camera and back. Mouse look still not checked by automation.
- Decisions D-020 and D-021.
- Next: begin M4.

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
