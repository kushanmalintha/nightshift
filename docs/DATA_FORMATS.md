# NIGHTSHIFT: Data Formats

All game data is JSON, loaded at startup with nlohmann/json. Units: metres, seconds, degrees (for angles in files). Y is up. Positions are `[x, y, z]`. Every file has a `"version"` integer. The loader must log the file name and field path for any error and must never crash on bad data.

Files in `data/`:

```
data/
  app.json
  campaign.json
  hud.json
  player.json
  noise.json
  audio.json
  settings.json
  guards.json
  gadgets.json
  difficulty.json
  economy.json
  missions/
    greybox.json
    mission_01.json
    mission_02.json
    mission_03.json
    mission_04.json
    mission_05.json
    mission_06.json
```

## 0. app.json

Window title, free camera, drawing, flicker and lighting settings (see D-016). Colours are linear, 0 to 1. `campaign` is a path inside `data/`. `mouseDegreesPerCount` is the mouse sensitivity at 100 percent; the window size, vsync, field of view and inverting are the player's (section 9). `metresPerTile` is how far a material texture stretches before repeating.

```json
{
  "version": 9,
  "window": { "title": "NIGHTSHIFT" },
  "campaign": "campaign.json",
  "camera": {
    "mouseDegreesPerCount": 0.08,
    "pitchLimitDegrees": 89,
    "flySpeed": 3.5,
    "flyFastMultiplier": 2.5
  },
  "render": {
    "background": [0.015, 0.02, 0.035],
    "textureSeed": 1001,
    "toneKnee": 0.8,
    "emissiveStrength": 4.0,
    "bloom": { "strength": 0.7, "threshold": 1.2, "softKnee": 0.5, "levels": 6 },
    "grade": { "saturation": 1.05, "contrast": 1.06, "shadowTint": [0.95, 0.99, 1.08], "highlightTint": [1.05, 1.0, 0.94] },
    "metresPerTile": { "concrete": 2.0, "carpet": 1.0, "metal": 1.0, "glass": 1.5, "grass": 1.5, "gravel": 1.0, "polished": 1.5 },
    "minRoughness": 0.2,
    "clearCoatRoughness": 0.32,
    "highlightLimit": 0.35,
    "surfaces": {
      "concrete": { "roughness": 0.85, "metallic": 0.0, "bump": 0.22, "clearCoat": 0.0 },
      "carpet": { "roughness": 0.97, "metallic": 0.0, "bump": 0.35, "clearCoat": 0.0 },
      "metal": { "roughness": 0.5, "metallic": 0.2, "bump": 0.12, "clearCoat": 0.5 },
      "glass": { "roughness": 0.25, "metallic": 0.0, "bump": 0.08, "clearCoat": 1.0 },
      "grass": { "roughness": 0.95, "metallic": 0.0, "bump": 0.4, "clearCoat": 0.0 },
      "gravel": { "roughness": 0.9, "metallic": 0.0, "bump": 0.7, "clearCoat": 0.0 },
      "polished": { "roughness": 0.55, "metallic": 0.0, "bump": 0.06, "clearCoat": 0.6 },
      "cloth": { "roughness": 0.9, "metallic": 0.0, "clearCoat": 0.0 },
      "armor": { "roughness": 0.42, "metallic": 0.3, "clearCoat": 0.8 }
    },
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

The rest of `render` shapes the picture only (D-074, D-075):

- `toneKnee`: linear light above this is eased towards white; below it nothing changes.
- `emissiveStrength`: how brightly lamps, lenses and other glowing things glow.
- `bloom`: `strength` of the halo (0 turns it off), `threshold` of linear light above which it starts, `softKnee` (how gently, as a share of the threshold) and `levels` (more reach further).
- `grade`: the colour grade of a level without its own. `saturation` 0.5 to 1.5, `contrast` 0.8 to 1.2, `shadowTint` and `highlightTint` three numbers of 0.8 to 1.2 that multiply the dark and light ends. All ones change nothing.
- `surfaces`: one entry per material, and `cloth` and `armor` for the guards. `roughness` (0 mirror, 1 matt), `metallic`, `clearCoat` (a glossy layer on top) and, for materials, `bump` (depth of the relief in the generated normal map).
- `minRoughness` and `clearCoatRoughness` keep highlights wide enough not to sparkle. `highlightLimit` caps a gloss at that share of its lamp's light.

## 0b. campaign.json

The missions in order (D-059).

```json
{
  "version": 1,
  "missions": [
    { "level": "missions/mission_01.json", "gadgets": ["stunBaton", "dartPistol", "coin", "lockpick", "grapple"] },
    { "level": "missions/mission_02.json", "gadgets": ["smokeBomb", "jammer"] },
    { "level": "missions/mission_03.json", "gadgets": [] },
    { "level": "missions/mission_04.json", "gadgets": [] },
    { "level": "missions/mission_05.json", "gadgets": ["sleepGrenade"] },
    { "level": "missions/mission_06.json", "gadgets": [] }
  ]
}
```

`level` is a path inside `data/`. A mission opens when the one before it has been completed, and its `gadgets` can then be packed in every mission.

## 0a. hud.json

```json
{
  "version": 5,
  "visibility": { "dimFrom": 34, "litFrom": 67, "smoothingSeconds": 0.15 },
  "noise": { "barMetres": [1, 3, 8, 14], "holdSeconds": 0.4 },
  "awareness": { "rangeMetres": 30, "aboveHeadMetres": 0.45, "ringRadius": 20, "ringWidth": 5 },
  "status": { "pulseSeconds": 1.2 },
  "damage": { "fadeSeconds": 1.5, "fullAtDamage": 25, "opacity": 0.55, "edgeShare": 0.22 },
  "messageSeconds": 2.0,
  "minimap": {
    "rememberSeconds": 5.0, "hearMetres": 12, "seeMetres": 30, "seeHalfDegrees": 55, "coneMetres": 6
  },
  "edgeMarker": { "rangeMetres": 20 },
  "objectives": { "dimAfterSeconds": 3.0, "flashSeconds": 2.0 },
  "colours": { "accent": "#8FD3FF", "warning": "#FFB454", "danger": "#FF4A3D", "success": "#7BE0A8" },
  "colourBlindColours": { "accent": "#56B4E9", "warning": "#F0E442", "danger": "#D55E00", "success": "#FFFFFF" }
}
```

`dimFrom` and `litFrom` are the visibility values where the bands begin. Noise bar 2 lights above the first `barMetres` value, bar 3 above the second, and so on. `holdSeconds` keeps a landing on the noise meter (and a single sound's ring in the F4 view). `awareness` is the ring over a guard: how near it shows without the guard being aware of the player, how far above the head it sits, and its size in pixels at a 900 pixel tall screen. `pulseSeconds` is one beat of the status banner while hunted or spotted. `damage` shapes the red edges: a blow of `fullAtDamage` turns them fully on, to `opacity`, reaching in `edgeShare` of the screen height, and they fade in `fadeSeconds`. `messageSeconds` is how long "checkpoint reached" stays. `minimap`: a guard is put on the map while in sight (within `seeMetres` and `seeHalfDegrees` of the view) or making noise within `hearMetres`, stays `rememberSeconds` after, and its view cone is `coneMetres` long. `edgeMarker.rangeMetres` is how near an off-screen guard or camera must be to be marked. A done objective dims after `dimAfterSeconds`, and a new one flashes for `flashSeconds`. `colourBlindColours` replaces `colours` when the player turns the colour-blind palette on.

## 1. player.json

```json
{
  "version": 5,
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
  "carryLimits": { "coins": 10, "lockpicks": 3, "smokeBombs": 2, "jammers": 1, "darts": 6, "sleepGrenades": 2 },
  "profileCrouched": 0.6,
  "profileStill": 0.8,
  "visibility": { "fullLightLevel": 0.8, "sampleHeights": [0.1, 0.55, 0.9] }
}
```

`heightStanding` and `heightCrouched` are the capsule heights, including both rounded ends. `gravity` is in m/s². `interactReach` is how far away something can be used. `carrySpeedMultiplier` scales every speed while carrying a body. `profileCrouched` and `profileStill` scale the visibility value. `fullLightLevel` is the light on the body that reads as 100: lower it to make the player show up more. `sampleHeights` are the shares of body height where light is measured (D-024). Health heals at `healthRegenPerSecond` up to the next multiple of `healthStep`. A fall of more than `fallDamageStartsAt` metres hurts, rising evenly to all of `health` at `fallLethalAt`. `checkpointReach` is how close to a checkpoint keeps it. The player starts each mission with the full carry limit of each gadget packed.

## 2. noise.json

Noise radius (metres) per action, and surface and wall modifiers.

```json
{
  "version": 6,
  "radius": {
    "crouchWalk": 3, "walk": 8, "run": 18, "land": 14,
    "coin": 12, "dart": 5, "lockpick": 2, "lift": 9, "smokeBomb": 7, "grapple": 6, "sleepGrenade": 5
  },
  "surfaceMultiplier": { "metal": 1.5, "concrete": 1.0, "carpet": 0.5, "glass": 1.0, "grass": 0.5, "gravel": 1.6, "polished": 1.0 },
  "closedDoorMultiplier": 0.4,
  "wallMultiplierPerMetre": 0.05
}
```

Loaded so far: `crouchWalk`, `walk`, `run`, `land`, `coin`, `surfaceMultiplier` (all seven materials are required), `closedDoorMultiplier` `wallMultiplierPerMetre`, `dart`, `lockpick`, `lift` (heard where the lift arrives), `smokeBomb` and `sleepGrenade` (where they burst) and `grapple`. A thrown coin's radius is also scaled by the surface it lands on (D-042).

A noise reaches `radius x sensitivity` metres in the open. Each closed door in the way multiplies that by `closedDoorMultiplier`, and solid wall by `wallMultiplierPerMetre` to the power of its thickness in metres (D-033).

## 3. guards.json

```json
{
  "version": 9,
  "navigation": { "cellSize": 0.5, "avoidAheadMetres": 1.2, "sidestepSpeed": 1.5, "clearance": 0.02 },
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
    "heavy": {
      "inherits": "patrol",
      "walkSpeed": 2.0, "searchSpeed": 2.5, "chaseSpeed": 3.5,
      "vision": { "range": 15, "fovDegrees": 90 },
      "hearing": { "sensitivity": 1.3 },
      "body": { "shadowWidth": 0.55 },
      "dartsToSleep": 2,
      "takedown": false
    },
    "camera": {
      "vision": {
        "range": 25, "fovDegrees": 70, "detectSecondsAtFullLight5m": 1.2,
        "unseenBelow": 10, "movingFactor": 1.3, "forgetSeconds": 3, "noticeAt": 0.2
      },
      "sweepDegrees": 90, "sweepSeconds": 6, "turnDegreesPerSecond": 90,
      "holdSeconds": 6, "callRadius": 25, "callRepeatSeconds": 1.0
    },
    "dog": {
      "inherits": "patrol", "dog": true,
      "walkSpeed": 2.0, "searchSpeed": 3.5, "chaseSpeed": 5.0,
      "vision": { "range": 12, "fovDegrees": 120, "eyeHeight": 0.6, "detectSecondsAtFullLight5m": 1.0, "ignoresShadow": true },
      "hearing": { "sensitivity": 1.8 },
      "alert": { "callRadius": 25, "callRepeatSeconds": 1.5 },
      "search": { "lookSeconds": 1.5 },
      "meleeDamage": 10,
      "melee": { "reach": 1.2, "standDistance": 0.9, "windupSeconds": 0.6, "repeatSeconds": 1.5 },
      "body": { "radius": 0.3, "height": 0.8, "shadowWidth": 0.5 },
      "turnDegreesPerSecond": 360,
      "walkAnimation": { "strideMetres": 0.9, "legSwingDegrees": 35, "armSwingDegrees": 0, "strikeArmDegrees": 40 }
    }
  },
  "radio": { "responders": 3 },
  "alarm": { "lockdownAfterSeconds": 60, "extraGuardsOnLockdown": 2, "failWhenSeenBy": 3 },
  "sensors": { "holdSeconds": 12, "callRadius": 18, "callRepeatSeconds": 1.0, "tripSpeed": 2.2 }
}
```

`inherits` copies a base type, then overrides the listed fields, down to single values inside objects. The base must be a guard type (not `camera`) and types must not inherit in a circle.

A type with `radioIntervalSeconds` (1 to 3600) is a supervisor (D-064): that often it checks in, and every guard who has been taken down since is missed. `radio.responders` (0 to 16) is how many of the nearest free guards go to search where each missing guard patrolled. `dartsToSleep` (optional, 1 to 10, 1 if absent) is how many darts, or breaths of sleep gas, a guard takes. Short of that number it stays up and goes to search where the last one came from: the spot the dart was fired from, or where the grenade burst. One gas cloud counts once for each guard. Doses do not wear off. `takedown` (optional, true if absent) is false for a guard the baton cannot take down. A type with more than one dose is drawn as a heavy guard (D-069).

A type with `"dog": true` is a guard dog (D-067). It carries no torch and does no radio check-ins, so it has neither `flashlight` nor `radioIntervalSeconds` (both are left out of what it inherits). It goes to a noise at once, takes no notice of bodies, never opens a door, and cannot be taken down or carried. When it has found the player it barks, which calls guards within `alert.callRadius`, and bites for `meleeDamage`. `vision.ignoresShadow` (optional, false if absent) makes the light on the player not matter.

`cellSize` is the width of a navigation cell. `walkWithinDegrees`: a guard turns on the spot until it faces this close to the way it is going. `doorReach` is how far ahead a closed door is opened. `retrySeconds` is how long a blocked guard waits before trying again. `strideMetres` is the ground covered by one walk cycle (two steps), and `blendSeconds` the time from standing to a full swing. A blow swings the arm up by `strikeArmDegrees` over `strikeSeconds`. The flashlight `offset` is from the feet; `forward` and `right` together must stay within `body.radius`, so that the light cannot end up inside a wall.

`shadowWidth` is the width of the square box that blocks lamp light for the visibility value. `vision` is explained in D-030 and D-031: `range` and `fovDegrees` make the view, `closeAwareness` and `closeFovDegrees` the near zone where light does not matter, `unseenBelow` is the visibility value that hides the player, `movingFactor` speeds detection of a moving player, `forgetSeconds` empties a full awareness ring, `noticeAt` is the awareness at which the guard stops to look, and `eyeHeight` is where it sees and hears from. `hearing.sensitivity` multiplies every noise radius. `timers.suspiciousSeconds` is how long a suspicious guard looks, `searchSeconds` how long it searches once it is there, `alertLoseSightSeconds` how long an alerted guard goes on without seeing the player, and `returnToCalmSeconds` how long a returning guard with no way back keeps trying.

`walkSpeed` is used on patrol and when going to a coin, `searchSpeed` when searching and `chaseSpeed` when alerted. `alert` is explained in D-034: `confirmAt` and `confirmHearingSeconds` turn suspicion into a search, `callRadius` and `callRepeatSeconds` are how an alerted guard calls others, and `repathSeconds` is the least time between new paths after a moving target. A search looks round for `lookSeconds` at each spot, turning `lookDegrees` to either side, then picks another spot between `nearest` and `radius` metres from the last known place. A guard strikes for `meleeDamage` once the player has been within `melee.reach` (between the middles of the bodies) for `windupSeconds`, then every `repeatSeconds`. A chasing guard comes to `standDistance`, and a blow only reaches within `arcDegrees` in front of it.

`alarm` is for the whole building (D-035, D-036): the alarm leads to lockdown after `lockdownAfterSeconds`, which brings `extraGuardsOnLockdown` of the level's reinforcements, and the mission fails when `failWhenSeenBy` guards see the player at once.

`avoidAheadMetres`, `sidestepSpeed` and `clearance` are how guards keep out of each other's way (D-051). For the camera, `sweepDegrees` is from one end of the sweep to the other and `sweepSeconds` one way; `holdSeconds` is how long its alarm lasts after it loses sight, and it calls guards within `callRadius` every `callRepeatSeconds` (D-050).

`sensors` is for laser gates and alarm sensors (D-057): a trip rings for `holdSeconds`, calling guards within `callRadius` every `callRepeatSeconds`, and a sensor trips on movement faster than `tripSpeed` m/s or a landing.

Loaded: `sensors`, `navigation`, `alarm`, `types.camera` (needed by a level with cameras), and per guard type everything shown for `patrol` except `health` (nothing wears a guard down: one dart or one takedown is enough), all required. The shipped file has `patrol`, `supervisor`, `heavy`, `dog` and `camera`.

## 4. gadgets.json

```json
{
  "version": 3,
  "gadgets": {
    "stunBaton":  { "takedownSeconds": 1.5, "reach": 1.4, "behindDegrees": 120, "aimDegrees": 60, "swingSeconds": 0.6 },
    "dartPistol": { "sleepSeconds": 1.0, "range": 20, "cooldownSeconds": 1.0, "lampHitRadius": 0.25 },
    "lockpick":   { "pickSecondsByTier": [3, 5, 8], "sealedMultiplier": 2.0 },
    "coin":       { "throwSpeed": 11, "cooldownSeconds": 0.6, "lifetimeSeconds": 10 },
    "smokeBomb":  { "throwSpeed": 10, "cooldownSeconds": 1.0, "lifetimeSeconds": 10, "radius": 4, "seconds": 8, "riseMetres": 1.0, "blockMetres": 0.8 },
    "jammer":     { "radius": 10, "seconds": 15, "cooldownSeconds": 1.0 },
    "grapple":    { "range": 15, "aimDegrees": 12, "pullSpeed": 8, "cooldownSeconds": 6, "clearance": 0.5 },
    "sleepGrenade": { "throwSpeed": 10, "cooldownSeconds": 1.0, "lifetimeSeconds": 10, "radius": 5, "seconds": 3, "sleepSeconds": 1.0, "riseMetres": 0.6 }
  }
}
```

`stunBaton`: a takedown takes `takedownSeconds`, needs the guard within `reach` metres and within `aimDegrees` of the view, and the player within the `behindDegrees` wedge at the guard's back. `swingSeconds` is the wait after a swing at nothing. `dartPistol`: the guard drops `sleepSeconds` after a hit, `range` is how far a dart flies, `cooldownSeconds` the wait between shots and `lampHitRadius` how near a lamp a dart must pass to break it. `lockpick`: `pickSecondsByTier` is the time for lock tiers 1 to 3, multiplied by `sealedMultiplier` for a door sealed by a lockdown (D-039). `coin`: thrown at `throwSpeed` m/s, `cooldownSeconds` between throws, and gone after `lifetimeSeconds`.

`smokeBomb`: thrown at `throwSpeed`, gone after `lifetimeSeconds` if it never lands; its cloud of `radius` metres sits `riseMetres` above the landing spot for `seconds` and blocks a line passing through more than `blockMetres` of it. `jammer`: stops cameras, sensors and lasers within `radius` for `seconds` (D-058). `grapple`: an anchor must be within `range` and `aimDegrees` of the view; the player is pulled at `pullSpeed` m/s, passing `clearance` metres above the higher end (D-056).

`sleepGrenade`: thrown and lost like a smoke bomb. Where it lands it leaves a cloud of `radius` metres for `seconds`, its middle `riseMetres` above the spot. A guard or dog in the cloud with nothing solid between it and the middle drops `sleepSeconds` later, as with a dart. The player is not affected (D-066).

Carry limits are in `player.json` and noise radii in `noise.json`. Which mission hands out each gadget is `campaign.json`. Costs come in M13.

## 4a. audio.json

What the player hears. What guards hear is `noise.json` (D-044).

```json
{
  "version": 2,
  "masterVolume": 0.8,
  "fullVolumeMetres": 1.5,
  "occlusion": { "strength": 0.8, "muffledHertz": 600 },
  "footsteps": {
    "walkStrideMetres": 0.75, "runStrideMetres": 1.1, "crouchStrideMetres": 0.6,
    "runVolume": 1.4, "crouchVolume": 0.35
  },
  "rhythm": { "lockpickClickSeconds": 0.35, "hackBeepSeconds": 0.5 },
  "heartbeatAtOrBelowHealth": 25,
  "music": { "suspiciousLevel": 0.6, "riseSeconds": 1.5, "fallSeconds": 4.0 },
  "subtitles": { "seconds": 3.0, "lines": 3 },
  "sounds": {
    "footstepConcrete": { "volume": 0.45, "rangeMetres": 14 },
    "alarm": { "volume": 0.3, "rangeMetres": 0 }
  }
}
```

`sounds` must name every sound (the example is cut short): `footstepConcrete`, `footstepCarpet`, `footstepMetal`, `footstepGlass`, `land`, `doorOpen`, `doorClose`, `unlock`, `lockpick`, `switchClick`, `coin`, `throwCoin`, `dartShot`, `dartHit`, `lampBreak`, `batonSwing`, `takedown`, `bodyDrop`, `locker`, `terminalBeep`, `terminalDone`, `guardNotice`, `guardAlert`, `blow`, `alarm`, `hum`, `heartbeat`, `smokeBurst`, `jammerPulse`, `grappleFire`, `sensorTrip`, `radioCheck`, `radioMissing`, `footstepGrass`, `footstepGravel`, `dogBark`, `dogGrowl`, `sleepGas`, `music`, `tension`. `volume` is 0 to 1. A sound is at full volume within `fullVolumeMetres` and silent beyond its `rangeMetres`; 0 means it is heard the same everywhere. `occlusion.strength` is how much walls take away, and `muffledHertz` the low-pass cutoff of a fully muffled sound. `footsteps` sets how far one step covers and how loud running and crouching are. `rhythm` is the time between clicks of a pick and beeps of a hack. `music`: the drone plays through a mission, and the tension layer rises over it to `suspiciousLevel` while guards are suspicious or searching and to full while one is after the player; `riseSeconds` and `fallSeconds` are the time from nothing to full and back. `subtitles`: how long a caption stays and how many show at once.

## 5. difficulty.json

```json
{
  "version": 1,
  "modes": {
    "easy":   { "detectionSpeed": 0.7, "summary": "Slower to spot you. Fewer guards, more checkpoints." },
    "normal": { "detectionSpeed": 1.0, "summary": "The job as it was planned." },
    "hard":   { "detectionSpeed": 1.4, "summary": "Quicker to spot you. More guards, fewer checkpoints." }
  }
}
```

All three modes must be there. `detectionSpeed` multiplies how fast every guard, dog and camera becomes sure of what it sees. `summary` is shown at the briefing. Who stands where and where the checkpoints are is written in each mission file (section 7, D-083).

## 6. economy.json

```json
{
  "version": 2,
  "missionPayout": { "mission_01": 5000, "mission_02": 7500, "mission_03": 10000, "mission_04": 13000, "mission_05": 16000, "mission_06": 20000 },
  "upgrades": [
    { "id": "darts", "name": "Dart pouch", "effect": "carry", "gadget": "dartPistol",
      "levels": [ { "price": 4000, "value": 2 }, { "price": 7000, "value": 4 } ] },
    { "id": "picks", "name": "Fine picks", "effect": "lockpickTime",
      "levels": [ { "price": 3000, "value": 0.75 }, { "price": 6000, "value": 0.55 } ] },
    { "id": "soles", "name": "Soft soles", "effect": "movementNoise",
      "levels": [ { "price": 4000, "value": 0.85 }, { "price": 8000, "value": 0.7 } ] }
  ]
}
```

`missionPayout` is by level `id`; a level not listed pays nothing. Bonuses are written with their optional goals in the mission file (D-048). `upgrades` (the example is cut short) is what the shop sells, shown in this order; ids must differ and are what the save keeps. Each level's `value` is the whole effect at that level, not an addition to the level before. `effect` is `carry` (`gadget` names a counted gadget and `value`, 1 or more, is how many more are carried), `lockpickTime` (`value`, 0.1 to 1, is the share of the time a lock still takes) or `movementNoise` (likewise for how far footsteps and landings are heard).

## 7. Mission and level file

One file per mission. Geometry is made of primitives so levels can be written by hand or saved by the in-game editor. The example is cut down from `missions/mission_01.json`.

```json
{
  "version": 1,
  "id": "mission_01",
  "name": "Meridian Tower",
  "description": "Break into the corporate tower and steal the Helix data core.",
  "seed": 1001,
  "ambientLight": 0.05,
  "startClockMinutes": 134,
  "grade": { "saturation": 1.0, "contrast": 1.05, "shadowTint": [0.95, 0.99, 1.08], "highlightTint": [1.05, 1.0, 0.94] },
  "targetSeconds": 900,
  "floors": [
    { "id": "b1", "label": "B1 GARAGE", "y": 0 },
    { "id": "f1", "label": "1 LOBBY", "y": 4 }
  ],
  "geometry": [
    { "id": "slab_b1", "type": "box", "pos": [0, -0.15, 0], "size": [32.3, 0.3, 20.3], "material": "concrete" },
    { "id": "stair_a", "type": "stairs", "from": [15, 0, -8.4], "to": [11, 2, -8.4], "width": 1.4, "steps": 8, "material": "metal" }
  ],
  "doors": [
    { "id": "d_vault", "pos": [-8, 17.1, -5.5], "size": [0.15, 2.2, 1.4], "locked": true, "lockTier": 3, "keycard": "vault" }
  ],
  "props": [
    { "id": "locker_14_w", "type": "locker", "pos": [-15.55, 16, 6.5], "rotationDegrees": 90, "canHideBody": true }
  ],
  "cameras": [
    { "id": "cam_vault", "pos": [-6.4, 19.3, 9.65], "facingDegrees": 180 }
  ],
  "lasers": [
    { "id": "laser_vault", "from": [15.6, 0, -13.8], "to": [15.6, 0, -5.2], "heights": [0.4, 0.95, 1.5], "onSeconds": 3.0, "offSeconds": 2.0 }
  ],
  "sensors": [
    { "id": "s_vault", "pos": [19.7, 3.3, -9.5], "min": [16.4, -0.1, -12.4], "max": [19.85, 2.5, -6.8] }
  ],
  "anchors": [
    { "id": "a_container", "pos": [-17, 3.2, -6.6], "land": [-17, 2.6, -8] }
  ],
  "terminals": [
    { "id": "t_vault", "pos": [-7.73, 17.4, -3.9], "action": "openDoor", "target": "d_vault", "hackSeconds": 8 },
    { "id": "t_camera", "pos": [4.7, 9.14, 4.6], "action": "disableCamera", "target": "cam_vault", "hackSeconds": 6 }
  ],
  "lights": [
    { "id": "l_hall_14_a", "type": "spot", "pos": [0, 19.8, 0], "dir": [0, -1, 0], "color": [1.0, 0.9, 0.7], "intensity": 1.0, "range": 12, "coneDegrees": 70, "castsShadow": true, "flicker": 0.0, "fixture": true }
  ],
  "switches": [
    { "id": "sw_14", "pos": [5.83, 17.25, 3.2], "controls": ["l_hall_14_a"] },
    { "id": "br_a", "pos": [0.75, 4.55, 10.52], "controls": ["h_nw", "h_ne"], "breaker": true }
  ],
  "guards": [
    {
      "id": "g2", "type": "patrol", "spawn": [-5.5, 16, -8],
      "route": [
        { "pos": [-5.5, 16, -8], "waitSeconds": 5, "lookDegrees": 90 },
        { "pos": [-10, 16, 7.5], "waitSeconds": 4, "lookDegrees": 180 }
      ],
      "loop": "pingpong"
    }
  ],
  "reinforcements": [
    { "id": "r1", "type": "patrol", "spawn": [-14, 4, 7.5], "route": [{ "pos": [-14, 4, 7.5] }] }
  ],
  "checkpoints": [{ "id": "cp_stair_0", "pos": [10.9, 0, -8.1], "notOnHard": true }],
  "hardGuards": [
    { "id": "x_servers", "type": "patrol", "spawn": [11, 8, -4], "route": [{ "pos": [11, 8, -4] }, { "pos": [11, 8, 7.5] }], "loop": "pingpong" }
  ],
  "easyCheckpoints": [{ "id": "cpe_lobby", "pos": [14, 4, 6] }],
  "items": [
    { "id": "helix_core", "type": "target", "name": "Helix data core", "pos": [-13, 17.14, -6] },
    { "id": "cash_vault", "type": "loot", "name": "bearer bonds", "pos": [-15.25, 17.08, -3.4], "value": 1500 },
    { "id": "keycard_vault", "type": "keycard", "name": "vault keycard", "pos": [8, 13, 5], "keycard": "vault" }
  ],
  "lifts": [
    { "id": "lift_0_up", "panel": [9.2, 1.4, -9.81], "to": [8.5, 4, -8.5], "facingDegrees": 0, "label": "1 LOBBY" }
  ],
  "zones": [
    { "id": "z_vault", "min": [-15.85, 15.5, -9.85], "max": [-8.15, 18, -2.15] },
    { "id": "z_roof", "min": [-10, 19.5, 5], "max": [-6, 22, 8] }
  ],
  "objectives": {
    "primary": [
      { "id": "reach_vault", "type": "reachArea", "areas": ["z_vault"], "text": "Reach the vault on floor 14" },
      { "id": "steal_core", "type": "collect", "item": "helix_core", "text": "Steal the Helix data core" },
      { "id": "escape", "type": "escape", "areas": ["z_roof"], "text": "Leave the way you can" }
    ],
    "optional": [
      { "id": "unseen", "type": "neverDetected", "bonus": 2000, "text": "Stay unseen" },
      { "id": "no_harm", "type": "noHarm", "bonus": 1000, "text": "No one hurt" },
      { "id": "only_target", "type": "collectOnly", "bonus": 500, "text": "Take only the target" }
    ]
  },
  "entryPoints": [
    { "id": "e_ledge", "name": "Window ledge, floor 12", "pos": [-16.8, 12, 0], "facingDegrees": 270, "risk": "medium", "note": "Needs the grappling hook", "requires": ["grapple"] },
    { "id": "e_lobby", "name": "Lobby with stolen keycard", "pos": [1.6, 4, 8.9], "facingDegrees": 180, "risk": "high", "note": "Fast, but two guards watch it", "grants": ["staff"] }
  ]
}
```

Field notes
- `floors` (optional) give each storey a name and the height of its floor. The briefing draws the building section from them, and the minimap shows one at a time; a level without them has no minimap.
- `grade` (optional): the level's own colour grade, as `render.grade` in `app.json`. Missions 2 to 6 have one.
- `geometry.type`: `box`, `stairs`, `ramp`. A box's `pos` is its centre. Materials: `concrete`, `carpet`, `metal`, `glass`, `grass`, `gravel`, `polished` (stone floor: only the top face is polished, the rest looks like concrete, and it sounds and carries noise as concrete does, D-076). `stairs` and `ramp` climb from `from` to `to`, along X or along Z, `width` wide; stairs have `steps` steps of at most 0.3 m each, and a ramp works out its own (D-047).
- `lights.type`: `point`, `spot`. `range` is where the light fades to zero, `coneDegrees` (spot lights) the full cone angle, and `dir` may have any length. `castsShadow` (optional) is true unless given. `flicker` (optional) is 0 to 1: the share of brightness a flickering lamp can lose. `fixture: false` draws no lamp, for light from outside. A level may have 64 lights (D-053).
- `switches` (optional): `pos` is the centre of a small cube on the wall face. `controls` lists the lamp ids the switch turns off and on. A light's optional `switch` must name a switch that exists, but `controls` is what takes effect (D-023). A switch turns all its lamps off if any is on, otherwise all on. With `breaker: true` it turns each of its lamps over instead, so breakers that share lamps make a puzzle, and it is drawn twice as tall (D-061).
- `seed` (optional, 1 if absent) seeds the random numbers of the level, such as flicker.
- `doors` (optional): `pos` and `size` describe the closed door. It slides along its longer horizontal side (D-021). `locked` is required. `lockTier` (1 to 3, 1 if absent) sets how long the lock takes to pick. `keycard` (optional) names the card that opens it.
- `props` (optional): only `locker` is loaded; other types are skipped with a warning. `pos` is on the floor at the middle of the locker, which is 0.9 x 2.0 x 0.6 m and solid. `rotationDegrees` is rounded to a quarter turn. With `canHideBody` one body fits inside.
- `cameras` (optional): `pos` is the lens and `facingDegrees` the middle of the sweep. Their settings are `types.camera` in `guards.json`.
- `terminals` (optional): `pos` is the middle of a small screen. `action` is `openDoor` (`target` names a door), `disableCamera` (a camera) or `disableLaser` (a laser), and `hackSeconds` is how long E is held.
- `lasers` (optional): beams run from `from` to `to`, one at each of `heights` above them. With `onSeconds` and `offSeconds` the gate blinks, offset by `phaseSeconds`.
- `sensors` (optional): `pos` is the device on the wall, `min` and `max` the watched box. Start `min` a little below the floor so that feet are inside. The outline is drawn on the floor of its storey.
- `anchors` (optional): `pos` is the ring the hook catches and `land` where the player's feet end up (D-056).
- `guards` (optional): `type` names a type in `guards.json`. `spawn` is where the guard starts. `route` needs at least one point; `waitSeconds` (0 if absent) and `lookDegrees` are optional. `loop` is `loop` (back to the first point, and the default), `pingpong` (reverse at the end) or `once`. `notOnEasy` (optional) keeps a guard away on easy. At most 24 flashlights give light (D-083); dogs carry none.
- `hardGuards` (optional) are written like `guards` and are there as well on hard. `easyCheckpoints` (optional) are written like `checkpoints` and are there as well on easy, and a checkpoint with `notOnHard` is left out on hard (D-083). On normal the level is `guards` and `checkpoints` alone.
- `reinforcements` (optional) are written like `guards` and arrive during a lockdown, in the order listed.
- `checkpoints` (optional): `pos` is on the floor (D-036).
- `lookDegrees` and every `facingDegrees`: 0 is +Z, increasing clockwise seen from above.
- `items` (optional): `type` is `target`, `loot` (`value` is paid if taken) or `keycard` (`keycard` is the name doors ask for). `pos` is the middle.
- `lifts` (optional): `panel` is the button, `to` where the player arrives (on the floor) and `label` the floor shown in the prompt (D-049).
- `zones` (optional): boxes of space that objectives name.
- `objectives` (optional): `type` is `reachArea` or `escape` (with `areas`), `collect` (with `item`), or, for optional ones, `neverDetected`, `noHarm` or `collectOnly`. `escape` counts only once the other primary goals are done, and the mission is complete when all primary goals are. A level without primary goals never completes.
- `entryPoints` (at least one): `pos` is on the floor. `risk` is `low`, `medium` or `high`, and `note` a line for the briefing. `requires` lists gadget ids the loadout must hold (D-046), and `grants` the keycards the player arrives with.
- `startClockMinutes` (optional) is the in-game time at the start, in minutes after midnight. `targetSeconds` (optional) is the time to beat for a medal.

## 8. Save file

`%LOCALAPPDATA%\nightshift\save_1.json` (D-052).

```json
{
  "version": 2,
  "money": 8500,
  "unlockedGadgets": ["stunBaton", "dartPistol", "coin", "lockpick", "grapple"],
  "upgrades": { "darts": 1 },
  "missions": {
    "mission_01": { "completed": true, "bestTimeSeconds": 912.5, "medals": ["unseen", "noTakedowns"], "optionalsDone": ["unseen", "no_harm"], "bestPay": 8000, "hardest": "normal" }
  },
  "settings": { "difficulty": "normal" }
}
```

`medals` are `unseen`, `noTakedowns` and `underTime`. `difficulty` is the one last played, `easy`, `normal` or `hard`. `upgrades` holds the level bought of each, by id. `bestPay` is the most one run of the mission has come to, and a replay pays only what beats it. `hardest` is the hardest difficulty it was finished on, or empty.

A version 1 file is still read: it has no upgrades, its finished missions count as finished on normal, and their `bestPay` is taken to be the payout and the bonuses of the goals listed (D-084). It is written back as version 2.

### Suspended mission

`mission.json` beside the save holds a mission left part way (D-087). The game writes it at each checkpoint and on quitting, and removes it when that run is finished or abandoned.

```json
{
  "version": 1,
  "level": "mission_02",
  "checksum": 2868164403,
  "difficulty": "hard",
  "entry": 0,
  "loadout": ["stunBaton", "dartPistol", "coin", "lockpick"],
  "seconds": 312.5,
  "state": [1.0, true, 3]
}
```

`state` is a list of unnamed values, read in the order the `serialize` members list them; it is not meant to be edited. `version` is the number of that layout. `checksum` is of the level file: a mission file that has changed since cannot be gone on with. A file that cannot be used is renamed to `mission.broken.json`.

## 9. Settings file

What the player has chosen (D-079). `data/settings.json` holds the values the game comes with and must name every field. `%LOCALAPPDATA%\nightshift\settings.json` is the player's own; it is written on leaving the settings screen, and fields it does not name keep the shipped values. A file that cannot be used is renamed to `settings.broken.json`.

```json
{
  "version": 1,
  "controls": {
    "mouseSensitivity": 100,
    "invertY": false,
    "keys": {
      "moveForward": ["W"], "moveBack": ["S"], "moveLeft": ["A"], "moveRight": ["D"],
      "jump": ["SPACE"], "crouch": ["C", "L CTRL"], "run": ["L SHIFT"], "interact": ["E"],
      "useGadget": ["LMB", "F"],
      "slot1": ["1"], "slot2": ["2"], "slot3": ["3"], "slot4": ["4"]
    }
  },
  "audio": { "master": 100, "effects": 100, "music": 70 },
  "graphics": { "fullscreen": false, "width": 1280, "height": 720, "vsync": true, "fieldOfView": 70, "bloom": true },
  "accessibility": {
    "colourBlind": false, "uiScale": 100, "subtitles": false, "reduceMotion": false,
    "toggleCrouch": false, "toggleRun": false
  }
}
```

Volumes are 0 to 100 percent of the mix in `audio.json`. `mouseSensitivity` is 10 to 300 percent, `fieldOfView` (vertical) 50 to 100 degrees, `uiScale` (the in-game display) 80 to 150 percent. `width` and `height` are the window's when not `fullscreen`. A control takes up to two keys, named as on the settings screen (`platform::keyName`), with `""` for an empty place. Esc, the function keys, Backspace and Delete cannot be used.

## 10. Validation rules

- Unknown fields are ignored with a warning. Missing required fields are an error.
- Numbers must be in sane ranges (for example `fovDegrees` 10 to 360). Out-of-range values are clamped with a warning.
- Ids must be unique inside a file. References (`switch`, `target`, `area`) must resolve.
- Bump `version` when a format changes, and write a migration or update this document.
