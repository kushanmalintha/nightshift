#pragma once

// The game's loop without a window, for scenario tests of guards.

#include "ai/guard_system.h"
#include "core/angles.h"
#include "core/json_reader.h"
#include "game/gadget_config.h"
#include "game/noise.h"
#include "game/player.h"
#include "world/visibility.h"

#include <cmath>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace ns::test {

inline constexpr float tick = 1.0f / 60.0f;

inline nlohmann::json shippedJson(const char* file) {
    return core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / file);
}

inline ai::GuardSettings shippedGuards() {
    std::vector<std::string> warnings;
    return ai::parseGuardSettings(shippedJson("guards.json"), "guards.json", warnings);
}

inline game::NoiseSettings shippedNoise() {
    std::vector<std::string> warnings;
    return game::parseNoiseSettings(shippedJson("noise.json"), "noise.json", warnings);
}

inline game::PlayerConfig shippedPlayer() {
    std::vector<std::string> warnings;
    return game::parsePlayerConfig(shippedJson("player.json"), "player.json", warnings);
}

inline game::GadgetSettings shippedGadgets() {
    std::vector<std::string> warnings;
    return game::parseGadgetSettings(shippedJson("gadgets.json"), "gadgets.json", warnings);
}

// An open concrete floor with one guard standing at the origin, facing +Z.
inline world::Level openLevel() {
    world::Level level;
    level.id = "senses";
    level.ambientLight = 0.05f;
    level.boxes = {{"floor", {0, -0.15f, 0}, {60, 0.3f, 60}, world::Material::Concrete}};
    level.guards = {{"g1", "patrol", {0, 0, 0}, {{{0, 0, 0}, 1000.0f, 0.0f}},
                     world::RouteLoop::Loop}};
    return level;
}

inline void addLamp(world::Level& level, const glm::vec3& over) {
    world::Light lamp;
    lamp.id = "lamp";
    lamp.position = over + glm::vec3(0, 2.8f, 0);
    lamp.intensity = 8.0f;
    lamp.range = 5.0f;
    level.lights.push_back(lamp);
}

inline void addDoor(world::Level& level, float z, bool locked = false) {
    level.doors.push_back({"door", {0, 1.1f, z}, {1.4f, 2.2f, 0.15f}, locked});
}

// A point this far from the origin, degrees clockwise of +Z.
inline glm::vec3 around(float metres, float degrees) {
    return core::heading(degrees) * metres;
}

// The game's loop without a window: the player stands somewhere and the guard reacts.
struct Scene {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::PlayerConfig player = shippedPlayer();
    game::NoiseSettings noise = shippedNoise();
    world::World world;
    ai::GuardSystem guards;

    glm::vec3 feet{100, 0, 100};
    bool crouched = false;
    bool moving = false;
    std::vector<world::NoiseEvent> noises; // used up by the next step
    float damage = 0.0f;                   // done to the player so far
    int barks = 0;                         // ticks a dog barked

    explicit Scene(const world::Level& level)
        : world(level, 0.5f), guards(level, shippedGuards(), world, log) {
        world.setFlashlights(guards.flashlights());
        world.setBodies(guards.shadowBoxes());
    }

    float height() const { return crouched ? player.heightCrouched : player.heightStanding; }
    float visibility() const {
        return world::visibility(world, {feet, height(), crouched, moving}, player.visibility);
    }
    const ai::Guard& guard() const { return guards.guards().front(); }

    void step() {
        const world::Capsule capsule{feet, player.capsuleRadius, height()};
        std::vector<world::Capsule> bodies{capsule};
        for (const ai::Guard& each : guards.guards()) {
            bodies.push_back(each.capsule());
        }
        world.update(tick, bodies);
        const ai::SightTarget target{feet, height(), moving, visibility(),
                                     player.visibility.sampleHeights};
        const ai::GuardReport report =
            guards.update(world, capsule, player.gravity, tick, {&target, noises, noise.sound});
        damage += report.damage;
        barks += static_cast<int>(report.barks.size());
        world.setFlashlights(guards.flashlights());
        world.setBodies(guards.shadowBoxes());
        noises.clear();
    }

    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / tick)); ++i) {
            step();
        }
    }

    // Seconds until the player is detected, or a negative number if it never happens.
    float secondsToDetect(float most) {
        for (int i = 1; i <= static_cast<int>(most / tick); ++i) {
            step();
            if (guard().awareness() >= 1.0f) {
                return static_cast<float>(i) * tick;
            }
        }
        return -1.0f;
    }

    void makeNoise(const glm::vec3& at, float radius, world::NoiseSource source) {
        noises.push_back({at, radius, source});
    }
};

} // namespace ns::test
