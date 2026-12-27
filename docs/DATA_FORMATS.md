# NIGHTSHIFT: Data Formats

All game data is JSON, loaded at startup with nlohmann/json. Units: metres, seconds, degrees (for angles in files). Y is up. Positions are `[x, y, z]`. Every file has a `"version"` integer. The loader must log the file name and field path for any error and must never crash on bad data.

Files in `data/`:

```
data/
  app.json
  hud.json
  player.json
  noise.json
  audio.json
  guards.json
  gadgets.json
  difficulty.json
  economy.json
  missions/
    greybox.json
    mission_01.json
```

## 0. app.json

Window, free camera, drawing, flicker and lighting settings (see D-016). Colours are linear, 0 to 1. `level` is a path inside `data/`. `fovDegrees` is the vertical field of view. `metresPerTile` is how far a material texture stretches before repeating.

```json
{
  "version": 5,
  "window": { "width": 1280, "height": 720, "title": "NIGHTSHIFT", "vsync": true },
  "level": "missions/greybox.json",
  "camera": {
    "fovDegrees": 70,
    "mouseDegreesPerCount": 0.08,
    "invertY": false,
    "pitchLimitDegrees": 89,
    "flySpeed": 3.5,
    "flyFastMultiplier": 2.5
  },
  "render": {
    "background": [0.015, 0.02, 0.035],
    "specular": 0.12,
    "shininess": 32,
    "textureSeed": 1001,
    "metresPerTile": { "concrete": 2.0, "carpet": 1.0, "metal": 1.0, "glass": 1.5 },
    "shadows": {
      "spotMapSize": 1024,
      "pointMapSize": 512,
      "depthBias": 0.015,
      "normalOffsetTexels": 1.5,
      "pcfRadiusTexels": 1.2
    }
  },
  "flicker": { "minSeconds": 0.04, "maxSeconds": 0.18 },
  "lighting": { "falloffPerSquareMetre": 0.2, "coneInnerFraction": 0.8 }
}
```

`spotMapSize` and `pointMapSize` are the width in pixels of a flat shadow map and of one cube map face. `depthBias` (metres) and `normalOffsetTexels` keep a surface from shadowing itself: raise them if speckles appear, lower them if shadows detach from objects. `pcfRadiusTexels` softens shadow edges. `flicker` is how long a flickering lamp holds one brightness. `lighting` shapes lamp light for both the picture and the visibility value (D-025): a higher `falloffPerSquareMetre` makes light fade sooner, and `coneInnerFraction` is the part of a spot cone at full strength.

## 0a. hud.json

```json
{
  "version": 3,
  "visibility": { "dimFrom": 34, "litFrom": 67, "smoothingSeconds": 0.15 },
  "noise": { "barMetres": [1, 3, 8, 14], "holdSeconds": 0.4 },
  "awareness": { "rangeMetres": 30, "aboveHeadMetres": 0.45, "ringRadius": 20, "ringWidth": 5 },
  "status": { "pulseSeconds": 1.2 },
  "damage": { "fadeSeconds": 1.5, "fullAtDamage": 25, "opacity": 0.55, "edgeShare": 0.22 },
  "messageSeconds": 2.0,
  "colours": { "accent": "#8FD3FF", "warning": "#FFB454", "danger": "#FF4A3D" }
}
```

`dimFrom` and `litFrom` are the visibility values where the bands begin. Noise bar 2 lights above the first `barMetres` value, bar 3 above the second, and so on. `holdSeconds` keeps a landing on the noise meter (and a single sound's ring in the F4 view). `awareness` is the ring over a guard: how near it shows without the guard being aware of the player, how far above the head it sits, and its size in pixels at a 900 pixel tall screen. `pulseSeconds` is one beat of the status banner while hunted or spotted. `damage` shapes the red edges: a blow of `fullAtDamage` turns them fully on, to `opacity`, reaching in `edgeShare` of the screen height, and they fade in `fadeSeconds`. `messageSeconds` is how long "checkpoint reached" stays.

## 1. player.json

```json
{
  "version": 4,
  "health": 100,
  "healthStep": 25,
  "healthRegenPerSecond": 2.0,
  "walkSpeed": 3.5,
  "runSpeed": 6.0,
  "crouchSpeed": 1.8,
  "carrySpeedMultiplier": 0.6,
  "capsuleRadius": 0.3,
  "heightStanding": 1.8,
  "heightCrouched": 1.15,
  "eyeHeightStanding": 1.65,
  "eyeHeightCrouched": 1.0,
  "crouchTransitionSeconds": 0.15,
  "stepHeight": 0.3,
  "jumpSpeed": 4.2,
  "gravity": 9.81,
  "interactReach": 2.5,
  "checkpointReach": 1.2,
  "doorOpenSeconds": 0.5,
  "fallDamageStartsAt": 4.0,
  "fallLethalAt": 12.0,
  "carryLimits": { "coins": 10, "lockpicks": 3, "smokeBombs": 2, "jammers": 1, "darts": 6 },
  "profileCrouched": 0.6,
  "profileStill": 0.8,
  "visibility": { "fullLightLevel": 0.8, "sampleHeights": [0.1, 0.55, 0.9] }
}
```

`heightStanding` and `heightCrouched` are the capsule heights, including both rounded ends. `gravity` is in m/s². `interactReach` is how far away something can be used. `carrySpeedMultiplier` scales every speed while carrying a body. `profileCrouched` and `profileStill` scale the visibility value. `fullLightLevel` is the light on the body that reads as 100: lower it to make the player show up more. `sampleHeights` are the shares of body height where light is measured (D-024). Health heals at `healthRegenPerSecond` up to the next multiple of `healthStep`. A fall of more than `fallDamageStartsAt` metres hurts, rising evenly to all of `health` at `fallLethalAt`. `checkpointReach` is how close to a checkpoint keeps it. The player starts each mission with the full carry limit of coins, lockpicks and darts; `smokeBombs` and `jammers` are read with those gadgets.

## 2. noise.json

Noise radius (metres) per action, and surface and wall modifiers.

```json
{
  "version": 2,
  "radius": {
    "crouchWalk": 3, "walk": 8, "run": 18, "land": 14,
    "coin": 12, "dart": 5, "lockpick": 2
  },
  "surfaceMultiplier": { "metal": 1.5, "concrete": 1.0, "carpet": 0.5, "glass": 1.0 },
  "closedDoorMultiplier": 0.4,
  "wallMultiplierPerMetre": 0.05
}
```

Loaded so far: `crouchWalk`, `walk`, `run`, `land`, `coin`, `surfaceMultiplier` (all four materials are required), `closedDoorMultiplier` `wallMultiplierPerMetre`, `dart` and `lockpick`. A thrown coin's radius is also scaled by the surface it lands on (D-042).

A noise reaches `radius x sensitivity` metres in the open. Each closed door in the way multiplies that by `closedDoorMultiplier`, and solid wall by `wallMultiplierPerMetre` to the power of its thickness in metres (D-033).

## 3. guards.json

```json
{
  "version": 4,
  "navigation": { "cellSize": 0.5 },
  "types": {
    "patrol": {
      "health": 100,
      "walkSpeed": 2.5, "searchSpeed": 3.0, "chaseSpeed": 4.5,
      "vision": {
        "range": 18, "fovDegrees": 100, "closeAwareness": 3, "closeFovDegrees": 200,
        "detectSecondsAtFullLight5m": 0.8, "unseenBelow": 10, "movingFactor": 1.3,
        "forgetSeconds": 4, "noticeAt": 0.2, "eyeHeight": 1.65
      },
      "hearing": { "sensitivity": 1.0 },
      "timers": { "suspiciousSeconds": 4, "searchSeconds": 20, "alertLoseSightSeconds": 30, "returnToCalmSeconds": 5 },
      "alert": { "confirmAt": 0.6, "confirmHearingSeconds": 1.5, "callRadius": 20, "callRepeatSeconds": 1.0, "repathSeconds": 0.25 },
      "search": { "radius": 4, "nearest": 1, "lookSeconds": 2.5, "lookDegrees": 100 },
      "meleeDamage": 25,
      "melee": { "reach": 1.3, "standDistance": 1.04, "arcDegrees": 90, "windupSeconds": 0.5, "repeatSeconds": 1.2 },
      "body": { "radius": 0.3, "height": 1.8, "stepHeight": 0.3, "shadowWidth": 0.4 },
      "turnDegreesPerSecond": 240,
      "walkWithinDegrees": 60,
      "doorReach": 0.9,
      "retrySeconds": 2.0,
      "walkAnimation": { "strideMetres": 1.5, "legSwingDegrees": 32, "armSwingDegrees": 24, "blendSeconds": 0.2, "strikeSeconds": 0.35, "strikeArmDegrees": 110 },
      "flashlight": {
        "color": [0.85, 0.92, 1.0], "intensity": 3.5, "range": 11, "coneDegrees": 48, "pitchDownDegrees": 16,
        "offset": { "up": 1.2, "forward": 0.18, "right": 0.22 }
      }
    },
    "supervisor": { "inherits": "patrol", "vision": { "range": 20, "fovDegrees": 110 }, "walkSpeed": 3.0, "radioIntervalSeconds": 30 },
    "heavy": { "inherits": "patrol", "health": 200, "walkSpeed": 2.0, "vision": { "range": 15, "fovDegrees": 90 }, "hearing": { "sensitivity": 1.3 }, "dartsToSleep": 2 },
    "camera": { "vision": { "range": 25, "fovDegrees": 70 }, "sweepDegrees": 90, "sweepSeconds": 6, "disabledByJammer": true },
    "dog": { "health": 60, "walkSpeed": 5.0, "vision": { "range": 12, "fovDegrees": 120 }, "ignoresShadow": true }
  },
  "alarm": { "lockdownAfterSeconds": 60, "extraGuardsOnLockdown": 2, "failWhenSeenBy": 3 }
}
```

`inherits` copies a base type, then overrides the listed fields.

`cellSize` is the width of a navigation cell. `walkWithinDegrees`: a guard turns on the spot until it faces this close to the way it is going. `doorReach` is how far ahead a closed door is opened. `retrySeconds` is how long a blocked guard waits before trying again. `strideMetres` is the ground covered by one walk cycle (two steps), and `blendSeconds` the time from standing to a full swing. A blow swings the arm up by `strikeArmDegrees` over `strikeSeconds`. The flashlight `offset` is from the feet; `forward` and `right` together must stay within `body.radius`, so that the light cannot end up inside a wall.

`shadowWidth` is the width of the square box that blocks lamp light for the visibility value. `vision` is explained in D-030 and D-031: `range` and `fovDegrees` make the view, `closeAwareness` and `closeFovDegrees` the near zone where light does not matter, `unseenBelow` is the visibility value that hides the player, `movingFactor` speeds detection of a moving player, `forgetSeconds` empties a full awareness ring, `noticeAt` is the awareness at which the guard stops to look, and `eyeHeight` is where it sees and hears from. `hearing.sensitivity` multiplies every noise radius. `timers.suspiciousSeconds` is how long a suspicious guard looks, `searchSeconds` how long it searches once it is there, `alertLoseSightSeconds` how long an alerted guard goes on without seeing the player, and `returnToCalmSeconds` how long a returning guard with no way back keeps trying.

`walkSpeed` is used on patrol and when going to a coin, `searchSpeed` when searching and `chaseSpeed` when alerted. `alert` is explained in D-034: `confirmAt` and `confirmHearingSeconds` turn suspicion into a search, `callRadius` and `callRepeatSeconds` are how an alerted guard calls others, and `repathSeconds` is the least time between new paths after a moving target. A search looks round for `lookSeconds` at each spot, turning `lookDegrees` to either side, then picks another spot between `nearest` and `radius` metres from the last known place. A guard strikes for `meleeDamage` once the player has been within `melee.reach` (between the middles of the bodies) for `windupSeconds`, then every `repeatSeconds`. A chasing guard comes to `standDistance`, and a blow only reaches within `arcDegrees` in front of it.

`alarm` is for the whole building (D-035, D-036): the alarm leads to lockdown after `lockdownAfterSeconds`, which brings `extraGuardsOnLockdown` of the level's reinforcements, and the mission fails when `failWhenSeenBy` guards see the player at once.

Loaded so far (M9): `navigation`, `alarm`, and per type everything shown for `patrol` except `health` (nothing wears a guard down: one dart or one takedown is enough), all required. `inherits` and the other types are added with their enemies (M10 to M12); the shipped file has only `patrol`.

## 4. gadgets.json

```json
{
  "version": 1,
  "gadgets": {
    "stunBaton":  { "takedownSeconds": 1.5, "reach": 1.4, "behindDegrees": 120, "aimDegrees": 60, "swingSeconds": 0.6 },
    "dartPistol": { "sleepSeconds": 1.0, "range": 20, "cooldownSeconds": 1.0, "lampHitRadius": 0.25 },
    "lockpick":   { "pickSecondsByTier": [3, 5, 8], "sealedMultiplier": 2.0 },
    "coin":       { "throwSpeed": 11, "cooldownSeconds": 0.6, "lifetimeSeconds": 10 }
  }
}
```

`stunBaton`: a takedown takes `takedownSeconds`, needs the guard within `reach` metres and within `aimDegrees` of the view, and the player within the `behindDegrees` wedge at the guard's back. `swingSeconds` is the wait after a swing at nothing. `dartPistol`: the guard drops `sleepSeconds` after a hit, `range` is how far a dart flies, `cooldownSeconds` the wait between shots and `lampHitRadius` how near a lamp a dart must pass to break it. `lockpick`: `pickSecondsByTier` is the time for lock tiers 1 to 3, multiplied by `sealedMultiplier` for a door sealed by a lockdown (D-039). `coin`: thrown at `throwSpeed` m/s, `cooldownSeconds` between throws, and gone after `lifetimeSeconds`.

Carry limits are in `player.json` and noise radii in `noise.json`. The other gadgets of the GDD (smoke bomb, jammer, grapple, sleep grenade), with their unlock missions and costs, are added with progression (M11 to M13).

## 4a. audio.json

What the player hears. What guards hear is `noise.json` (D-044).

```json
{
  "version": 1,
  "masterVolume": 0.8,
  "fullVolumeMetres": 1.5,
  "occlusion": { "strength": 0.8, "muffledHertz": 600 },
  "footsteps": {
    "walkStrideMetres": 0.75, "runStrideMetres": 1.1, "crouchStrideMetres": 0.6,
    "runVolume": 1.4, "crouchVolume": 0.35
  },
  "rhythm": { "lockpickClickSeconds": 0.35, "hackBeepSeconds": 0.5 },
  "heartbeatAtOrBelowHealth": 25,
  "sounds": {
    "footstepConcrete": { "volume": 0.45, "rangeMetres": 14 },
    "alarm": { "volume": 0.3, "rangeMetres": 0 }
  }
}
```

`sounds` must name every sound (the example is cut short): `footstepConcrete`, `footstepCarpet`, `footstepMetal`, `footstepGlass`, `land`, `doorOpen`, `doorClose`, `unlock`, `lockpick`, `switchClick`, `coin`, `throwCoin`, `dartShot`, `dartHit`, `lampBreak`, `batonSwing`, `takedown`, `bodyDrop`, `locker`, `terminalBeep`, `terminalDone`, `guardNotice`, `guardAlert`, `blow`, `alarm`, `hum`, `heartbeat`. `volume` is 0 to 1. A sound is at full volume within `fullVolumeMetres` and silent beyond its `rangeMetres`; 0 means it has no place in the world. `occlusion.strength` is how much walls take away, and `muffledHertz` the low-pass cutoff of a fully muffled sound. `footsteps` sets how far one step covers and how loud running and crouching are. `rhythm` is the time between clicks of a pick and beeps of a hack.

## 5. difficulty.json

```json
{
  "version": 1,
  "modes": {
    "easy":   { "detectionSpeed": 0.7, "guardCountMultiplier": 0.75, "checkpoints": "frequent" },
    "normal": { "detectionSpeed": 1.0, "guardCountMultiplier": 1.0,  "checkpoints": "normal" },
    "hard":   { "detectionSpeed": 1.4, "guardCountMultiplier": 1.25, "checkpoints": "rare" }
  }
}
```

## 6. economy.json

```json
{
  "version": 1,
  "missionPayout": { "mission_01": 5000, "mission_02": 7500, "mission_03": 10000, "mission_04": 13000, "mission_05": 16000, "mission_06": 20000 },
  "bonus": { "stayUnseen": 2000, "noOneHurt": 1000, "takeOnlyTarget": 500 },
  "upgrades": {
    "carryCoins":    { "levels": [{ "cost": 2000, "value": 15 }, { "cost": 4000, "value": 20 }] },
    "lockpickSpeed": { "levels": [{ "cost": 3000, "multiplier": 0.8 }, { "cost": 6000, "multiplier": 0.6 }] },
    "quietSteps":    { "levels": [{ "cost": 5000, "multiplier": 0.85 }, { "cost": 8000, "multiplier": 0.7 }] }
  }
}
```

## 7. Mission and level file

One file per mission. Geometry is made of primitives so levels can be written by hand or saved by the in-game editor.

```json
{
  "version": 1,
  "id": "mission_01",
  "name": "Meridian Tower",
  "description": "Steal the Helix data core from the vault on floor 14.",
  "seed": 1001,
  "ambientLight": 0.05,
  "floors": [
    { "id": "roof", "label": "ROOF", "y": 56.0 },
    { "id": "f14", "label": "14 VAULT", "y": 52.0 }
  ],
  "geometry": [
    { "id": "f14_floor", "type": "box", "pos": [0, 52, 0], "size": [40, 0.3, 24], "material": "concrete", "floor": "f14" },
    { "id": "f14_wall_n", "type": "box", "pos": [0, 54, -12], "size": [40, 4, 0.3], "material": "concrete", "floor": "f14" },
    { "id": "stairs_a", "type": "stairs", "from": [18, 52, 0], "to": [18, 56, 0], "width": 2.0, "steps": 20, "material": "metal" }
  ],
  "doors": [
    { "id": "d_vault", "pos": [10, 52, -6], "size": [1.2, 2.2, 0.15], "locked": true, "lockTier": 3, "keycard": null }
  ],
  "lights": [
    { "id": "l_hall_1", "type": "spot", "pos": [0, 55.8, 0], "dir": [0, -1, 0], "color": [1.0, 0.9, 0.7], "intensity": 1.0, "range": 12, "coneDegrees": 70, "castsShadow": true, "switch": "sw_hall", "flicker": 0.0 }
  ],
  "switches": [
    { "id": "sw_hall", "pos": [3, 53, -11.8], "controls": ["l_hall_1"] }
  ],
  "props": [
    { "id": "desk_1", "type": "desk", "pos": [5, 52, 4], "rotationDegrees": 90 },
    { "id": "locker_1", "type": "locker", "pos": [-8, 52, -11], "canHideBody": true }
  ],
  "terminals": [
    { "id": "term_1", "pos": [9, 52.8, -8], "action": "openDoor", "target": "d_vault", "hackSeconds": 6 }
  ],
  "guards": [
    {
      "id": "g1", "type": "patrol", "floor": "f14", "spawn": [-10, 52, 3],
      "route": [
        { "pos": [-10, 52, 3], "waitSeconds": 2, "lookDegrees": 90 },
        { "pos": [10, 52, 3],  "waitSeconds": 4, "lookDegrees": 270 }
      ],
      "loop": "pingpong"
    }
  ],
  "cameras": [
    { "id": "c1", "pos": [-15, 55.5, -10], "facingDegrees": 45, "floor": "f14", "jammable": true }
  ],
  "entryPoints": [
    { "id": "e1", "name": "Roof vent", "pos": [14, 56, 8], "risk": "low", "requires": [] },
    { "id": "e2", "name": "Window ledge, floor 12", "pos": [19.8, 48, 0], "risk": "medium", "requires": ["grapple"] },
    { "id": "e3", "name": "Loading dock, basement", "pos": [-18, 0, 10], "risk": "medium", "requires": [] },
    { "id": "e4", "name": "Lobby with stolen keycard", "pos": [0, 4, 20], "risk": "high", "requires": ["keycard"] }
  ],
  "objectives": {
    "primary": [
      { "id": "reach_vault", "type": "reachArea", "area": "vault_zone", "text": "Reach the vault on floor 14" },
      { "id": "steal_core", "type": "collect", "item": "helix_core", "text": "Steal the Helix data core" }
    ],
    "optional": [
      { "id": "unseen", "type": "neverDetected", "bonus": 2000, "text": "Stay unseen" },
      { "id": "no_harm", "type": "noHarm", "bonus": 1000, "text": "No one hurt" },
      { "id": "only_target", "type": "collectOnly", "item": "helix_core", "bonus": 500, "text": "Take only the target" }
    ]
  },
  "checkpoints": [
    { "id": "cp1", "pos": [18, 52, 2] }
  ],
  "reinforcements": [
    { "id": "r1", "type": "patrol", "spawn": [-18, 52, 0], "route": [{ "pos": [-18, 52, 0] }] }
  ],
  "zones": [
    { "id": "vault_zone", "min": [8, 52, -10], "max": [14, 55, -4] }
  ]
}
```

Field notes
- `floors` give each floor a name and a base height. The briefing screen reads them to draw the building section.
- `geometry.type`: `box`, `stairs`, `ramp`. Positions are the centre of a box. Materials: `concrete`, `carpet`, `metal`, `glass`.
- `lights.type`: `point`, `spot`. `castsShadow` (optional) is true unless given. `flicker` (optional) is 0 to 1: the share of brightness a flickering lamp can lose. At most 16 lights are drawn.
- `switches`: `pos` is the centre of a small cube on the wall face. `controls` lists the lamp ids the switch turns off and on. A light's optional `switch` must name a switch that exists, but `controls` is what takes effect (D-023). The whole `switches` list is optional.
- `seed` (optional, 1 if absent) seeds the random numbers of the level, such as flicker.
- `route.loop`: `loop` (back to the first point), `pingpong` (reverse at the end), `once`.
- `doors`: `pos` and `size` describe the closed door. It slides along its longer horizontal side (D-021). `locked` is required. `lockTier` (1 to 3, 1 if absent) sets how long the lock takes to pick. `keycard` is not read yet. The whole `doors` list is optional.
- `props`: only `locker` is loaded; other types are skipped with a warning. `pos` is on the floor at the middle of the locker, which is 0.9 x 2.0 x 0.6 m and solid. `rotationDegrees` is rounded to a quarter turn. With `canHideBody` one body fits inside.
- `terminals` (optional): `pos` is the middle of a small screen. `action` must be `openDoor`, `target` names the door and `hackSeconds` is how long E is held.
- `lights`: `range` is where the light fades to zero. `coneDegrees` (spot lights) is the full cone angle. `dir` may have any length.
- `entryPoints.facingDegrees` (optional) is the direction faced on arrival, measured like `lookDegrees`. The first entry point is the start position for now (D-019).
- Loaded so far: `id`, `name`, `seed`, `ambientLight`, box `geometry`, `doors`, `switches`, `lights`, `locker` props, `terminals`, `guards`, `reinforcements`, `checkpoints` and `entryPoints`. `stairs` and `ramp` are skipped with a warning.
- `guards`: `type` names a type in `guards.json`. `spawn` is where the guard starts; its height picks the floor the guard walks on (D-027). `route` needs at least one point; `waitSeconds` (0 if absent) and `lookDegrees` are optional, and `loop` is `loop` if absent. `floor` is not read yet. The whole `guards` list is optional. At most 8 flashlights give light.
- `reinforcements` (optional) are written like `guards` and arrive during a lockdown, in the order listed.
- `checkpoints` (optional): `pos` is on the floor (D-036).
- `lookDegrees`: the direction the guard faces while waiting. 0 degrees is +Z, increasing clockwise seen from above.
- `entryPoints.requires`: gadgets or items needed. The briefing screen greys out an entry whose requirements are not met.
- `objectives.type`: `reachArea`, `collect`, `neverDetected`, `noHarm`, `collectOnly`, `escape`.

## 8. Save file

Stored in the user's save folder as `save_<slot>.json`.

```json
{
  "version": 1,
  "money": 12500,
  "unlockedGadgets": ["stunBaton", "dartPistol", "lockpick", "coin"],
  "upgrades": { "carryCoins": 1, "lockpickSpeed": 0, "quietSteps": 0 },
  "missions": {
    "mission_01": { "completed": true, "bestTimeSeconds": 912, "medals": ["unseen"], "optionalsDone": ["unseen"] }
  },
  "settings": { "difficulty": "normal" }
}
```

## 9. Settings file

`settings.json` in the user's config folder: resolution, fullscreen, vsync, mouse sensitivity, invert Y, field of view, master, effects and music volume, key bindings, colour-blind mode.

## 10. Validation rules

- Unknown fields are ignored with a warning. Missing required fields are an error.
- Numbers must be in sane ranges (for example `fovDegrees` 10 to 360). Out-of-range values are clamped with a warning.
- Ids must be unique inside a file. References (`switch`, `target`, `area`) must resolve.
- Bump `version` when a format changes, and write a migration or update this document.
