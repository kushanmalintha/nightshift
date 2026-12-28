# NIGHTSHIFT: Testing

Two kinds of checks: automated unit and scenario tests for logic, and debug tools plus a manual checklist for rendering and feel.

## 1. Automated tests

Framework: doctest. One test file per module in `tests/`, named `test_<module>_<topic>.cpp`. All tests are registered with CTest.

Run:
```
ctest --preset windows-debug --output-on-failure
```

Rules
- Every piece of logic gets tests: math, collision, navigation, senses, state machines, inventory, data loading.
- Tests must be deterministic. Use a fixed RNG seed and a fixed timestep.
- Tests must not open a window or need a GPU. Keep logic separate from rendering so this is possible.
- A bug fix starts with a failing test that reproduces the bug.
- Never delete or weaken a test to make a build pass.

### What to test, by module

| Module | Tests |
|---|---|
| core | Math helpers, RNG repeatability, event bus delivery, JSON config loading and errors |
| world | Raycasts against boxes, capsule sliding, step-up, crouch blocked by ceiling, door open and locked states, navigation grid generation |
| render (logic only) | Shadow matrices, which shadow maps need redrawing, mesh generation counts, visibility function |
| ai | A* shortest path, path blocked by a locked door, route following, doors on a route, vision cone and range, close awareness at 3 m, detection speed versus visibility, noise radius with walls and doors, every alert state transition and timer |
| game | Inventory limits, takedown rules (from behind only), dart effects, lockpick timing by tier, objective completion, checkpoint restore, difficulty multipliers |
| ui | Meter band mapping, noise bar mapping (pure functions) |

### Scenario tests

Scripted headless runs that step the simulation and assert outcomes. They use test levels in `tests/levels/`.

| Scenario | Expected |
|---|---|
| Player crouched in deep shadow 4 m from a guard | Not detected over 30 s |
| Player standing in full light 5 m from a guard | Detected in about 0.8 s (tolerance 0.2 s) |
| Player running 15 m from a guard behind no walls | Heard |
| Same, but with a closed door in between | Not heard |
| Coin thrown 10 m from a guard | Guard goes Suspicious and walks to the position |
| Guard loses sight of the player | Searching, then Returning after the search timer, then Calm |
| Alarm raised for 60 s | Lockdown starts |
| Three guards see the player together | Mission failed |
| Guard follows a looped route for 5 minutes | Returns to the start waypoint with no drift beyond 0.5 m |

Headless mode: `nightshift --headless --scenario <file> --seed <n>` runs a scenario without a window and exits with a non-zero code on failure.

## 2. Debug tools (in debug builds)

| Key | Tool |
|---|---|
| F1 | ImGui overlay: FPS, frame time, update time, draw calls, light count |
| F2 | Visibility debug: shows the visibility value and the lights reaching the player |
| F3 | AI debug: view cones, awareness values, state names, paths, last known positions |
| F4 | Noise debug: rings for noise events |
| F5 | Free camera (player frozen) |
| F6 | Shadow map viewer |
| F7 | Collision geometry wireframe |
| F8 | Navigation grid overlay |
| F9 | Save a screenshot to `screenshots/` |
| F10 | Step one tick while paused |
| F11 | Toggle god mode (no detection) |
| F12 | Open the level editor |
| Ctrl+R | Reload shaders from `shaders/` |
| Esc | Pause, and back from a menu |

Debug keys are compiled out of release builds, except F9 and Esc. The F1 overlay starts hidden. So far F1, F2, F3, F4, F5, F6, F8, F9, Ctrl+R and Esc exist. F3 also shows the alarm and each guard's state. F3 shows each guard's route, current path, flashlight direction, view and close awareness wedges (cut short by walls at eye height; grey, amber while noticing or searching, red when alerted), the last place it noticed something, and its state and awareness in the panel. F4 shows each noise as a grey ring (its radius in the open) and a blue outline (how far it carries with walls and doors), and in the panel whether each guard hears it. F8 outlines the walkable cells, amber in doorways and red in locked ones. F2 adds the raw visibility value, the noise radius and each lamp's share to the debug panel. F6 shows the shadow map of one lamp at a time, then turns off.

Player controls: mouse to look, W A S D to move, left Shift to run, Space to jump, C or left Ctrl (held) to crouch, E to interact (held to pick a lock or hack), 1 to 4 to select a gadget, left click or F to use it, Enter to retry after a failure, Esc to pause. Menus take arrows or W A S D with Enter, or the mouse. Click to capture the mouse again. In the F5 free camera, Space and C fly up and down and Shift is faster.

To check rendering without pressing keys: `nightshift --frames 300 --screenshot shot.png` draws 300 frames, saves the last one and exits. The exit code is non-zero if OpenGL reported an error (debug builds). `--level <file>` loads another level, `--no-audio` opens no sound device, `--no-capture` leaves the mouse free and `--no-vsync` removes the frame rate cap, for speed measurements. The log reports the frame rate and the number of shadow maps drawn.

`--screen <main|briefing|loadout|play|pause|failed|debrief>` opens straight on a screen, `--entry <n>` picks the way in (from 1), `--view x,y,z,yaw,pitch` draws from a chosen point without moving the player, and `--save-dir <folder>` keeps the save there, and `--crash-test` crashes on purpose after 30 frames. A run with `--frames` leaves the real save alone. `--screen failed` shows the screen without the player having been hurt, so the failure panel does not appear.

For Mission 1, `tests/test_mission_01.cpp` loads the shipped level, checks that every start is safe and every guard can walk its round, completes the mission from all four entries with the guards taken out, and plays five long noisy runs with the guards in.

## 3. Reporting a visual bug

Give Claude Code:
1. A screenshot (F9) and the milestone.
2. What you expected and what you saw.
3. The debug overlay state (for example F3 on).
4. Steps to reproduce, and the seed if AI is involved.

Claude Code should reproduce it with a test or a scenario before fixing it where possible, and use RenderDoc for GPU problems.

## 4. Manual checklist per milestone

- Starts and quits cleanly, with no errors in the log.
- No OpenGL errors (debug build checks them every frame).
- Window resize and minimise work.
- 60 fps or better in the test scene.
- New behaviour matches the acceptance criteria in `docs/ROADMAP.md`.
- HUD elements match `docs/UI_SPEC.md`.

## 5. Performance checks

- Record frame time in the F1 overlay for the greybox and for Mission 1.
- Budgets: update under 3 ms, render under 10 ms, total under 16.6 ms.
- Use Tracy to find the cause before optimising.

## 6. Playtest notes

Keep a short log in `docs/PROGRESS.md` after each playtest: where players were confused, which guard behaviour felt unfair, which numbers felt wrong. Convert findings into data changes first, code changes second.

## 7. Bug report template

```
Title:
Milestone / build:
Expected:
Actual:
Steps:
Seed / level:
Screenshot or log:
Priority: (blocker / high / medium / low)
```

## 8. Release checks

```
cmake --build --preset windows-release
ctest --preset windows-release -j 8
cpack --preset windows-release
powershell -ExecutionPolicy Bypass -File packaging\check_package.ps1
```

The script unpacks the zip into a folder with a space and Sinhala letters in its name, takes the developer tools off the path and gives the game an empty user folder. It checks the checksum and contents, that the Visual C++ runtime in use is the one in the zip, that the exe does not hold the builder's user name and has its icon, that the main menu and all six missions (on hard) run without a warning in the log, that the log goes to the user folder when it must, that a crash leaves a report, that the game uses its own files wherever it is started from and that a missing one is named. It takes about 15 seconds. `-Keep` leaves the folder with a picture of each run.

It cannot check: a computer without the developer tools or with another graphics card, and what Windows SmartScreen says about an unsigned program.

Keep `nightshift.exe` and `nightshift.pdb` of every version given out. `packaging\find_line.ps1 -Report <file> -Folder <folder with both>` gives the lines of a player's crash report, and the `.dmp` opens in Visual Studio.

The long tests are one test case for each run or mission, so that `ctest -j` can spread them over the cores.
