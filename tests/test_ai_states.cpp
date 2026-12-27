// What guards do in each alert state.
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

float flat(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(a.x - b.x, a.z - b.z);
}

// Steps for this long, noting each state the first guard enters.
std::vector<ai::AlertState> statesOver(Scene& scene, float seconds,
                                       std::vector<ai::AlertState> seen = {}) {
    if (seen.empty()) {
        seen.push_back(scene.guard().state());
    }
    for (int i = 0; i < static_cast<int>(seconds / tick); ++i) {
        scene.step();
        if (scene.guard().state() != seen.back()) {
            seen.push_back(scene.guard().state());
        }
    }
    return seen;
}

// A lamp the player stands under, seen by the guard at the origin.
world::Level litAt(float z) {
    world::Level level = openLevel();
    addLamp(level, {0, 0, z});
    return level;
}

void addGuard(world::Level& level, const char* id, const glm::vec3& at, float lookDegrees) {
    level.guards.push_back(
        {id, "patrol", at, {{at, 1000.0f, lookDegrees}}, world::RouteLoop::Loop});
}

} // namespace

TEST_CASE("scenario: calm, suspicious, searching, returning and calm again") {
    using ai::AlertState;
    Scene scene(openLevel());
    const glm::vec3 steps{0, 0, -7}; // behind the guard

    std::vector<AlertState> seen{scene.guard().state()};
    for (int i = 0; i < 120; ++i) { // two seconds of footsteps
        scene.makeNoise(steps, 8.0f, world::NoiseSource::Walk);
        scene.step();
        if (scene.guard().state() != seen.back()) {
            seen.push_back(scene.guard().state());
        }
    }
    CHECK(scene.guard().state() == AlertState::Searching);

    float closest = 100.0f;
    for (int i = 0; i < static_cast<int>(12.0f / tick); ++i) {
        scene.step();
        closest = std::min(closest, flat(scene.guard().capsule().feet, steps));
    }
    CHECK(closest < 0.3f); // it went to look where the noise was

    seen = statesOver(scene, 40.0f, seen);
    CHECK(seen == std::vector<AlertState>{AlertState::Calm, AlertState::Suspicious,
                                          AlertState::Searching, AlertState::Returning,
                                          AlertState::Calm});
    CHECK(flat(scene.guard().capsule().feet, {0, 0, 0}) < 0.3f);
    CHECK(scene.guard().activity() == ai::GuardActivity::Waiting);
    CHECK_FALSE(scene.guard().attention());
}

TEST_CASE("scenario: a guard that loses the player searches, returns and calms down") {
    using ai::AlertState;
    Scene scene(litAt(6));
    scene.feet = {0, 0, 6};
    scene.run(1.5f);
    REQUIRE(scene.guard().state() == AlertState::Alert);
    scene.feet = {100, 0, 100};

    scene.run(29.0f);
    CHECK(scene.guard().state() == AlertState::Alert);
    scene.run(2.0f);
    CHECK(scene.guard().state() == AlertState::Searching);
    const auto seen = statesOver(scene, 45.0f);
    CHECK(seen == std::vector<AlertState>{AlertState::Searching, AlertState::Returning,
                                          AlertState::Calm});
    CHECK(flat(scene.guard().capsule().feet, {0, 0, 0}) < 0.3f);
}

TEST_CASE("an alerted guard runs the player down and strikes") {
    Scene scene(litAt(8));
    scene.feet = {0, 0, 8};
    int blows = 0;
    float previous = 0.0f;
    std::vector<float> times;
    for (int i = 0; i < 360; ++i) {
        scene.step();
        if (scene.damage > previous) {
            CHECK(scene.damage - previous == doctest::Approx(25.0f));
            times.push_back(static_cast<float>(i) * tick);
            previous = scene.damage;
            ++blows;
        }
    }
    CHECK(scene.guard().state() == ai::AlertState::Alert);
    CHECK(scene.guard().activity() == ai::GuardActivity::Attacking);
    const float apart = flat(scene.guard().capsule().feet, scene.feet);
    CHECK(apart >= 0.55f); // not into the player
    CHECK(apart <= 1.3f);
    REQUIRE(blows >= 3);
    CHECK(times[1] - times[0] == doctest::Approx(1.2f).epsilon(0.05));
}

TEST_CASE("a chase is faster than a patrol") {
    Scene scene(litAt(16));
    scene.feet = {0, 0, 16};
    for (int i = 0; i < 600 && scene.guard().state() != ai::AlertState::Alert; ++i) {
        scene.step();
    }
    REQUIRE(scene.guard().state() == ai::AlertState::Alert);
    const glm::vec3 from = scene.guard().capsule().feet;
    scene.run(1.0f);
    CHECK(flat(scene.guard().capsule().feet, from) == doctest::Approx(4.5f).epsilon(0.05));
}

TEST_CASE("an alerted guard calls the guards near it, and no further") {
    world::Level level = litAt(6);
    addGuard(level, "near", {10, 0, 0}, 180.0f); // facing away
    addGuard(level, "far", {-25, 0, 0}, 180.0f);
    Scene scene(level);
    scene.feet = {0, 0, 6};
    scene.run(1.5f);
    REQUIRE(scene.guard().state() == ai::AlertState::Alert);

    const ai::Guard& near = scene.guards.guards()[1];
    const ai::Guard& far = scene.guards.guards()[2];
    CHECK(near.state() == ai::AlertState::Searching);
    CHECK(far.state() == ai::AlertState::Calm);
    REQUIRE(near.attention());
    CHECK(flat(*near.attention(), scene.feet) < 0.5f);
    const float before = flat(near.capsule().feet, scene.feet);
    scene.run(1.0f);
    CHECK(flat(near.capsule().feet, scene.feet) < before - 1.0f);
}

TEST_CASE("a searching guard looks round near the last known place, the same way every time") {
    const auto walk = [] {
        Scene scene(openLevel());
        scene.makeNoise({0, 0, -7}, 8.0f, world::NoiseSource::Walk);
        for (int i = 0; i < 120; ++i) {
            scene.makeNoise({0, 0, -7}, 8.0f, world::NoiseSource::Walk);
            scene.step();
        }
        std::vector<glm::vec3> places;
        while (scene.guard().state() == ai::AlertState::Searching) {
            scene.step();
            places.push_back(scene.guard().capsule().feet);
            REQUIRE(places.size() < 3600);
        }
        return places;
    };
    const std::vector<glm::vec3> places = walk();
    float farthest = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
    for (std::size_t i = places.size() / 3; i < places.size(); ++i) {
        farthest = std::max(farthest, flat(places[i], {0, 0, -7}));
        left = std::min(left, places[i].x);
        right = std::max(right, places[i].x);
    }
    CHECK(farthest > 1.0f); // it does not stand on the spot
    CHECK(farthest < 6.0f); // nor wander off
    CHECK(right - left > 1.0f);
    CHECK(walk() == places);
}

TEST_CASE("a searching guard that sees the player again is alerted") {
    Scene scene(litAt(6));
    scene.makeNoise({0, 0, 6}, 8.0f, world::NoiseSource::Walk);
    for (int i = 0; i < 100; ++i) {
        scene.makeNoise({0, 0, 6}, 8.0f, world::NoiseSource::Walk);
        scene.step();
    }
    REQUIRE(scene.guard().state() == ai::AlertState::Searching);
    scene.feet = {0, 0, 6};
    scene.run(1.5f);
    CHECK(scene.guard().state() == ai::AlertState::Alert);
}

TEST_CASE("a coin does not fool an alerted guard") {
    Scene scene(litAt(6));
    scene.feet = {0, 0, 6};
    scene.run(1.5f);
    REQUIRE(scene.guard().state() == ai::AlertState::Alert);
    scene.makeNoise({5, 0, -5}, 100.0f, world::NoiseSource::Coin);
    scene.step();
    CHECK(flat(*scene.guard().attention(), scene.feet) < 0.01f);
}

TEST_CASE("a returning guard goes to the nearest point of its route") {
    world::Level level = openLevel();
    level.guards[0].route = {{{0, 0, 0}, 1000.0f, 0.0f}, {{0, 0, -12}, 1000.0f, 0.0f}};
    Scene scene(level);
    for (int i = 0; i < 120; ++i) {
        scene.makeNoise({0, 0, -7}, 8.0f, world::NoiseSource::Walk);
        scene.step();
    }
    REQUIRE(scene.guard().state() == ai::AlertState::Searching);
    for (int i = 0; i < 3600 && scene.guard().state() != ai::AlertState::Calm; ++i) {
        scene.step();
    }
    CHECK(scene.guard().routeIndex() == 1);
    CHECK(flat(scene.guard().capsule().feet, {0, 0, -12}) < 0.3f);
}

TEST_CASE("guards pass a door that the lockdown has sealed") {
    world::Level level = openLevel();
    level.boxes.push_back(
        {"left", {-15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, world::Material::Concrete});
    level.boxes.push_back(
        {"right", {15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, world::Material::Concrete});
    addDoor(level, 3.0f);
    Scene scene(level);
    scene.world.lockDown();
    CHECK(scene.world.useDoor(0) == world::DoorUse::Locked);
    scene.makeNoise({0, 0, 5}, 100.0f, world::NoiseSource::Coin);
    bool arrived = false;
    for (int i = 0; i < 600; ++i) {
        scene.step();
        arrived = arrived || flat(scene.guard().capsule().feet, {0, 0, 5}) < 0.3f;
    }
    CHECK(arrived);
}
