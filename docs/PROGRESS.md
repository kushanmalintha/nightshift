# NIGHTSHIFT: Progress

Claude Code: read this file at the start of every session and update it at the end. Keep it short and current. Move finished detail into the session log, not the status block.

## Status

- Current milestone: none. Every milestone of the roadmap, M0 to M14, is done
- State: 1.0.1 is published: https://github.com/kushanmalintha/nightshift/releases/tag/v1.0.1
- Last updated: 2026-12-29
- Version: 1.0.1. `v1.0.0` and `v1.0.1` are tagged and pushed; only 1.0.1 has a release. The program, `.pdb` and zip of each are kept in `build/releases/`, which git ignores
- Build: debug and release build with no warnings (VS 2026 Build Tools, MSVC 19.52, CMake 4.5.2)
- Tests: 463 of 463 pass in debug and release

## Milestone checklist

- [x] M0 Project setup
- [x] M1 Window and a lit cube
- [x] M2 First-person camera and greybox world
- [x] M3 Collision and player movement
- [x] M4 Shadow-mapped lighting
- [x] M5 Visibility meter
- [x] M6 Patrolling guard
- [x] M7 Senses
- [x] M8 Alert state machine
- [x] M9 Interactions, gadgets and audio
- [x] M10 Mission 1 playable
- [x] M11 Missions 2 and 3
- [x] M12 Missions 4 to 6
- [x] M12.5 Visual upgrade
- [x] M13 Progression and polish
- [x] M14 Release preparation

## In progress

Nothing.

## Next step

Still untried by anyone: running the zip on another computer (K-041), playing a mission on Easy or Hard (K-039) and listening to the sound (K-037). Fixes go into a new version, not into the 1.0.1 tag. Otherwise work comes from what players report, the open issues below or the parking lot of `docs/ROADMAP.md`.

## Known issues

| ID | Description | How to reproduce | Priority | Status |
|---|---|---|---|---|
| K-001 | The project is inside OneDrive, so `build/` is synced too. This can slow builds or lock files. Incremental debug builds have twice failed with `LNK1235` (corrupt library); `--clean-first` fixes it. Script edits have also hit a brief file lock. | Build with OneDrive sync running | low | Open |
| K-002 | No test covers a failing `NS_ASSERT` (it aborts the process). | n/a | low | Fixed in M14: a small program is made to fail one, and its crash report is read |
| K-003 | The picture freezes while the window edge is being dragged (Windows blocks the event loop). | Drag the window border | low | Open |
| K-006 | `stairs` and `ramp` level geometry are not loaded. Steps are built from boxes. | Use `type: stairs` | medium | Fixed in M10 |
| K-007 | The "open door" prompt appears only in the debug panel, so release builds show none. | Run a release build | low | Fixed in M9 |
| K-008 | No fall damage yet. | Fall from a height | low | Fixed in M8 |
| K-009 | Only the first 16 lights of a level are used (a warning is logged). | Load a level with 17 lights | medium | Fixed in M10 (64, D-053) |
| K-010 | Lamps have no visible fixture, so light and reflections have no visible source. | Look up in any room | low | Fixed in M9 |
| K-011 | A guard's body casts a shadow on screen that the visibility value does not count. | Stand with a guard between you and a lamp | medium | Fixed in M7 (one box per guard, so not exact at the edges) |
| K-012 | Guards walk through each other. Seen clearly when several chase at once. | Give two guards crossing routes, or wait for a lockdown | medium | Fixed in M10 (D-051) |
| K-013 | Guards cannot change floor: a navigation grid covers one floor height. | Route a guard between floors | medium | Fixed in M10 (D-047) |
| K-014 | Sound goes in a straight line, so it is muffled by a wall even when it could come round through an open door. | Walk in a room, guard in the corridor beside its open door | low | Open (D-033) |
| K-015 | A guard that has detected the player only stares. | Stand in the guard's view | medium | Fixed in M8 |
| K-016 | A guard's blow has no animation: only the red edges show it. | Let a guard reach you | low | Fixed in M9 |
| K-017 | No marker for an aware guard that is off screen (UI_SPEC 3.8). | Turn your back on a chasing guard | medium | Fixed in M10 |
| K-018 | The ring over a guard very close by can sit behind the status banner. | Let a guard reach you | low | Fixed in M13: the ring is pushed below the banner (D-086). Unit tested, not seen in play |
| K-019 | In the greybox, a player who stays at the start point is caught in about 16 s. | Start and do not move | low | Test level. Mission 1 starts are tested safe for 90 s |
| K-020 | The player cannot hide in a locker (GDD section 4); only bodies can. | Look at an empty-handed locker | medium | Fixed in M10 (D-049) |
| K-021 | Getting into a locker while a guard is looking does nothing, with no message. | Press E at a locker while seen | low | Fixed in M13: the prompt says why (D-086). Unit tested, not seen in play |
| K-022 | A mission in progress is lost on quitting: checkpoints are not written to disk. | Quit mid-mission | low | Fixed in M13: the last checkpoint is kept on disk (D-087) |
| K-023 | No settings screen, so volume and mouse sensitivity are changed in `data/`. | Look in the menus | medium | Fixed in M13 |
| K-024 | Leaning round corners (GDD section 4) is not built and is in no milestone. | n/a | low | Open |
| K-025 | The stairwell leads to floor 14 without crossing the other floors, so Mission 1 is shorter than designed. | Take the stairs from any entry | low | Accepted (D-055) |

| K-026 | Harbor Vault has not been played by a person: length, difficulty and fairness are unknown, as is how the new gadgets feel and sound. | Play Mission 2 | medium | Fixed: the user played it and reported it fine |
| K-027 | Glass Museum has not been played by a person: length (target 20 min), difficulty, fairness with 10 guards and the breaker puzzle are unknown. | Play Mission 3 | medium | Fixed: the user played it and reported it fine |
| K-028 | The debug build is below 60 fps at 1920x1080 on the later missions (59, 47, 37, 46, 28 and 22 fps for Missions 1 to 6 from the start). Release is well above. | Run the debug build | low | Fixed in M13 (D-085): 84 to 179 fps on Missions 1 to 5 and 58 to 73 on Mission 6, from the way in on hard at 1920x1055; the low figure was with the laptop hot |
| K-029 | Black Site has not been played by a person: length (target 22 min), difficulty, fairness with 12 guards and whether the radio check-ins can be worked with are unknown. | Play Mission 4 | medium | Fixed: the user played it and found no issues |
| K-030 | A full debug test run takes about 12 minutes with eight at once, nearly all of it the noisy runs of Missions 3 to 6. | `ctest --preset windows-debug -j 8` | low | Better in M14: 5 min 15 s for debug with seven at once, beside the release run, which takes about 1 minute |
| K-031 | Skyline Estate has not been played by a person: length (target 25 min), difficulty, whether the dogs are fair and can be darted or gassed in time, and how loud gravel is are unknown. | Play Mission 5 | medium | Fixed: the user played it and found no issues |
| K-032 | The puffs of the gas and smoke clouds are drawn on the far side of a wall that stops their effect. | Throw a sleep grenade beside a wall | low | Fixed in M13 (D-086). Unit tested, not seen in play |
| K-033 | Helix Core has not been played by a person: length (target 30 min), difficulty, whether heavy guards are fair with six darts and two grenades, and the breaker puzzle are unknown. | Play Mission 6 | medium | Fixed: the user played it and found no issues |
| K-035 | The radio call for a missing guard was silent: a placed sound with no range was out of earshot everywhere. | Take down a guard and wait for the supervisor's check-in | medium | Fixed in M13, tested |
| K-036 | The colour-blind palette changes the HUD and menus only: laser beams and the lamps on cameras and lifts keep their red and green. | Turn the palette on | low | Fixed in M13 (D-086) |
| K-037 | Nobody has heard the music, its volume levels or the fixed radio call. | Play with sound | medium | Open |
| K-038 | The record on the main menu ran out of its panel once five or more missions were finished. | Finish five missions and look at the main menu | low | Fixed in M13 |
| K-039 | Nobody has played Easy or Hard: where the added guards and checkpoints are, whether Hard is fair and whether the prices are right are unknown. The guards' rounds and the safety of every way in are tested. | Play a mission on each | medium | Open |
| K-034 | Gloss shows only where a lamp or torch reflects: there are no reflections of the room (D-075). The gloss on heavy guards' armour is faint in the one view checked. | Look at a polished floor or a heavy guard | low | Open |
| K-040 | In the noisy test runs of Missions 4 to 6, four of the five runs never get caught by a guard, so they test less than those of Missions 1 to 3. The same was true before the runs were split. | Count what `noisyRun` returns | low | Open |
| K-041 | The zip has only run on the computer it was built on, though without the developer tools on the path and with the runtime from the zip. Another graphics card, Windows 10 and the SmartScreen warning are untried. | Run it on another computer | medium | Open |
| K-042 | The program has the plain Windows icon. | Look at `nightshift.exe` in Explorer | low | Fixed in 1.0.1 (D-093) |

## Open questions

1. Creeping up for a takedown: crouch-walking is heard at 3 m on concrete and 1.5 m on carpet, the baton reaches 1.4 m, and crouching (1.8 m/s) is slower than a patrol (2.5 m/s). So in practice it works on a guard standing still on carpet. Try it by hand, then tune `noise.json` or `gadgets.json`.

## Session log

Add the newest entry at the top.

### 2026-12-29: 1.0.1 published
- The user asked for 1.0.1 to be published on GitHub. Done with the GitHub CLI, installed with winget for this and signed in by the user.
- Checked: the zip downloads without signing in and fits its checksum. The line ending in the `.sha256` file was changed first, because `sha256sum -c` could not read the one CPack writes.

### 2026-12-29: M14 accepted
- The user asked for M14 to be marked done (D-094). That finishes the roadmap.
- K-037, K-039 and K-041 stay open: nobody has reported on the sound, on Easy and Hard, or on the zip on another computer.

### 2026-12-29: an icon, for 1.0.1
- `packaging/make_icon.cpp` draws the icon during the build, in nine sizes: a lamp's cone of light and a figure just outside it, a design the user approved (D-093, K-042). Explorer and the game's window both show it.
- The version is 1.0.1, because `v1.0.0` was tagged without it.
- Checked: looked at five sizes taken from the program, on light and on dark, and at the icon of the running window. The package check now looks for it.

### 2026-12-29: M14 release preparation
- The user asked to start M14, which is taken as accepting M13 (D-088).
- A zip for players, made by CPack, with the Visual C++ runtime, a README and the libraries' licences (D-089). The release build has no console window, has version information, handles any letters in folder names and asks laptops for the faster graphics chip. The version is on the main menu.
- Crash reports with a dump, and a window for errors that end the game (D-090). `--crash-test` tries it and `packaging/find_line.ps1` turns a player's report into lines of code.
- Logs and screenshots go to the user's folder if the game may not write beside itself.
- Found and fixed: the exe held the full path of its `.pdb`, and so the builder's Windows user name. The game also preferred `data/` of the folder it was started from to its own.
- Balance: target times of Missions 1 and 2 cut to 9 and 13 minutes (D-091).
- The project is under the MIT licence, chosen by the user (D-092).
- README brought up to date, with pictures of the game in place of the mockup.
- Tests: every run of the noisy tests, and every mission of two difficulty tests, is now a test case of its own, so that they go side by side (K-030). Each noisy run has its own random numbers in place of one stream for all five; how often guards catch the runner was compared and is about the same. Test folders carry the process number, so debug and release can be tested at once.
- Changed on purpose: the target time tests of Missions 1 and 2.
- Checked: `packaging/check_package.ps1` passes (contents, all six missions on hard, crash report, user folder, missing file). Every kind of crash has a test. Release at 1920x1080 on hard, from the first way in, no vsync, RTX 2050: 107 to 260 fps. Debug: 0 OpenGL errors on Missions 1 and 6.
- Not checked by anyone: the zip on another computer (K-041).

### 2026-12-29: M13 part 3, performance and known bugs
- Debug build: much faster (D-085, K-028). From the way in on hard at 1920x1055 it is above 60 fps on Missions 1 to 5 and 58 to 73 on Mission 6, depending on how hot the laptop is. Release measured 66 to 145 at the same size. The debug test run takes 6 to 8 minutes, down from about 12 (K-030).
- The guard ring stays below the banner, a locker says why it cannot be used while seen, and smoke and gas puffs stop at walls (K-018, K-021, K-032, D-086). Laser beams and lamps take the colour-blind colours (K-036).
- A mission left part way is kept at its last checkpoint and offered on the main menu (K-022, D-087). Before the first checkpoint nothing is kept.
- Checked: tests run each of the six missions on from a resumed checkpoint and compare it with the original. In the running game, on a copy of the data with a checkpoint added at the roof entry: quit, resume, abandon, and a saved mission set aside after the level file changed.
- Not checked by anyone: the ring, the locker prompt and the puffs at a wall in play; resuming from a real stairwell checkpoint with guards nearby.

### 2026-12-28: M13 part 2, shop, money and difficulty
- Upgrade shop on the job list (UI_SPEC 5.2) with seven upgrades, $2,000 to $8,000 a level. A replay pays only what beats the best run so far, and the debrief shows it (D-084).
- Easy, Normal or Hard at each briefing. Detection speed is in `data/difficulty.json`; guards and checkpoints for Easy and Hard are placed by hand in all six missions, with 18 added guards on Hard (D-083). Normal is unchanged.
- The job list shows each finished mission's medals and the hardest difficulty; the main menu record is one line a mission (K-038).
- Save version 2, `economy.json` version 2. A version 1 save is read and keeps its money; checked on a copy of the user's own save.
- Changed on purpose: the payment test now expects nothing for a second run of the same worth. The flashlight limit is 24.
- Checked in the running game: screenshots of the shop, briefing, job list, main menu, loadout and a replay's debrief; two purchases made with posted keys and read back from the save; a Hard start of Helix Core with 0 OpenGL errors. Frame rate from a way in, no vsync: Helix Core 283 fps on Normal and 251 on Hard, Skyline Estate 333 and 309.
- Not checked by anyone: playing Easy or Hard, and clicking the shop with a real mouse (K-039).
- Next: the user tries it, then part 3.

### 2026-12-28: M13 part 1, settings and accessibility
- The user chose three parts, a shop with upgrades only, difficulty at each briefing and a tabbed settings screen (D-078).
- Settings screen (UI_SPEC 5.3) on the main and pause menus: key bindings for thirteen actions, mouse, volumes, display, field of view, glow, colour-blind palette, display size, subtitles, reduce motion, hold or press for crouch and run. `data/settings.json` for the defaults, the player's own in `%LOCALAPPDATA%` (D-079, D-080, D-081).
- Added the music of GDD section 15, which the music volume needs (D-082).
- Found and fixed: the missed check-in radio call had never been audible (K-035).
- `app.json` version 9, `hud.json` version 5, `audio.json` version 2. Changed on purpose: the unknown-version tests of the app config and audio settings use the next numbers, and the mission sound test counts the music.
- Checked in the running game by posted keys and screenshots: all four tabs, fullscreen and back, a window size, rebinding, the saved file, moving on a rebound key, press to crouch, a fullscreen start, the display at 150 percent with the colour-blind palette, 0 OpenGL errors. This found the focus jumping under a still mouse when the window changed (fixed) and captions drawn with `?` for brackets the font lacks (fixed).
- Subtitles were viewed by a temporary line, not from real sounds.
- Not checked by anyone: clicking the screen with a real mouse, binding a mouse button in the running game, the music and other sound, and whether the new options feel right in play.
- Next: the user tries it, then part 2.

### 2026-12-28: M12.5 accepted
- The user ran the release build and asked for M12.5 to be marked done (D-077). No changes to the look were asked for.
- K-034 (no room reflections, faint gloss on heavy armour) stays open.
- Next: M13.

### 2026-12-28: M12.5 visual upgrade
- The user asked for PBR textures, clear coat, emissive bloom and colour grading before M13, and chose a restrained look (D-073).
- Linear HDR target with a post pass: tone curve, bloom and a colour grade per mission (D-074). Smoke is drawn after it and looks as before.
- Lamps now glow in their own colour and bloom, as do lenses, screens and pickups.
- GGX shading with generated normal and surface maps and a clear coat (D-075). New `polished` floor material in four missions, playing as concrete (D-076).
- `app.json` version 8, `noise.json` version 6. Changed on purpose: the app config unknown-version test uses 9.
- Checked: tests pass; 0 OpenGL errors in debug on all six missions, with F3, F6, F8, shader reload and two window sizes; screenshots before and after at fixed views. Dark tones are 1 to 3 levels of 255 darker than before; a lit metal door is about 8% darker.
- Release, no vsync, RTX 2050: 102 to 270 fps across 15 views, in a 1920x1055 window (106 to 293 before).
- Not checked by anyone: playing with the new look, gloss and bloom in motion (sparkle, flicker), and a real smoke bomb or sleep grenade (a cloud was placed by a temporary line).
- Next: the user judges the look.

### 2026-12-28: M12 accepted
- The user played all the missions and found no issues, so M12 is accepted (D-072).
- Next: M13.

### 2026-12-28: M12 part 3, heavy guards and Helix Core
- The user started part 3 without reporting on Black Site or Skyline Estate, so K-029 and K-031 stay open.
- Heavy guard type (D-069). The user chose no takedown, that one dart leaves it alerted and searching, and that sleep gas counts as one dart. New armoured figure, bigger map arrow, "TOO STRONG TO TAKE DOWN" prompt and a message when one dose is not enough.
- 20 flashlights (D-070), so the shader holds 52 lights.
- Helix Core (`data/missions/mission_06.json`): three floors in a fenced yard, 16 guards (4 heavy, 2 supervisors), 2 dogs, 2 reinforcements, 5 cameras, gates and grids, 3 sensors, breakers, consoles, a lift and a hook ring, four ways in (D-071). Sixth job of `campaign.json`.
- `guards.json` version 9. Changed on purpose: the unknown-version test uses 10.
- Checked by tests: it loads cleanly, starts are safe for 90 s, guards, dogs and reinforcements can walk their rounds, a scripted player completes it from all four entries by the card or the consoles (guards and dogs removed), and five long noisy runs with them do not crash. Heavy guard rules have their own tests.
- Checked by screenshots: briefing, the yard, a heavy guard, the server hall, operations and the vault door. The briefing description was shortened to fit.
- Release, no vsync, RTX 2050, 1920x1080: 101 to 258 fps across six views. Debug 22 fps from the start, 0 OpenGL errors.
- Not checked by anyone: a playthrough, being hunted by heavy guards in the running game, the new prompt and message on screen, and the breaker puzzle by hand.
- Next: playtests of Missions 4 to 6, then M13.

### 2026-12-28: M12 part 2, dogs, the sleep grenade and Skyline Estate
- The user started part 2 without reporting on Black Site, so K-029 stays open.
- Guard dogs, type `dog` (D-067). The user chose that they bark, chase and bite lightly, and that only a dart or the sleep grenade stops one. New figure, sounds and diamond map marker.
- Sleep grenade, the eighth gadget, unlocked with Mission 5 (D-066). Grass and gravel surfaces.
- Skyline Estate (`data/missions/mission_05.json`): a two-storey house in 64 by 56 m of grounds, 13 guards and a supervisor, four dogs, two reinforcements, four cameras, a gallery gate, two grids and a beam, three sensors, four ways in (D-068).
- File versions: `guards.json` 8, `gadgets.json` 3, `player.json` 5, `noise.json` 5, `app.json` 7. Changed on purpose: the unknown-version tests of guards, gadgets and app config use the next numbers.
- Checked by tests: it loads cleanly, starts are safe for 90 s, guards, dogs and reinforcements can walk their rounds, a scripted player completes it from all four entries by the key card or by the consoles (guards and dogs removed), and five long noisy runs with them do not crash. Dog and grenade behaviour has its own tests.
- Checked by screenshots: briefing, loadout with eight cards, the grounds, a dog, the hall, gallery and study, and a gas cloud (placed by a temporary line).
- Release, no vsync, RTX 2050, 1920x1080: 160 to 272 fps across seven views. Debug 28 fps from the start, 0 OpenGL errors.
- Not checked by anyone: a playthrough, being found by a dog or throwing the grenade in the running game, and how the new sounds are to hear.
- Next: playtest of Black Site and Skyline Estate.

### 2026-12-28: M12 part 1, supervisors and Black Site
- The user reported Glass Museum fine, so M11 is accepted. They chose to build M12 in three parts (D-063).
- `supervisor` guard type, which inherits `patrol`. It radios in every 30 s; a guard who is down is then missed, and the three nearest free guards search that guard's patrol (D-064, chosen by the user). New sounds, a "GUARD MISSED CHECK-IN" message, a red uniform and a ringed map arrow.
- Black Site (`data/missions/mission_04.json`): three floors under ground, two supervisors and ten guards with two reinforcements, four cameras, two laser gates and two grids, four sensors, four ways in (D-065). Fourth job of `campaign.json`.
- `guards.json` version 7. Changed on purpose: the unknown-version test uses 8, and the test bot waits up to 20 s for a gate, so that it can sit out a jam.
- Checked by tests: it loads cleanly, starts are safe for 90 s, rounds can be walked, taking down any one of the twelve guards is noticed and searched for, a scripted player completes it from all four entries by the card and jammer or by the consoles (guards removed), and five long noisy runs with guards do not crash.
- Checked by screenshots: briefing, the starts, each floor, containment, the security room, the office, the supervisor, and (forced on for the picture) the missed check-in message and map ring. The starts were turned to face their doors.
- Release, no vsync, RTX 2050, 1920x1080: 107 to 331 fps across six views. Debug 46 fps from the start, 0 OpenGL errors.
- Not checked by anyone: a playthrough, getting missed and searched for in the running game, and how the radio sounds.
- Next: playtest of Black Site.

### 2026-12-28: M11 part 2, Glass Museum
- The user played Harbor Vault and reported it fine.
- Glass Museum (`data/missions/mission_03.json`): three storeys, ten guards and two reinforcements, four cameras, three light grids in the treasure room and two beams upstairs, four sensors, three anchors, four ways in. Third job of `campaign.json`.
- New breaker switch for the lighting puzzle, chosen by the user (D-061). Glass is opaque (D-062).
- Checked by tests: it loads cleanly, starts are safe for 90 s, rounds can be walked, anchors can be reached, exactly one set of breakers darkens the hall (and the visibility value there falls from dim or lit to hidden), all breakers can be thrown, the low beam can be jumped, a scripted player completes it from all four entries by the card and jammer or by the consoles (guards removed), and five long noisy runs with guards do not crash.
- Checked by screenshots: mission select, briefing and several views. This found two starts facing a blank wall, a hedge blocking half of another, and a console that hid the hall from the breakers; all changed.
- Release, no vsync, RTX 2050, 1920x1080: 124 to 180 fps across six views. 0 OpenGL errors in debug.
- Not checked by anyone: a playthrough, solving the breaker puzzle by hand, and jumping or crouching through the beams by hand.
- Next: playtest of Mission 3.

### 2026-12-28: M11 part 1, gadgets and Harbor Vault
- Smoke bomb, camera jammer, grappling hook on marked anchors, laser gates and alarm sensors.
- Mission select, `data/campaign.json`, and Harbor Vault (`data/missions/mission_02.json`): three storeys, eight guards and two reinforcements, three cameras, three laser gates, three sensors, four anchors, four ways in.
- `guards.json` version 6, `gadgets.json` version 2, `noise.json` version 4, `app.json` version 6.
- Changed on purpose: the unknown-version tests use guards 7 and gadgets 3; the palette test lets the amber anchor glow; the app config test reads `campaign`; the Mission 1 test bot moved to `tests/mission_bot.h`.
- Checked by tests: Harbor Vault loads cleanly, its starts are safe for 90 s, rounds can be walked, anchors can be reached, a scripted player completes it from all four entries (guards removed), and five long noisy runs with guards do not crash.
- Checked by screenshots: the new screens, the level, laser gates, sensor outline, anchor ring and smoke. This found the sensor outline drawn under the floor and four layout faults; all fixed.
- Release, no vsync, RTX 2050, 1920x1055: 159 to 570 fps across five views. 0 OpenGL errors in debug, with and without smoke.
- Not checked by anyone: a playthrough, using the hook, smoke and jammer in the running game, and how any of it sounds.
- Decisions D-056 to D-060.
- Next: playtest of Mission 2.

### 2026-12-28: M10 playtest and acceptance
- The user played the release build twice. The second run finished the mission in 8 min 44 s (save file): detected, a guard knocked out, loot taken, $6,500, the time medal only.
- The user judged the game okay as it is, so M10 is accepted, including the HUD and menus (D-055). No bugs were reported.
- Of the acceptance criteria, the 15 to 25 minute length was not met and was dropped. Earning the optional goals has only been tested, not played. Five playthroughs without a crash were covered by scripted and automated runs, not five by hand.
- Next: begin M11.

### 2026-12-27: M10 Mission 1 playable
- Meridian Tower (`data/missions/mission_01.json`): six floors, six guards and two reinforcements, two cameras, four ways in, vault, data core, keycard, loot, lifts and stairs.
- Layered navigation and stairs, guards that step round each other, security cameras, objectives and optional goals, items, lifts, hiding in lockers, grappling hook as a loadout item.
- Main menu, briefing, loadout, pause, failed and debrief screens; objectives, minimap, clock and off-screen markers on the HUD; save file; `data/economy.json`.
- Frame rate: only the lamps in view are drawn, and a depth pass runs first. Release, no vsync, RTX 2050, at 1920x1080: 130 to 200 fps across the floors (54 before the depth pass on floor 14).
- Changed on purpose: the guards unknown-version test uses version 6; the test that stairs are skipped became tests that stairs and ramps load; the font test now expects lowercase glyphs; the palette test allows pickups to glow; the HUD action test covers the new actions.
- Checked by tests: the shipped level loads cleanly, starts are safe for 90 s, rounds can be walked, a scripted player completes the mission from all four entries (guards removed), and five long noisy runs with guards (caught and restarted many times) do not crash.
- Checked in the running game: screenshots of every screen and several floors; five rounds of menu, briefing, loadout, play, pause, restart and abandon by posted key messages; no OpenGL errors.
- Not checked by anyone: a complete playthrough by a person, its length, difficulty and fairness with guards, how it sounds, mouse look and clicking in menus, and finishing a mission in the running game (the debrief was viewed directly).
- Fixed an M9 test name with a semicolon, which CTest had split into two entries that ran nothing.
- Decisions D-046 to D-054.
- Next: playtest.

### 2026-12-27: M9 Interactions, gadgets and audio
- Interaction prompts, lockpicking (sealed doors too), terminal hacking, takedown from behind, carrying and hiding bodies.
- Inventory and four gadgets: stun baton, dart pistol, coins, lockpick. Darts also break lamps. HUD gadget slots, crosshair and prompt.
- Synthesized sound through miniaudio: footsteps by surface, doors, tools, guard voices, alarm, hum, heartbeat; positional, muffled by walls.
- New `data/gadgets.json` and `data/audio.json`; `player.json` and `guards.json` are version 4. The greybox gains two lockers and a terminal, and its exit door is lock tier 2.
- Changed on purpose: the guards unknown-version test uses version 5, and the HUD meter layout test now allows for the gadget row and centre dot.
- Checked in the running game by screenshots and key messages: takedown, carry, hide, dart, coin, lockpick and hack, 0 OpenGL errors, audio device opens and the mixer produces output. Carry and hide were done in a copy of the data with a low eye height, because the script cannot look down.
- Speed without vsync on an RTX 2050 at 1280x720, release: 906 fps.
- Not checked by anyone yet: how any of it sounds (nobody has listened), and whether it feels fair and usable to a person playing. Shooting out a lamp and putting a body down are only tested.
- Decisions D-040 to D-045.
- Next: begin M10.

### 2026-12-27: M8 Alert state machine
- `ai/alert`: the five states and every exit. Guards search, chase, strike, call each other and return to their route.
- `game::Session` now runs the mission without a window: alarm, lockdown (doors sealed, reinforcements arrive), failure (health 0 or three guards), checkpoints.
- Health, healing and fall damage. HUD status banner, red damage edges, checkpoint message and a plain failure screen (Enter retries).
- `guards.json`, `player.json` and `hud.json` are version 3. Levels gain `checkpoints` and `reinforcements`; the greybox has two of each.
- Changed on purpose: a guard that detects the player now gives chase, so two senses tests expect that instead of staring, and the unknown-version test uses version 4.
- Checked in the running game by screenshots: chase, damage, both failures, Enter to retry, lockdown with three guards (with a copy of the data set to a 6 s lockdown and harmless guards), 0 OpenGL errors.
- Speed without vsync on an RTX 2050 at 1280x720, release: 885 fps with one guard, 658 with three.
- Not checked by anyone yet: whether chasing, searching and the timers feel fair to a person playing. Walking to a checkpoint in the running game is only tested.
- Decisions D-034 to D-038.
- Next: begin M9.

### 2026-12-27: M7 Senses
- `ai/senses`: sight (wedge, raycasts, awareness from the visibility value, distance and movement, close awareness) and hearing (walls and closed doors muffle).
- Guards stop to look at what they notice and walk over to a coin. Movement makes noise events.
- Awareness ring over the guard, F3 views and last noticed places, new F4 noise view. Guards' bodies now shade the player (K-011).
- `guards.json` version 2, `noise.json` version 2 (`wallMultiplierPerMetre` replaces the wall field), `hud.json` version 2.
- Roadmap scenarios are tests: unseen at 4 m in shadow, detected in 0.8 s at 5 m in light, running heard at 18 m and not through a closed door, a coin draws a guard.
- Checked in the running game by screenshots and key messages: ring filling and full, hearing and turning round, F3 and F4, 45 s of undisturbed patrol, 0 OpenGL errors.
- Speed without vsync on an RTX 2050 at 1280x720: 710 fps release, 369 debug.
- In the greybox, a player who stays at the start point is seen by the guard within seconds (lit corridor, straight line of sight).
- Not checked by anyone yet: whether detection and hearing feel fair to a person playing. No coin can be thrown in the game until M9, so that reaction is only tested.
- Decisions D-030 to D-033.
- Next: begin M8.

### 2026-12-27: M6 Patrolling guard
- `world::NavGrid` from the level geometry and `ai::findPath` (A* with smoothing).
- Guards walk routes from the level JSON with waits and look directions, open unlocked doors and close them behind. New `data/guards.json`. The greybox has one guard.
- Blocky guard with a code-driven walk and a flashlight that casts shadows and counts in the visibility value. F3 guard view, F8 grid view.
- Guard and player are solid to each other.
- Tests found that a guard spawned on its first route point never counted as arrived; fixed. A run also showed shadow maps redrawn for a standing guard (rounding in interpolation, also true of an open door); fixed.
- Checked in the running game by screenshots and key messages: guard standing, walking and coming through a door, both debug views, walking into the guard, 40 s of patrol with 0 OpenGL errors.
- Speed without vsync on an RTX 2050 at 1280x720: 621 fps release and 323 debug with the guard, 204 and 102 with eight.
- Not checked by anyone yet: how the guard looks and moves to a person playing.
- Decisions D-027 to D-029.
- Next: begin M7.

### 2026-12-27: M5 Visibility meter
- `world::visibility`: light at three body heights with the renderer's falloff, cones, lamp levels and shadow blocking.
- HUD panel (bottom left): value, band, segmented bar, noise bars and stance, drawn with our own pixel font. F2 debug view.
- Noise radius from movement and floor surface (`data/noise.json`), ready for hearing in M7.
- `data/app.json` version 5 (`lighting`), `data/player.json` version 2 (`visibility`), new `data/hud.json`.
- Checked by screenshots: 100 under a corridor lamp, 63 still in the store room, 23 between lamps, 6 behind a server rack; walking, crouching, landing and F2 by key messages.
- Not seen in the running game: the RUNNING tag and run noise, because posted messages cannot hold Shift. Unit tests cover them.
- Decisions D-024 to D-026.
- Next: begin M6.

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
