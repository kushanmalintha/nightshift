#include "ai/guard_system.h"
#include "ai/senses.h"
#include "core/angles.h"
#include "core/json_reader.h"
#include "game/noise.h"
#include "game/player.h"
#include "world/visibility.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;

namespace {

constexpr float tick = 1.0f / 60.0f;

nlohmann::json shippedJson(const char* file) {
    return core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / file);
}

ai::GuardSettings shippedGuards() {
    std::vector<std::string> warnings;
    return ai::parseGuardSettings(shippedJson("guards.json"), "guards.json", warnings);
}

game::NoiseSettings shippedNoise() {
    std::vector<std::string> warnings;
    return game::parseNoiseSettings(shippedJson("noise.json"), "noise.json", warnings);
}

game::PlayerConfig shippedPlayer() {
    std::vector<std::string> warnings;
    return game::parsePlayerConfig(shippedJson("player.json"), "player.json", warnings);
}

// An open concrete floor with one guard standing at the origin, facing +Z.
world::Level openLevel() {
    world::Level level;
    level.id = "senses";
    level.ambientLight = 0.05f;
    level.boxes = {{"floor", {0, -0.15f, 0}, {60, 0.3f, 60}, world::Material::Concrete}};
    level.guards = {{"g1", "patrol", {0, 0, 0}, {{{0, 0, 0}, 1000.0f, 0.0f}},
                     world::RouteLoop::Loop}};
    return level;
}

void addLamp(world::Level& level, const glm::vec3& over) {
    world::Light lamp;
    lamp.id = "lamp";
    lamp.position = over + glm::vec3(0, 2.8f, 0);
    lamp.intensity = 8.0f;
    lamp.range = 5.0f;
    level.lights.push_back(lamp);
}

void addDoor(world::Level& level, float z, bool locked = false) {
    level.doors.push_back({"door", {0, 1.1f, z}, {1.4f, 2.2f, 0.15f}, locked});
}

// A point this far from the origin, degrees clockwise of +Z.
glm::vec3 around(float metres, float degrees) {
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
        std::vector<world::Capsule> bodies{capsule, guard().capsule()};
        world.update(tick, bodies);
        const ai::SightTarget target{feet, height(), moving, visibility(),
                                     player.visibility.sampleHeights};
        guards.update(world, capsule, player.gravity, tick, {&target, noises, noise.sound});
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

} // namespace

TEST_CASE("scenario: crouched in deep shadow 4 m from a guard is not detected") {
    Scene scene(openLevel());
    scene.feet = around(4.0f, 40.0f); // in view, outside the flashlight beam
    scene.crouched = true;
    REQUIRE(scene.visibility() < 10.0f);
    CHECK(scene.secondsToDetect(30.0f) < 0.0f);
    CHECK(scene.guard().awareness() == 0.0f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Waiting);
}

TEST_CASE("scenario: standing in full light 5 m from a guard is detected in about 0.8 s") {
    world::Level level = openLevel();
    addLamp(level, {0, 0, 5});
    Scene scene(level);
    scene.feet = {0, 0, 5};
    REQUIRE(scene.visibility() == doctest::Approx(100.0f));
    const float seconds = scene.secondsToDetect(5.0f);
    CHECK(seconds == doctest::Approx(0.8f).epsilon(0.05));
}

TEST_CASE("the flashlight shows the player up in the dark") {
    Scene scene(openLevel());
    scene.feet = {0, 0, 4};
    scene.crouched = true;
    CHECK(scene.visibility() > 34.0f);
    CHECK(scene.secondsToDetect(5.0f) > 0.0f);
}

TEST_CASE("sight depends on range, direction, cover, light, distance and movement") {
    world::Level level = openLevel();
    level.boxes.push_back({"wall", {10, 1.5f, 0}, {0.3f, 3, 6}, world::Material::Concrete});
    const world::World world(level, 0.5f);
    const ai::VisionSettings vision = shippedGuards().types.at("patrol").vision;
    const std::vector<float> heights{0.1f, 0.55f, 0.9f};
    const auto look = [&](const glm::vec3& at, float visibility = 100.0f, bool moving = false,
                          float yaw = 0.0f) {
        return ai::sightOf(world, vision, {0, 0, 0}, yaw,
                           {at, 1.8f, moving, visibility, heights});
    };

    CHECK(look(around(5, 0)).rate == doctest::Approx(1.0f / 0.8f));
    CHECK(look(around(10, 0)).rate == doctest::Approx(0.5f / 0.8f));
    CHECK(look(around(5, 0), 55.0f).rate == doctest::Approx(0.5f / 0.8f)); // half way up from 10
    CHECK(look(around(5, 0), 10.0f).rate == 0.0f);
    CHECK(look(around(5, 0), 100.0f, true).rate == doctest::Approx(1.3f / 0.8f));

    CHECK(look(around(5, 49)).rate > 0.0f);
    CHECK(look(around(5, -49)).rate > 0.0f);
    CHECK(look(around(5, 51)).rate == 0.0f);
    CHECK(look(around(5, 180)).rate == 0.0f);
    CHECK(look(around(17.9f, 0)).rate > 0.0f);
    CHECK(look(around(18.1f, 0)).rate == 0.0f);
    CHECK(look({12, 0, 0}, 100.0f, false, 270.0f).rate == 0.0f); // behind the wall
    CHECK(look({9, 0, 0}, 100.0f, false, 270.0f).rate > 0.0f);
}

TEST_CASE("close awareness needs no light, but does not reach behind") {
    const world::World world(openLevel(), 0.5f);
    const ai::VisionSettings vision = shippedGuards().types.at("patrol").vision;
    const std::vector<float> heights{0.1f, 0.55f, 0.9f};
    const auto dark = [&](const glm::vec3& at) {
        return ai::sightOf(world, vision, {0, 0, 0}, 0.0f, {at, 1.15f, false, 0.0f, heights});
    };
    CHECK(dark(around(2.9f, 0)).rate > 0.0f);
    CHECK(dark(around(2.9f, 0)).close);
    CHECK(dark(around(2.9f, 95)).rate > 0.0f); // beside: wider than the view
    CHECK(dark(around(3.1f, 0)).rate == 0.0f);
    CHECK(dark(around(1.0f, 180)).rate == 0.0f); // so a takedown from behind stays possible
}

TEST_CASE("awareness fades once the player is gone, and the guard goes back to waiting") {
    world::Level level = openLevel();
    addLamp(level, {0, 0, 5});
    Scene scene(level);
    scene.feet = {0, 0, 5};
    scene.run(0.4f);
    CHECK(scene.guard().awareness() == doctest::Approx(0.5f).epsilon(0.05));
    CHECK(scene.guard().activity() == ai::GuardActivity::Looking);

    scene.feet = {100, 0, 100};
    scene.run(1.0f);
    CHECK(scene.guard().awareness() == doctest::Approx(0.25f).epsilon(0.1));
    CHECK(scene.guard().activity() == ai::GuardActivity::Looking);
    scene.run(3.5f); // 4 s of looking
    CHECK(scene.guard().awareness() == 0.0f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Waiting);
    CHECK_FALSE(scene.guard().attention());
}

TEST_CASE("a walking guard stops to look at what it sees") {
    world::Level level = openLevel();
    level.guards[0].route = {{{0, 0, 0}, 0.0f, std::nullopt}, {{0, 0, 10}, 1.0f, std::nullopt}};
    addLamp(level, {0, 0, 8});
    Scene scene(level);
    scene.feet = {0, 0, 8};
    scene.run(1.0f);
    const glm::vec3 stoppedAt = scene.guard().capsule().feet;
    CHECK(stoppedAt.z < 1.0f);
    scene.run(2.0f);
    CHECK(scene.guard().capsule().feet == stoppedAt);
}

TEST_CASE("scenario: running 18 m from a guard is heard, but not through a closed door") {
    const game::NoiseSettings noise = shippedNoise();
    const float run = noise.run; // on concrete

    Scene open(openLevel());
    open.makeNoise({0, 0, -18}, run, world::NoiseSource::Run);
    open.step();
    CHECK(open.guard().activity() == ai::GuardActivity::Looking);

    Scene far(openLevel());
    far.makeNoise({0, 0, -18.1f}, run, world::NoiseSource::Run);
    far.step();
    CHECK(far.guard().activity() == ai::GuardActivity::Waiting);

    world::Level level = openLevel();
    addDoor(level, -7.0f);
    Scene shut(level);
    shut.makeNoise({0, 0, -15}, run, world::NoiseSource::Run);
    shut.step();
    CHECK(shut.guard().activity() == ai::GuardActivity::Waiting);
}

TEST_CASE("doors and walls cut how far a sound carries") {
    const game::NoiseSettings noise = shippedNoise();
    const glm::vec3 source{0, 0, 10};
    const glm::vec3 listener{0, 0, 0};
    const auto share = [&](const world::World& world) {
        return ai::soundShare(world, noise.sound, source, listener, 1.65f);
    };

    CHECK(share(world::World(openLevel(), 0.5f)) == doctest::Approx(1.0f));

    world::Level door = openLevel();
    addDoor(door, 5.0f);
    world::World shut(door, 0.5f);
    CHECK(share(shut) == doctest::Approx(0.4f));
    shut.useDoor(0);
    for (int i = 0; i < 60; ++i) {
        shut.update(tick, world::Capsule{{100, 0, 100}, 0.3f, 1.8f});
    }
    CHECK(share(shut) == doctest::Approx(1.0f));

    world::Level wall = openLevel();
    wall.boxes.push_back({"w", {0, 1.5f, 5}, {10, 3, 0.3f}, world::Material::Concrete});
    CHECK(share(world::World(wall, 0.5f)) == doctest::Approx(std::pow(0.05f, 0.3f)));
    wall.boxes.push_back({"w2", {0, 1.5f, 7}, {10, 3, 0.3f}, world::Material::Concrete});
    CHECK(share(world::World(wall, 0.5f)) == doctest::Approx(std::pow(0.05f, 0.6f)));

    world::Level low = openLevel();
    low.boxes.push_back({"crate", {0, 0.6f, 5}, {1.2f, 1.2f, 1.2f}, world::Material::Metal});
    CHECK(share(world::World(low, 0.5f)) == doctest::Approx(1.0f)); // goes over it
}

TEST_CASE("footsteps turn a guard round without moving it") {
    Scene scene(openLevel());
    scene.makeNoise({0, 0, -6}, 8.0f, world::NoiseSource::Walk);
    scene.run(2.0f);
    CHECK(glm::length(scene.guard().capsule().feet) < 0.01f);
    CHECK(std::abs(core::yawDifference(scene.guard().pose().yawDegrees, 180.0f)) < 1.0f);
    scene.run(4.0f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Waiting);
    CHECK(std::abs(core::yawDifference(scene.guard().pose().yawDegrees, 0.0f)) < 1.0f);
}

TEST_CASE("scenario: a coin 10 m away draws the guard, which then returns to its route") {
    Scene scene(openLevel());
    const glm::vec3 coin{6, 0, -8};
    scene.makeNoise(coin, shippedNoise().coin, world::NoiseSource::Coin);
    scene.step();
    CHECK(scene.guard().activity() == ai::GuardActivity::Investigating);

    scene.run(5.0f);
    CHECK(glm::length(scene.guard().capsule().feet - coin) < 0.3f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Looking);

    scene.run(10.0f);
    CHECK(glm::length(scene.guard().capsule().feet) < 0.3f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Waiting);
}

TEST_CASE("a guard opens a door to get to a coin, and looks from where it is at a locked one") {
    for (const bool locked : {false, true}) {
        world::Level level = openLevel();
        level.boxes.push_back(
            {"left", {-15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, world::Material::Concrete});
        level.boxes.push_back(
            {"right", {15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, world::Material::Concrete});
        addDoor(level, 3.0f, locked);
        Scene scene(level);
        scene.makeNoise({0, 0, 5}, 100.0f, world::NoiseSource::Coin); // loud enough either way
        bool arrived = false;
        for (int i = 0; i < 600; ++i) {
            scene.step();
            arrived = arrived || glm::length(scene.guard().capsule().feet -
                                             glm::vec3(0, 0, 5)) < 0.3f;
        }
        CHECK(arrived == !locked);
        if (locked) {
            CHECK(scene.guard().capsule().feet.z < 3.0f);
            CHECK(scene.guard().activity() == ai::GuardActivity::Waiting); // gave up
        }
    }
}

TEST_CASE("sight outweighs a coin") {
    world::Level level = openLevel();
    addLamp(level, {0, 0, 5});
    Scene scene(level);
    scene.makeNoise({0, 0, -8}, 12.0f, world::NoiseSource::Coin);
    scene.feet = {0, 0, 5};
    scene.step();
    scene.run(1.0f);
    CHECK(scene.guard().awareness() == 1.0f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Looking);
    CHECK(glm::length(scene.guard().capsule().feet) < 0.1f);
}
