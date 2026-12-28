#include "ai/guard_system.h"
#include "core/angles.h"
#include "core/json_reader.h"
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
constexpr float gravity = 9.81f;
const world::Capsule farAway{{100, 0, 100}, 0.3f, 1.8f};

std::filesystem::path dataFile(const char* name) {
    return std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / name;
}

ai::GuardSettings shippedSettings() {
    std::vector<std::string> warnings;
    return ai::parseGuardSettings(core::loadJsonFile(dataFile("guards.json")), "guards.json",
                                  warnings);
}

world::Waypoint at(float x, float z, float wait = 0.0f) {
    return {{x, 0, z}, wait, std::nullopt};
}

world::Level floorLevel(std::vector<world::Waypoint> route,
                        world::RouteLoop loop = world::RouteLoop::Loop) {
    world::Level level;
    level.id = "test";
    level.boxes = {{"floor", {0, -0.15f, 0}, {20, 0.3f, 20}, world::Material::Concrete}};
    level.guards = {{"g1", "patrol", route.front().position, std::move(route), loop}};
    return level;
}

// A wall along X at z = 0 with a doorway at x = 0, and a guard walking through it.
world::Level doorLevel(bool locked) {
    world::Level level = floorLevel({at(0, 3, 0.5f), at(0, -3, 0.5f)});
    level.boxes.push_back({"left", {-5.35f, 1.5f, 0}, {9.3f, 3, 0.3f}, world::Material::Concrete});
    level.boxes.push_back({"right", {5.35f, 1.5f, 0}, {9.3f, 3, 0.3f}, world::Material::Concrete});
    level.doors = {{"door", {0, 1.1f, 0}, {1.4f, 2.2f, 0.15f}, locked}};
    return level;
}

struct Simulation {
    std::ostringstream logged;
    core::Logger log{&logged};
    world::World world;
    ai::GuardSystem guards;
    world::Capsule player = farAway;

    explicit Simulation(const world::Level& level)
        : world(level, 0.5f), guards(level, shippedSettings(), world, log) {}

    void step() {
        std::vector<world::Capsule> bodies{player};
        for (const ai::Guard& guard : guards.guards()) {
            bodies.push_back(guard.capsule());
        }
        world.update(tick, bodies);
        guards.update(world, player, gravity, tick);
        world.setFlashlights(guards.flashlights());
    }

    const ai::Guard& guard() const { return guards.guards().front(); }
    glm::vec3 feet() const { return guard().capsule().feet; }

    // Steps until the guard starts waiting at the given route point. False if it never does.
    bool runUntilWaiting(std::size_t point, float seconds = 30.0f) {
        for (int i = 0; i < static_cast<int>(seconds / tick); ++i) {
            step();
            if (guard().activity() == ai::GuardActivity::Waiting && guard().routeIndex() == point) {
                return true;
            }
        }
        return false;
    }
};

float flatDistance(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(a.x - b.x, a.z - b.z);
}

} // namespace

TEST_CASE("the shipped data/guards.json loads without warnings") {
    std::vector<std::string> warnings;
    const auto settings = ai::parseGuardSettings(core::loadJsonFile(dataFile("guards.json")),
                                                 "guards.json", warnings);
    CHECK(warnings.empty());
    CHECK(settings.types.contains("patrol"));
    CHECK(settings.types.at("patrol").walkSpeed == doctest::Approx(2.5f));
}

TEST_CASE("guard settings reject a flashlight outside the body and an unknown version") {
    std::vector<std::string> warnings;
    auto json = core::loadJsonFile(dataFile("guards.json"));
    json["types"]["patrol"]["flashlight"]["offset"]["forward"] = 0.5;
    CHECK_THROWS_AS(ai::parseGuardSettings(json, "guards.json", warnings), core::ConfigError);

    json = core::loadJsonFile(dataFile("guards.json"));
    json["version"] = 10;
    CHECK_THROWS_AS(ai::parseGuardSettings(json, "guards.json", warnings), core::ConfigError);
}

TEST_CASE("a guard of an unknown type is an error") {
    world::Level level = floorLevel({at(0, 0)});
    level.guards[0].type = "ninja";
    CHECK_THROWS_AS(Simulation{level}, core::ConfigError);
}

TEST_CASE("a guard walks its route at walking speed, waits and loops") {
    Simulation sim(floorLevel({at(0, 0), at(5, 0, 1.0f), at(5, 5)}));

    int ticks = 0;
    while (sim.guard().activity() != ai::GuardActivity::Waiting || sim.guard().routeIndex() != 1) {
        sim.step();
        REQUIRE(++ticks < 600);
    }
    // 5 m at 2.5 m/s, plus turning to face the way.
    CHECK(ticks * tick > 1.9f);
    CHECK(ticks * tick < 2.6f);
    CHECK(flatDistance(sim.feet(), {5, 0, 0}) < 0.1f);

    const glm::vec3 waitingAt = sim.feet();
    for (int i = 0; i < 50; ++i) {
        sim.step();
    }
    CHECK(sim.feet() == waitingAt);
    CHECK(sim.guard().pose().walkAmount == 0.0f);

    CHECK(sim.runUntilWaiting(2));
    CHECK(flatDistance(sim.feet(), {5, 0, 5}) < 0.1f);
    CHECK(sim.runUntilWaiting(0));
    CHECK(flatDistance(sim.feet(), {0, 0, 0}) < 0.1f);
    CHECK(sim.runUntilWaiting(1));
}

TEST_CASE("a waiting guard turns to the look direction") {
    auto route = std::vector{at(0, 0), at(3, 0, 3.0f)};
    route[1].lookDegrees = 180.0f;
    Simulation sim(floorLevel(route));
    REQUIRE(sim.runUntilWaiting(1));
    for (int i = 0; i < 90; ++i) {
        sim.step();
    }
    CHECK(std::abs(core::yawDifference(sim.guard().pose().yawDegrees, 180.0f)) < 0.5f);
}

TEST_CASE("pingpong turns round at the ends and once stops") {
    Simulation back(floorLevel({at(0, 0), at(3, 0, 0.1f), at(3, 3)}, world::RouteLoop::PingPong));
    CHECK(back.runUntilWaiting(1));
    CHECK(back.runUntilWaiting(2));
    CHECK(back.runUntilWaiting(1));
    CHECK(back.runUntilWaiting(0));

    Simulation once(floorLevel({at(0, 0), at(3, 0)}, world::RouteLoop::Once));
    for (int i = 0; i < 600; ++i) {
        once.step();
    }
    CHECK(once.guard().activity() == ai::GuardActivity::Done);
    CHECK(flatDistance(once.feet(), {3, 0, 0}) < 0.1f);
}

TEST_CASE("a guard walks round obstacles without touching into them") {
    world::Level level = floorLevel({at(-4, 0, 0.2f), at(4, 0, 0.2f)});
    level.boxes.push_back({"block", {0, 1.5f, 0}, {1, 3, 6}, world::Material::Concrete});
    Simulation sim(level);

    bool inside = false;
    float farthest = 0.0f;
    for (int i = 0; i < 600; ++i) {
        sim.step();
        inside = inside || world::overlapsAny(sim.guard().capsule(), sim.world.staticSolids());
        farthest = std::max(farthest, std::abs(sim.feet().z));
    }
    CHECK_FALSE(inside);
    CHECK(farthest > 3.0f);
    CHECK(sim.runUntilWaiting(1));
}

TEST_CASE("a guard opens a door on its way and closes it behind") {
    Simulation sim(doorLevel(false));
    bool opened = false;
    bool inside = false;
    for (int i = 0; i < 600 && sim.feet().z > -2.9f; ++i) {
        sim.step();
        opened = opened || sim.world.doorState(0) == world::DoorState::Open;
        inside = inside || world::overlapsAny(sim.guard().capsule(), sim.world.solids());
    }
    CHECK(opened);
    CHECK_FALSE(inside);
    CHECK(sim.feet().z < -2.9f);
    CHECK(sim.world.doorState(0) == world::DoorState::Closed);
    CHECK(sim.runUntilWaiting(0)); // and back through it
}

TEST_CASE("a locked door is not passed, and the guard says so") {
    Simulation sim(doorLevel(true));
    for (int i = 0; i < 900; ++i) {
        sim.step();
        CHECK(sim.feet().z > 0.0f);
    }
    CHECK(sim.world.doorState(0) == world::DoorState::Closed);
    const std::string logged = sim.logged.str();
    const auto first = logged.find("no way to route point 1");
    CHECK(first != std::string::npos);
    CHECK(logged.find("no way to route point 1", first + 1) == std::string::npos); // said once
}

TEST_CASE("a player in the way stops the guard, which goes on when the way is free") {
    Simulation sim(floorLevel({at(-4, 0), at(4, 0, 1.0f)}));
    // A wall on each side leaves no way round.
    Simulation narrow([] {
        world::Level level = floorLevel({at(-4, 0), at(4, 0, 1.0f)});
        level.boxes.push_back({"n", {0, 1.5f, -0.75f}, {20, 3, 0.3f}, world::Material::Concrete});
        level.boxes.push_back({"s", {0, 1.5f, 0.75f}, {20, 3, 0.3f}, world::Material::Concrete});
        return level;
    }());
    narrow.player = {{0, 0, 0}, 0.3f, 1.8f};
    for (int i = 0; i < 600; ++i) {
        narrow.step();
        CHECK_FALSE(world::overlaps(narrow.player,
                                    world::Aabb::fromCenter(narrow.feet() + glm::vec3(0, 0.9f, 0),
                                                            {0.1f, 1.8f, 0.1f})));
    }
    CHECK(narrow.feet().x < -0.5f);

    narrow.player = farAway;
    CHECK(narrow.runUntilWaiting(1));
}

TEST_CASE("two runs are the same, tick for tick") {
    Simulation first(doorLevel(false));
    Simulation second(doorLevel(false));
    for (int i = 0; i < 1200; ++i) {
        first.step();
        second.step();
        REQUIRE(first.feet() == second.feet());
        REQUIRE(first.guard().pose().yawDegrees == second.guard().pose().yawDegrees);
    }
}

TEST_CASE("the shipped greybox guard goes round its route for five minutes without drift") {
    std::vector<std::string> warnings;
    const auto level = world::parseLevel(core::loadJsonFile(dataFile("missions/greybox.json")),
                                         "greybox.json", warnings);
    REQUIRE(level.guards.size() == 1);
    Simulation sim(level);

    const auto& route = level.guards[0].route;
    std::vector<int> visits(route.size(), 0);
    bool wasWaiting = false;
    float worst = 0.0f;
    for (int i = 0; i < 5 * 60 * 60; ++i) {
        sim.step();
        const bool waiting = sim.guard().activity() == ai::GuardActivity::Waiting;
        if (waiting && !wasWaiting) {
            const std::size_t point = sim.guard().routeIndex();
            ++visits[point];
            worst = std::max(worst, flatDistance(sim.feet(), route[point].position));
        }
        wasWaiting = waiting;
    }
    CHECK(worst < 0.5f);
    for (const int count : visits) {
        CHECK(count >= 5);
    }
    CHECK(sim.logged.str().empty());
}

TEST_CASE("the flashlight is held inside the body and points where the guard faces") {
    const auto type = shippedSettings().types.at("patrol");
    for (const float yaw : {0.0f, 90.0f, 215.0f}) {
        const world::Light light = ai::flashlightAt(type.flashlight, "t", {2, 1, 3}, yaw);
        CHECK(flatDistance(light.position, {2, 1, 3}) <= type.radius);
        CHECK(light.position.y == doctest::Approx(1.0f + type.flashlight.up));
        CHECK(glm::length(light.direction) == doctest::Approx(1.0f));
        CHECK(light.direction.y < 0.0f);
        CHECK(glm::dot(light.direction, core::heading(yaw)) > 0.9f);
    }
}

TEST_CASE("standing in a flashlight beam shows the player up") {
    // The guard stays put at the origin facing +Z.
    auto route = std::vector{at(0, 0, 100.0f)};
    route[0].lookDegrees = 0.0f;
    world::Level level = floorLevel(route);
    level.ambientLight = 0.05f;
    Simulation sim(level);
    sim.step();

    const world::VisibilitySettings settings{0.8f, {0.1f, 0.55f, 0.9f}, 0.6f, 0.8f};
    const auto seen = [&](const glm::vec3& feet) {
        return world::visibility(sim.world, {feet, 1.8f, false, true}, settings);
    };
    CHECK(seen({0, 0, 3}) > 67.0f);
    CHECK(seen({0, 0, -3}) < 10.0f); // behind
    CHECK(seen({4, 0, 1}) < 10.0f);  // beside
}
