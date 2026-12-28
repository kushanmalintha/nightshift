#pragma once

#include <glm/vec3.hpp>
#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ns::core {
class JsonObject;
}

namespace ns::world {

enum class Material { Concrete, Carpet, Metal, Glass, Grass, Gravel, Polished, Count };

inline constexpr std::size_t materialCount = static_cast<std::size_t>(Material::Count);

// How many of a level's lights are used, by the renderer and the visibility value alike.
inline constexpr std::size_t maxLights = 64;

// How many guard flashlights are used on top of those.
inline constexpr std::size_t maxFlashlights = 24;

// An axis-aligned box; position is its centre.
struct Box {
    std::string id;
    glm::vec3 center{};
    glm::vec3 size{};
    Material material = Material::Concrete;
};

// A sliding door. It moves sideways along its width when opened.
struct Door {
    std::string id;
    glm::vec3 center{}; // when closed
    glm::vec3 size{};
    bool locked = false;
    int lockTier = 1; // 1 to 3, how long the lock takes to pick
    std::string keycard; // the card that opens it, if any
};

// A tall cupboard. It is solid (one of the level's boxes) and may hide a body.
struct Locker {
    std::string id;
    glm::vec3 position{}; // on the floor
    glm::vec3 size{};
    bool canHideBody = true;
};

enum class TerminalAction { OpenDoor, DisableCamera, DisableLaser };

// A screen that can be hacked to open a door or turn off a camera or a laser gate.
struct Terminal {
    std::string id;
    glm::vec3 position{}; // its middle
    std::size_t door = 0; // index into Level::doors, for OpenDoor
    float hackSeconds = 1.0f;
    TerminalAction action = TerminalAction::OpenDoor;
    std::size_t camera = 0; // index into Level::cameras, for DisableCamera
    std::size_t laser = 0;  // index into Level::lasers, for DisableLaser
};

// One storey, for the briefing and the minimap.
struct Floor {
    std::string id;
    std::string label;
    float y = 0.0f; // the height of its floor
};

enum class ItemType {
    Target,  // what the mission is about
    Loot,    // worth money, but the player was not asked to take it
    Keycard, // opens the doors that name it
};

// Something lying about that can be picked up.
struct Item {
    std::string id;
    ItemType type = ItemType::Loot;
    std::string name;
    glm::vec3 position{}; // its middle
    int value = 0;        // money, for loot
    std::string keycard;  // the card this is, for a keycard
};

// A box of space objectives refer to.
struct Zone {
    std::string id;
    glm::vec3 min{};
    glm::vec3 max{};
};

enum class ObjectiveType {
    ReachArea,     // be in one of the zones
    Collect,       // take the item
    Escape,        // be in one of the zones once everything else is done
    NeverDetected, // optional: no guard or camera ever detects the player
    NoHarm,        // optional: no guard is knocked out
    CollectOnly,   // optional: no loot is taken
};

struct Objective {
    std::string id;
    ObjectiveType type = ObjectiveType::Collect;
    std::string text;
    std::vector<std::size_t> zones; // into Level::zones
    std::size_t item = 0;           // into Level::items, for Collect
    int bonus = 0;                  // paid for an optional one
};

// A lift button: using it takes the player to another floor.
struct Lift {
    std::string id;
    glm::vec3 panel{};  // the middle of the button plate
    glm::vec3 to{};     // where the player arrives, on the floor
    float facingDegrees = 0.0f;
    std::string label;  // the floor it goes to
};

// A security camera on a wall or ceiling.
struct CameraSpawn {
    std::string id;
    glm::vec3 position{}; // of the lens
    float facingDegrees = 0.0f; // the middle of its sweep
};

// A gate of red beams across a way. Touching a beam sets off the building alarm.
struct Laser {
    std::string id;
    glm::vec3 from{}; // on the floor, where one post stands
    glm::vec3 to{};   // where the other stands
    std::vector<float> heights; // of the beams above the floor
    float onSeconds = 0.0f;     // with offSeconds, the gate blinks; 0 is always on
    float offSeconds = 0.0f;
    float phaseSeconds = 0.0f;  // how far into its blinking it starts
};

// An alarm sensor: it watches a box of space and notices anyone moving fast in it.
struct Sensor {
    std::string id;
    glm::vec3 position{}; // of the device, on a wall or ceiling
    glm::vec3 min{};      // the space watched
    glm::vec3 max{};
};

// Something overhead the grappling hook can catch on.
struct Anchor {
    std::string id;
    glm::vec3 position{}; // the ring the hook catches
    glm::vec3 land{};     // on the floor, where the player ends up
};

// A wall switch for one or more lamps.
struct Switch {
    std::string id;
    glm::vec3 position{};
    std::vector<std::size_t> lights; // indices into Level::lights
    bool breaker = false; // turns each of its lamps over, instead of all off or all on
};

enum class LightType { Point, Spot };

struct Light {
    std::string id;
    LightType type = LightType::Point;
    glm::vec3 position{};
    glm::vec3 direction{0.0f, -1.0f, 0.0f}; // spot lights only, unit length
    glm::vec3 color{1.0f};                  // linear
    float intensity = 1.0f;
    float range = 1.0f;
    float coneDegrees = 360.0f; // spot lights only, full angle
    bool castsShadow = true;
    float flicker = 0.0f; // 0 steady, 1 can go dark
    bool fixture = true;  // false for light from outside: no lamp is drawn
};

struct EntryPoint {
    std::string id;
    std::string name;
    glm::vec3 position{}; // on the floor
    float facingDegrees = 0.0f;
    std::string risk = "medium";        // low, medium or high
    std::string note;                   // a line for the briefing
    std::vector<std::string> requires_; // gadgets the loadout must hold
    std::vector<std::string> grants;    // keycards the player arrives with
};

// One stop on a guard's patrol.
struct Waypoint {
    glm::vec3 position{}; // on the floor
    float waitSeconds = 0.0f;
    std::optional<float> lookDegrees; // where to face while waiting
};

enum class RouteLoop {
    Loop,     // back to the first point
    PingPong, // turn round at each end
    Once,     // stop at the last point
};

struct GuardSpawn {
    std::string id;
    std::string type;     // a type of data/guards.json
    glm::vec3 position{}; // on the floor
    std::vector<Waypoint> route; // at least one
    RouteLoop loop = RouteLoop::Loop;
    bool notOnEasy = false; // stays away on the easiest difficulty
};

// A safe place where progress is kept (GDD section 13).
struct Checkpoint {
    std::string id;
    glm::vec3 position{}; // on the floor
    bool notOnHard = false;
};

// The parts of a mission file that are used so far (docs/DATA_FORMATS.md section 7).
// How the finished picture is coloured. The values as they are change nothing.
struct ColorGrade {
    float saturation = 1.0f;
    float contrast = 1.0f;
    glm::vec3 shadowTint{1.0f};    // multiplies the dark end
    glm::vec3 highlightTint{1.0f}; // and the light end
};

struct Level {
    std::uint32_t checksum = 0; // of the file, to tell whether it has changed
    std::string id;
    std::string name;
    std::string description;
    std::uint64_t seed = 1;
    float ambientLight = 0.0f;
    std::vector<Box> boxes;
    std::vector<Door> doors;
    std::vector<Light> lights;
    std::vector<Switch> switches;
    std::vector<Locker> lockers;
    std::vector<Terminal> terminals;
    std::vector<GuardSpawn> guards;
    std::vector<GuardSpawn> reinforcements; // arrive during a lockdown
    std::vector<Checkpoint> checkpoints;
    std::vector<GuardSpawn> hardGuards;      // who are there as well on hard
    std::vector<Checkpoint> easyCheckpoints; // that there are as well on easy
    std::vector<EntryPoint> entryPoints; // at least one
    std::vector<Floor> floors;           // lowest first
    std::vector<Item> items;
    std::vector<Zone> zones;
    std::vector<Objective> objectives;   // the primary ones
    std::vector<Objective> optionals;
    std::vector<Lift> lifts;
    std::vector<CameraSpawn> cameras;
    std::vector<Laser> lasers;
    std::vector<Sensor> sensors;
    std::vector<Anchor> anchors;
    int startMinutes = 0;      // the clock when the mission starts, minutes after midnight
    float targetSeconds = 0.0f; // finishing faster earns a medal
    std::optional<ColorGrade> grade; // in place of the one in data/app.json
};

// Reads the fields of a "grade" object.
ColorGrade readColorGrade(core::JsonObject& object);

// Which storey a height is on, as an index into level.floors; none if there are no floors.
std::optional<std::size_t> floorAt(const std::vector<Floor>& floors, float y);

// Throws core::ConfigError for data that cannot be used. Appends warnings for anything
// ignored or clamped. fileName is only used in messages.
Level parseLevel(const nlohmann::json& json, const std::string& fileName,
                 std::vector<std::string>& warnings);

} // namespace ns::world
