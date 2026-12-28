#pragma once

#include "game/interaction.h"
#include "game/inventory.h"

#include <glm/vec2.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace ns::game {

enum class Stance { Standing, Crouching, Running };

// The status banner (docs/UI_SPEC.md section 3.2).
enum class SecurityStatus { Undetected, Suspected, Hunted, Spotted, Lockdown };

// Why the mission is over, if it is (GDD section 13).
enum class Failure { None, Health, Seen };

// The ring over a guard's head (docs/UI_SPEC.md section 3.7).
struct AwarenessMarker {
    glm::vec2 position{}; // of the ring's centre, as shares of the screen from the top left
    float fill = 0.0f;    // 0 to 1
    bool detected = false;  // alerted: a red exclamation mark instead of a question mark
    bool attending = false; // suspicious: stopped for something
    bool searching = false;
};

// Contents of data/hud.json that decide which guards get a ring.
struct MarkerSettings {
    float rangeMetres = 30.0f; // shown this near, in line of sight
    float aboveHeadMetres = 0.45f;
};

// The marker at a side of the screen for a guard that is aware of the player and out of
// view (docs/UI_SPEC.md section 3.8).
struct EdgeMarker {
    bool right = false; // at the right edge, else the left
    float metres = 0.0f;
    bool alert = false; // after the player, not only wondering
};

// Contents of data/hud.json that decide what the minimap knows.
struct MapSettings {
    float rememberSeconds = 5.0f; // a guard seen or heard stays on the map this long
    float hearMetres = 12.0f;     // footsteps this near on the same floor put a guard on it
    float seeMetres = 30.0f;
    float seeHalfDegrees = 55.0f; // to either side of where the player looks
    float coneMetres = 6.0f;      // the drawn length of a view cone
};

// Positions on the minimap are shares of its width and height, from the top left.
struct MapRect {
    glm::vec2 min{};
    glm::vec2 max{};
};

enum class MapMood { Calm, Wary, Alert };

struct MapMarker {
    glm::vec2 position{};
    float yawDegrees = 0.0f; // 0 up the map, clockwise
    float fovDegrees = 0.0f;
    float coneMetres = 0.0f;
    MapMood mood = MapMood::Calm;
    bool cone = false; // seen now, so its view is shown
    bool supervisor = false;
    bool dog = false;
    bool heavy = false;
};

// Something on the minimap that must not be walked into: a laser gate or a watched space.
struct MapHazard {
    glm::vec3 min{};
    glm::vec3 max{};
    bool beam = false; // a laser gate, else a sensor's space
};

struct MapState {
    bool shown = false;
    std::string floorLabel;
    std::vector<MapRect> walls;
    glm::vec2 player{};
    float playerYaw = 0.0f;
    float shareOfMetre = 0.0f;
    std::vector<MapMarker> guards;
    std::vector<MapMarker> cameras;
    std::vector<MapRect> beams; // laser gates that are on
    std::vector<MapRect> zones; // watched by alarm sensors
    std::optional<glm::vec2> goal;
};

// A ring over something the grappling hook can catch.
struct AnchorMarker {
    glm::vec2 position{}; // as shares of the screen from the top left
    bool aimed = false;   // the one a shot would go to
};

struct HudObjective {
    std::string text;
    bool optional = false;
    bool done = false;
    bool failed = false;
    bool current = false;
    float sinceDone = 0.0f;
    float sinceTurn = 0.0f;
};

// A sound put into words, and which way it came from (docs/UI_SPEC.md section 3.13).
enum class Caption {
    Alarm,
    RadioCheck,
    RadioMissing,
    SensorTrip,
    DogBark,
    DogGrowl,
    GuardNotice,
    GuardAlert,
};

enum class Side { None, Ahead, Right, Behind, Left };

struct Subtitle {
    Caption caption = Caption::Alarm;
    Side side = Side::None;
};

// Everything the HUD shows. The ui module reads only this (docs/UI_SPEC.md section 7).
struct HudState {
    float visibility = 0.0f;  // 0 to 100, smoothed
    float noiseMetres = 0.0f; // how far the player can be heard
    Stance stance = Stance::Standing;
    std::vector<AwarenessMarker> guards; // those with something to show

    SecurityStatus status = SecurityStatus::Undetected;
    int guardsAlerted = 0;         // searching or after the player
    int guardCount = 0;            // no banner without guards
    float lockdownSeconds = -1.0f; // until the lockdown while the alarm rings, else negative
    float damageFlash = 0.0f;      // 0 to 1, for the red edges
    bool checkpointMessage = false;
    bool missedCheckInMessage = false; // a supervisor has found a guard missing
    bool stillStandingMessage = false; // a dose was not enough for a heavy guard
    Failure failure = Failure::None;
    float seconds = 0.0f; // since the start, for pulsing

    // The gadget slots, in order. A count of -1 is not counted (the baton, the hook).
    std::array<int, slotCount> gadgets{-1, 0, 0, 0};
    Loadout slots = defaultLoadout;
    Gadget selected = Gadget::Baton;
    float cooldown = 0.0f; // of the selected gadget, 1 just used to 0 ready
    float jamSeconds = 0.0f; // the jammer is still working for this long
    bool grappleReady = false; // the hook is aimed at an anchor it can use
    std::vector<AnchorMarker> anchors; // shown while the hook is out
    float smoke = 0.0f;                // 0 to 1, how deep in smoke the eyes are

    Action prompt = Action::None; // what the interaction key would do, or is doing
    float progress = -1.0f;       // of an action that takes time, 0 to 1, else negative
    std::string promptDetail;     // what the action is about, such as a floor or an item

    std::vector<HudObjective> objectives; // primary first
    MapState map;
    std::vector<EdgeMarker> edges;
    bool hiding = false;      // inside a locker
    std::vector<Subtitle> subtitles; // empty when they are turned off
    std::string interactKey = "E";   // the names of the keys the player has chosen
    std::string useKey = "LMB";      // for the gadget
    float missionSeconds = 0.0f;
    int clockMinutes = 0;     // after midnight
};

struct HudTimings {
    float smoothingSeconds = 0.15f; // the meter reaches a new value in about this long
    float noiseHoldSeconds = 0.4f;  // a landing stays on the noise meter this long
    float damageFadeSeconds = 1.5f; // a full red edge fades out in this long
    float damageFullAt = 25.0f;     // this much damage turns the edges fully red
    float messageSeconds = 2.0f;    // a message such as "checkpoint" stays this long
};

// What happened during one tick.
struct HudInput {
    float visibility = 0.0f;
    float noiseMetres = 0.0f;
    bool landed = false;
    Stance stance = Stance::Standing;
    float damage = 0.0f;
    bool checkpoint = false; // one was just reached
    bool shot = false;       // a gadget made a single sound, to hold on the noise meter
    bool missedCheckIn = false; // a guard was just found missing
    bool stillStanding = false; // a guard was just dosed and stayed up
};

// Turns the raw values of each tick into what the HUD shows.
class HudTracker {
public:
    explicit HudTracker(const HudTimings& timings) : timings_(timings) {}

    void update(float stepSeconds, const HudInput& input);
    const HudState& state() const { return state_; }

private:
    HudTimings timings_;
    HudState state_;
    float heldNoise_ = 0.0f;
    float holdLeft_ = 0.0f;
    float messageLeft_ = 0.0f;
    float radioLeft_ = 0.0f;
    float standingLeft_ = 0.0f;
    bool started_ = false;
};

} // namespace ns::game
