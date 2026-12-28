# NIGHTSHIFT: Game Design Document

Status: draft v1. The numbers here are starting values. The source of truth for numbers is `data/*.json`. If this document and the data files disagree, the data files win. Update this document afterwards.

## 1. Vision

A first-person 3D stealth game. You are a thief breaking into a corporate tower at night. Guards patrol set routes, but they react to what they see and hear. You win by planning, watching and moving through shadow, not by fighting. Open combat is a losing option.

## 2. Design pillars

1. **Light is the main rule.** Shadow hides you and light exposes you. The player can change the light (shoot or cut lamps).
2. **Sound matters.** How you move and what you touch decides who hears you.
3. **Readable guards.** The player can always tell what a guard knows, from awareness indicators and clear behaviour.
4. **Plan, then improvise.** Routes can be learned, but a distraction or mistake forces quick decisions.
5. **Fair failure.** Getting caught is always explained by something the player could see.

## 3. Core loop

Watch a guard's route from cover, learn the timing, move through a gap, deal with an obstacle (lock, terminal, camera, light), reach the target, escape. Between missions: debrief, earn money, buy gear.

## 4. Game flow

Main menu, mission select, briefing (map, goals, entry point), loadout, mission (infiltrate, reach target, escape), debrief (pay, bonuses, unlocks), back to the main menu. The mockups are in `docs/ui/`.

## 5. Player

| Stat | Value |
|---|---|
| Health | 100 |
| Health recovery | Heals up to the next 25-point step over time. Medkits restore the rest |
| Walk speed | 3.5 m/s |
| Run speed | 6 m/s |
| Crouch speed | 1.8 m/s |
| Eye height | 1.65 m standing, 1.0 m crouched |
| Fall damage | Starts at 4 m. Lethal at about 12 m |
| Carry limits | 10 coins, 3 lockpicks, 2 smoke bombs, 1 jammer, 6 darts |

Actions: move, crouch, run, jump, lean around corners, interact, use the selected gadget, takedown, hide in lockers and dark corners, open the map.

Guards hit for 25 damage in melee (about 4 hits).

## 6. Light and visibility

- Each frame the game computes a visibility value from 0 to 100 for the player: how lit the player's position is, from all lights, with shadows taken into account.
- The same value drives both the HUD meter and the guards' detection. There must be no difference between what the player sees and what the AI uses.
- Bands: 0 to 33 hidden (in shadow), 34 to 66 dim, 67 to 100 lit.
- Crouching reduces the visible profile. Standing still reduces it further.
- Lights can be shot out with the dart pistol, switched off at a panel, or blocked with smoke.

## 7. Noise

Every action makes a noise event with a position and a radius. Guards inside the radius (reduced by walls) hear it.

| Action | Radius |
|---|---|
| Crouch-walking | 3 m |
| Walking | 8 m |
| Running | 18 m |
| Landing a jump | 14 m |
| Thrown coin | 12 m |
| Tranquilizer shot | 5 m |
| Picking a lock | 2 m |

Metal floors add 50 percent. Carpet halves it. A closed door cuts the radius by 60 percent.

## 8. Guards and enemies

| Type | Health | Vision | Speed | Notes |
|---|---|---|---|---|
| Patrol guard | 100 | 18 m, 100 deg | 2.5 m/s | Fixed routes with waits |
| Supervisor | 100 | 20 m, 110 deg | 3 m/s | Radios in every 30 s. A missing guard triggers a search |
| Heavy guard | 200 | 15 m, 90 deg | 2 m/s | Needs 2 darts, and sleep gas counts as one. No takedown. Hears well |
| Security camera | n/a | 25 m, 70 deg | sweeps 90 deg in 6 s | Disabled by the jammer |
| Guard dog | 60 | 12 m, 120 deg | 5 m/s | Tracks by sound. Ignores shadow. Barks, chases and bites lightly. Only a dart or the sleep grenade stops it |

Close awareness: any guard notices the player within 3 m regardless of light.

### Detection

Detection builds up while a guard can see the player. The rate depends on visibility, distance, and whether the player is moving or crouched. Reference: in full light at 5 m a standing player is detected in about 0.8 s. In deep shadow, crouched, the player can stand 4 m away unseen.

### Alert states

| State | What the guard does | Exit condition |
|---|---|---|
| Calm | Follows route | Notices something |
| Suspicious | Stops, looks at the source for 3 to 5 s | Confirms (go to Searching) or loses interest (go to Calm) |
| Searching | Walks to the last known position and sweeps the area for about 20 s | Finds the player (Alert) or gives up (Returning) |
| Alert | Chases, calls nearby guards, fires an alarm | Loses the player for 30 s (Searching) |
| Returning | Walks back to the nearest route point | Reaches the route (Calm) |

If the alarm lasts 60 s the building goes into lockdown: doors lock and extra guards arrive.

## 9. Tools

There are no lethal weapons.

| Tool | Effect | Numbers | Unlock |
|---|---|---|---|
| Stun baton | Silent melee takedown from behind | 1.5 s | Start |
| Dart pistol | Puts a guard to sleep from range | 6 darts, 1 s to sleep, range 20 m | Start |
| Lockpick | Opens locks | 3 to 8 s by lock tier | Start |
| Coins | Distraction noise | 12 m radius | Start |
| Smoke bomb | Blocks vision | 4 m radius, 8 s | Mission 2 |
| Camera jammer | Disables cameras and sensors | 10 m radius, 15 s | Mission 2 |
| Grappling hook | Reach ledges and rooftops | 15 m range, 6 s cooldown | Mission 3 |
| Sleep grenade | Sedates a group | 5 m radius, 3 s | Mission 5 |

Takedowns leave a body. A body found by a guard raises that guard's alert. Bodies can be hidden in lockers or dark corners.

## 10. Missions

| # | Mission | Setting | New idea | Guards | Target time |
|---|---|---|---|---|---|
| 1 | Meridian Tower | Corporate tower | Shadows, noise, basic guards | 6 | 15 min |
| 2 | Harbor Vault | Warehouse and docks | Cameras, jammer | 8 | 18 min |
| 3 | Glass Museum | Gallery with laser grids | Lighting puzzles, alarm sensors | 10 | 20 min |
| 4 | Black Site | Underground lab | Supervisors, radio check-ins | 12 | 22 min |
| 5 | Skyline Estate | Mansion with dogs | Moving threats, outdoor areas | 14 | 25 min |
| 6 | Helix Core | Data centre | Everything combined | 16 | 30 min |

Each mission has 3 to 4 entry points, one primary target, and 2 to 3 optional goals.

### Mission 1: Meridian Tower (vertical slice)

Six floors: Roof, 14 Vault, 12 Offices, 8 Servers, 1 Lobby, B1 Garage, joined by a stairwell and a lift. Six guards (2 on floor 14, 1 on 12, 1 on 8, 2 in the lobby, none on the roof or in the garage). Entry points: (1) roof vent, (2) window ledge on floor 12 (needs grappling hook, so it is locked until Mission 3 unless the loadout grants it for testing), (3) loading dock, (4) lobby with a stolen keycard. Target: the Helix data core in the vault on floor 14. Optional goals: stay unseen (+$2,000), no one hurt (+$1,000), take only the target (+$500).

Note: for the vertical slice, give the player the grappling hook in Mission 1 for entry point 2, or replace entry 2 with a service lift. Decide in `docs/DECISIONS.md`.

## 11. Progression and economy

- Mission payout: $5,000 to $20,000, plus bonuses for optional goals.
- Spend money on new tools ($4,000 to $12,000) and upgrades ($2,000 to $8,000): carry limits, faster lockpicking, quieter movement.
- Medals for completing a mission unseen, without takedowns, and under the target time.

## 12. Difficulty

| Mode | Detection speed | Guard count | Checkpoints |
|---|---|---|---|
| Easy | 70% | -25% | Frequent |
| Normal | 100% | Standard | Normal |
| Hard | 140% | +25% | Rare |

## 13. Failure and checkpoints

The player fails when health reaches 0, or when three guards see the player at the same time. Checkpoints are placed at safe points (stairwells and entry points). Failing restarts at the last checkpoint with the world state restored.

## 14. Art direction

Stylised low-poly, flat-shaded, with strong light and shadow. Dark palette with cool blue-grey shadows and warm lamp light. Procedural textures (concrete, carpet, metal). Characters are blocky shapes animated by code. Shape and silhouette matter more than detail. Gloss, bloom and colour grading are restrained: a shadow stays a shadow, so that the player can trust what looks dark.

## 15. Audio direction

All sound is synthesized in code: footsteps (filtered noise bursts by surface), doors, alarms, ambient hum, guard radio chatter (tone patterns), music as a low drone that rises when guards are suspicious. Positional 3D audio so the player can locate guards by ear.

## 16. UI

See `docs/UI_SPEC.md`. Key elements: visibility meter, noise meter, stance, status banner (undetected, spotted, alarm), guard awareness rings, objectives, minimap, gadget slots, interaction prompts.

## 17. Scope

Vertical slice: Mission 1, patrol guard and security camera, stun baton, dart pistol, lockpick, coins, visibility and noise meters, alert state machine, briefing and debrief screens, synthesized audio.

Full game: Missions 2 to 6, all tools and enemies, upgrades, difficulty modes.

Out of scope: multiplayer, lethal weapons, voice acting, imported assets, mod support.

## 18. Success criteria for the vertical slice

- A new player can finish Mission 1 in about 15 to 25 minutes. (Accepted shorter, at about 9 minutes: D-055.)
- Guards behave readably, and the player can explain why they were caught.
- The game holds 60 fps at 1080p with 4 shadow-casting lights on a mid-range GPU.
- Detection and noise values are tunable in `data/` without recompiling.
