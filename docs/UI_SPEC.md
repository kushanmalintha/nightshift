# NIGHTSHIFT: UI Specification

The mockups are in `docs/ui/` (`hud.png`, `briefing.png`), with screenshots of the screens as built in M10. Layout numbers below use a 1600 x 900 reference screen. Scale to the real resolution with a single UI scale factor (screen height / 900), keep a 32 px margin at that scale, and support 16:9 to 21:9 by anchoring elements to screen edges.

## 1. Principles

1. The HUD stays quiet. Almost everything is small, dark and edge-anchored. The centre of the screen stays clear.
2. The player must read their own exposure at a glance (visibility meter, noise meter, status banner).
3. Never rely on colour alone. Pair colour with shape, text or position.
4. Every number on screen comes from game state, never from separate UI logic.
5. Panels are semi-transparent dark blocks with a 1 px light border and 4 px corners.

## 2. Style tokens

| Token | Value | Use |
|---|---|---|
| Panel background | `rgba(8, 12, 16, 0.72)` | All HUD panels |
| Panel border | `rgba(255, 255, 255, 0.12)` | All panels |
| Text primary | `#E6EDF3` | Main text |
| Text secondary | `#B4C3CE` | Supporting text |
| Text muted | `#9FB0BC` | Labels |
| Accent (ice blue) | `#8FD3FF` | Undetected state, selection, meters, primary buttons |
| Warning (amber) | `#FFB454` | Suspicious, medium risk |
| Danger (red) | `#FF4A3D` / `#FF7A6A` | Alert, cameras, guards, high risk |
| Success (green) | `#7BE0A8` | Low risk, completed |

Accent colour should be one setting so a colour-blind mode can swap the palette.

Typography: a condensed display face for numbers and titles, and a monospace face for small labels (uppercase, wide letter spacing). In the game both come from the embedded bitmap font, so generate a clean pixel font at 2 sizes of scaling. Minimum label size 12 px at reference scale, and scale up with the UI scale setting.

## 3. In-game HUD (`docs/ui/hud.png`)

### 3.1 Objectives (top left)
Panel 360 px wide at (32, 28). Title "OBJECTIVES". Primary goals first, larger text; the current goal is bold with an accent square marker. "OPTIONAL" section below. Markers: empty square (not done), filled square (done). Completed items stay for 3 s then dim. A new objective flashes for 2 s.

As built in M10: the panel widens if a row needs more than 360 px. A failed optional goal turns red and gets a cross.

### 3.2 Status banner (top centre)
Panel 360 px wide, centred, top 28. Large word with an eye icon, and a line below: "N OF M GUARDS ALERTED".

| State | Text | Colour and icon |
|---|---|---|
| No guard suspicious | UNDETECTED | Accent, crossed-out eye |
| Any guard Suspicious | SUSPECTED | Amber, open eye |
| Any guard Searching | HUNTED | Amber, pulsing |
| Any guard Alert | SPOTTED | Red, pulsing, alarm icon |
| Lockdown | LOCKDOWN | Red, solid, with countdown |

As built in M8 (D-038): the countdown is a third line, "LOCKDOWN IN 42 S", while the alarm rings and before lockdown. "Alerted" counts the guards searching or after the player. The icons are a crossed-out eye, an open eye, a bell (spotted) and a padlock (lockdown). The panel grows if a line needs more than 360 px. A level without guards has no banner. "CHECKPOINT REACHED" shows under the banner for 2 s. M12 adds "GUARD MISSED CHECK-IN" in amber under the banner when a supervisor misses somebody, for the same length of time.

### 3.3 Minimap and clock (top right)
Minimap 220 x 220 at the top right, showing the current floor label, walls, the player (accent arrow), guards (triangles with view cones, colour by state: grey calm, amber suspicious or searching, red alert), cameras (red dot with cone), dogs (diamonds, same colours as guards), the objective (white square). Below it a panel with the in-game clock (left, small) and elapsed mission time (right, large). Only guards the player has seen or heard are shown. Cones are shown only for guards currently seen.

As built in M10: the map shows the whole footprint of the building, north (+Z) up. Walls, lockers and doors of the current floor are drawn. A guard is shown once seen or heard and fades from the map a few seconds later (`hud.json`, `minimap`). Cameras on the floor are always shown, and go grey when switched off. The goal is marked only when it is on the player's floor.

Added in M11: laser gates that are on show as red lines and working sensor areas as amber outlines. A jammed camera is marked without its view cone.

Added in M12: a supervisor's arrow has a ring round it. In the world a supervisor wears a dark red uniform and a metal-coloured cap.

A heavy guard is broader, in olive armour with shoulder plates and a helmet, and is a bigger arrow on the map. Behind one with the baton, within a takedown's reach, the prompt reads "TOO STRONG TO TAKE DOWN" with no key cap, unless there is something else to act on. When a dart or gas is not enough for one, "HEAVY GUARD: ONE DOSE IS NOT ENOUGH" shows in amber under the banner, for as long as the check-in message.

### 3.4 Visibility meter (bottom left)
Panel 420 px wide at (32, bottom 32). Label "VISIBILITY" with the band name on the right (HIDDEN, IN SHADOW, DIM, LIT). Large number (0 to 100, percent). A segmented bar of 20 segments. Scale under the bar: HIDDEN, DIM, LIT at thirds.

| Value | Band label | Bar colour |
|---|---|---|
| 0 to 33 | IN SHADOW | Accent |
| 34 to 66 | DIM | Amber |
| 67 to 100 | LIT | Red |

The bar colour changes and the band label changes together, so colour is never the only signal. The value smooths over 0.15 s. HIDDEN appears on the scale under the bar; the band label is always one of the three in the table. The band limits and smoothing time are in `data/hud.json`.

### 3.5 Noise meter and stance (same panel)
Five rising bars. Lit bars show the current noise level.

| Bars | Radius | Typical action |
|---|---|---|
| 1 | 1 m or less | Standing still |
| 2 | up to 3 m | Crouch-walking |
| 3 | up to 8 m | Walking |
| 4 | up to 14 m | Landing, fast movement |
| 5 | 15 m or more | Running |

Label "NOISE" with LOW (1 or 2 bars), MEDIUM (3), HIGH (4 or 5). The radius includes the floor surface, so walking on carpet shows fewer bars than on metal. A landing stays on the meter for 0.4 s. Stance tag to the right: STANDING, CROUCHING, RUNNING.

### 3.6 Gadget slots (bottom right)
Four 76 x 76 slots with 10 px gaps, numbered 1 to 4, with an icon and the count at the bottom right. The selected slot has a 2 px accent border and a tinted fill. A one-line hint above the row describes the selected gadget. A slot with zero items is dimmed. Cooldowns show as a fill sweep.

As built in M10: keys 1 to 4 select the four gadgets taken in the loadout, in the order they are listed there. Left click or F uses the selected gadget; the lockpick is used with E at a locked door.

Added in M11: smoke bomb and jammer icons. While the jammer runs, "JAMMING n S" shows the time left. With the hook selected and ready, every usable anchor in range gets a ring, larger and in the accent colour when aimed at, and the prompt reads "LMB GRAPPLE". Inside smoke the view is greyed.

Added in M12: the sleep grenade icon and its hint, "SLEEP GRENADE: ALL NEAR IT SLEEP". Its cloud is greenish. A dog is a low four-legged figure with a collar lamp that is lit while it is awake. It has the same awareness ring as a guard, is not counted in the status banner's "N OF M GUARDS", and is a diamond on the map.

### 3.7 Guard awareness indicator (in the world)
A ring above a guard's head that fills as detection builds, with an icon:

| State | Icon | Ring colour |
|---|---|---|
| Noticing | question mark | Amber, fills with detection |
| Searching | question mark | Amber, full |
| Alert | exclamation mark | Red, full |

Label under it (SUSPICIOUS, SEARCHING, ALERT) in the small monospace style. Visible within 30 m and in line of sight, or for any guard that is aware of the player.

As built in M7: the ring is 20 px in radius at reference scale (`data/hud.json`). A guard with nothing on its mind has no ring. One that has only heard something shows an empty ring with the question mark and SUSPICIOUS. A searching guard has a full amber ring, the question mark and SEARCHING; an alerted one a full red ring, the exclamation mark and ALERT. Both show through walls. A returning guard has no label. A ring that would sit behind the status banner hangs just below it (M13).

### 3.8 Off-screen guard marker (left and right edge)
A small panel with an arrow and the distance (for example "GUARD 14 M"), shown for guards that are close (within 20 m), aware of the player, and off screen. The arrow points to their direction.

As built in M10: cameras that are raising the alarm are marked too, as "CAMERA". The distance limit is `edgeMarker.rangeMetres`.

### 3.9 Interaction prompt (centre, below the crosshair)
Key cap on the left (white square, black letter) and a label ("Hack terminal"). For held actions, a thin progress bar fills under the label. The prompt appears within 2.5 m of an interactable object in view.

As built in M9: the prompt sits 110 px below the centre at reference scale. A locked door the player cannot act on shows "Locked" with no key cap. "Take down" appears when behind a guard, "Drop body" whenever a body is carried and nothing else is in view. M10 adds prompts to take an item (with its name), use a keycard, ride a lift (with the floor), hide in a locker and leave it. While the player hides, the screen is dimmed around a slit to look through. M11 adds "Throw breaker" for a breaker switch, which is drawn as a taller box than a light switch. M13 shows "Can't hide while seen", with no key cap, on a locker a guard is watching.

### 3.10 Crosshair
A 8 px dot at the screen centre. It becomes a small ring when over an interactable object.

### 3.11 Damage feedback
A red vignette that scales with recent damage (fades over 1.5 s). Heartbeat audio at health 25 or less (D-044). Both are built.

### 3.12 Mission failed
The view freezes and dims. A centred panel 600 x 260 shows "MISSION FAILED" in red, the reason ("YOU WERE TAKEN DOWN" or "TOO MANY GUARDS SAW YOU"), "ENTER: RETRY FROM CHECKPOINT" and "ESC: ABANDON MISSION".

### 3.13 Subtitles (M13)
Off unless turned on. Up to three short lines in the small style on dark strips, centred above the meters, the newest lowest: for example "(A DOG BARKS - LEFT)". The side is AHEAD, RIGHT, BEHIND or LEFT of where the player looks. A line stays 3 s, longer while its sound keeps coming.

The prompt's key cap and the lockpick hint name the key the player has chosen (M13).

## 4. Mission briefing (`docs/ui/briefing.png`)

Left column: mission number and title, short description, an objectives panel (primary, optional with bonus amounts), and four entry point cards. Each card has a number, name, a one-line note, and a risk tag (LOW RISK green, MEDIUM amber, HIGH RISK red). The selected card has a 2 px accent border and a tinted fill. A card whose requirements are missing is dimmed and shows what is needed.

Right: building section drawn from the level's `floors`. Each floor is a labelled slab with a guard count at its top left. Guard positions are shown as red dots at their route start points, dogs as smaller dots, and the header reads "N GUARDS, M DOGS ON SITE". Entry points are numbered circles on the building edge. The target is an amber diamond. The route from the selected entry to the target is a dashed accent line. Legend in the top right: TARGET, GUARDS, ENTRY.

Buttons bottom right: BACK (outline) and CONTINUE TO LOADOUT (filled accent). Keyboard and gamepad navigation, with a visible focus outline.

## 5. Other screens

### 5.1 As built in M10 and M11

All are keyboard (arrows or W A S D, Enter, Space or E, Esc) and mouse driven, with a light outline around the button that has the focus. Screens outside a mission have a plain dark grid behind them.

| Screen | Contents | Picture |
|---|---|---|
| Main menu | Title, then RESUME MISSION with its name, difficulty and time (if one was left part way), CONTINUE (if there is a save), NEW GAME (asks a second time if it would erase a save), SETTINGS (M13), QUIT. The version bottom right (M14) | `ui/menu.png` |
| Jobs | Shown after NEW GAME or CONTINUE: each mission with its number, name, description and DONE (with best time), READY or LOCKED. A finished one shows its three medals and the hardest difficulty it was finished on (M13). Funds and UPGRADES bottom right | `ui/missions.png` |
| Briefing | Section 4. Esc or BACK returns to the job list. EASY, NORMAL and HARD beside BACK, with a line saying what the choice does; the section shows the guards of that choice (M13) | `ui/briefing_built.png` |
| Loadout | A card for each of the eight gadgets, those not yet handed out marked NOT YOURS YET; four are taken. START MISSION is dimmed until four are chosen, including any the entry needs, and says what is missing | `ui/loadout.png` |
| Pause | RESUME, RESTART FROM CHECKPOINT, SETTINGS (M13), ABANDON MISSION, QUIT GAME over the frozen view | `ui/pause.png` |
| Mission failed | Section 3.12 | `ui/failed.png` |
| Debrief | Pay: payout, each optional goal, loot, total and funds now. A replay also shows what was paid for the job before and what is paid now. Time against the target time, the difficulty, three medals, CONTINUE | `ui/debrief.png` |

The record on the main menu has one line for each finished mission: name, medals and best time. A medal is a diamond, lit when earned, in the order unseen, no takedowns, under the target time.

The text is in integer font pixels, so at some window sizes it is wider than the layout allows. Titles, buttons and card text then shrink to fit.

### 5.2 Upgrades (M13)

Opened by UPGRADES on the job list, left by BACK or Esc to the same place. Funds top right. One card for each upgrade: picture, name, what the next level does, a mark for each level (lit once bought), the price and one of BUY, NOT ENOUGH, ALL BOUGHT or NOT YOURS YET. A purchase is chosen twice: the first time the card asks with PRESS AGAIN, and looking away takes it back. A line under the cards says how replays pay. Picture: `ui/shop.png`.

Design any new screen in the same style before building it.

### 5.3 Settings (M13)

Opened from the main menu and the pause menu, and left by BACK or Esc to the same place. A row of four tabs (CONTROLS, AUDIO, GRAPHICS, ACCESSIBILITY), one row for each setting under them, RESET THIS TAB bottom left and BACK bottom right. Nothing scrolls. Changes apply at once. Picture: `ui/settings.png`.

| Tab | Rows |
|---|---|
| Controls | Thirteen actions with two key cells each (KEY and OR), mouse sensitivity, invert mouse |
| Audio | Master, effects and music volume |
| Graphics | Display (window or fullscreen), window size, vertical sync, field of view, glow around lamps |
| Accessibility | Colour-blind palette, size of the in-game display, subtitles, reduce motion, crouch key (hold or press), run key |

Up and down move between the tabs, the rows and the two buttons. Left and right change the tab, the value or the key cell. Enter or a click on a key cell waits for a key ("PRESS A KEY"): Esc cancels, Backspace or Delete empties the cell. Delete also empties the focused cell without waiting. An action with no key shows NOT SET in amber. Values have an arrow at each end, and sliders a bar and the number.

## 6. Accessibility

- Colour-blind mode swaps accent, amber, red and green for a safe palette and keeps all icons and labels. In the world it recolours laser beams and the signal lamps of cameras, sensors and lifts to match (M13).
- UI scale setting from 80% to 150%.
- Subtitles for important sounds (alarm, radio) in a small text line.
- Remappable controls. Hold-to-toggle options for crouch and run.
- Reduce motion option turns off pulsing and screen shake.

## 7. Implementation notes

- Draw the HUD with the 2D batch and bitmap font in `render`. Layout code lives in `ui`.
- `ui` reads a `HudState` struct built by `game` each tick. It never reads AI or world objects directly.
- All text and numbers are formatted in one place so they can be localised later.
- The in-game level editor and debug panels use Dear ImGui and do not follow this style.
