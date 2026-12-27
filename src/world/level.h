#pragma once

#include <glm/vec3.hpp>
#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ns::world {

enum class Material { Concrete, Carpet, Metal, Glass, Count };

inline constexpr std::size_t materialCount = static_cast<std::size_t>(Material::Count);

// How many of a level's lights are used, by the renderer and the visibility value alike.
inline constexpr std::size_t maxLights = 16;

// How many guard flashlights are used on top of those.
inline constexpr std::size_t maxFlashlights = 8;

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
};

// A tall cupboard. It is solid (one of the level's boxes) and may hide a body.
struct Locker {
    std::string id;
    glm::vec3 position{}; // on the floor
    glm::vec3 size{};
    bool canHideBody = true;
};

// A screen that can be hacked to open a door.
struct Terminal {
    std::string id;
    glm::vec3 position{}; // its middle
    std::size_t door = 0; // index into Level::doors
    float hackSeconds = 1.0f;
};

// A wall switch for one or more lamps.
struct Switch {
    std::string id;
    glm::vec3 position{};
    std::vector<std::size_t> lights; // indices into Level::lights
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
};

struct EntryPoint {
    std::string id;
    std::string name;
    glm::vec3 position{}; // on the floor
    float facingDegrees = 0.0f;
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
};

// A safe place where progress is kept (GDD section 13).
struct Checkpoint {
    std::string id;
    glm::vec3 position{}; // on the floor
};

// The parts of a mission file that are used so far (docs/DATA_FORMATS.md section 7).
struct Level {
    std::string id;
    std::string name;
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
    std::vector<EntryPoint> entryPoints; // at least one
};

// Throws core::ConfigError for data that cannot be used. Appends warnings for anything
// ignored or clamped. fileName is only used in messages.
Level parseLevel(const nlohmann::json& json, const std::string& fileName,
                 std::vector<std::string>& warnings);

} // namespace ns::world
