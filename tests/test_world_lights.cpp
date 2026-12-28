#include "world/world.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <vector>

using namespace ns::world;

namespace {

constexpr float tick = 1.0f / 60.0f;
const Capsule farAway{{50, 0, 50}, 0.3f, 1.8f};

// A wall at z = 0 with a switch on it for two of three lamps.
Level lampLevel(float flicker = 0.0f) {
    Level level;
    level.seed = 7;
    level.boxes = {{"wall", {0, 1.5f, -0.15f}, {6, 3, 0.3f}, Material::Concrete}};
    level.lights.resize(3);
    level.lights[1].flicker = flicker;
    level.switches = {{"switch", {0, 1.25f, 0}, {0, 1}}};
    return level;
}

std::vector<float> levelsOver(World& world, int ticks) {
    std::vector<float> levels;
    for (int i = 0; i < ticks; ++i) {
        world.update(tick, farAway);
        levels.push_back(world.lightLevels()[1]);
    }
    return levels;
}

} // namespace

TEST_CASE("a switch turns its own lamps off and on") {
    World world(lampLevel(), 0.5f);
    CHECK(world.switchOn(0));

    CHECK_FALSE(world.useSwitch(0));
    CHECK(world.lightLevels()[0] == 0.0f);
    CHECK(world.lightLevels()[1] == 0.0f);
    CHECK(world.lightLevels()[2] == 1.0f);
    CHECK_FALSE(world.lightOn(0));
    world.update(tick, farAway);
    CHECK(world.lightLevels()[0] == 0.0f);

    CHECK(world.useSwitch(0));
    CHECK(world.lightLevels()[0] == 1.0f);
}

TEST_CASE("a breaker turns each of its lamps over") {
    Level level = lampLevel();
    level.switches = {{"one", {0, 1.25f, 0}, {0, 1}, true},
                      {"two", {0.5f, 1.25f, 0}, {1, 2}, true}};
    World world(level, 0.5f);

    world.useSwitch(0);
    CHECK_FALSE(world.lightOn(0));
    CHECK_FALSE(world.lightOn(1));
    CHECK(world.lightOn(2));

    world.useSwitch(1); // the middle lamp comes back as the last one goes
    CHECK_FALSE(world.lightOn(0));
    CHECK(world.lightOn(1));
    CHECK_FALSE(world.lightOn(2));
    CHECK(world.lightLevels()[1] == 1.0f);
    CHECK(world.switchIsBreaker(0));
    CHECK(world.switchBox(0).size.y > world.switchBox(0).size.x);
}

TEST_CASE("a flickering lamp varies within its limit and repeats for the same seed") {
    World world(lampLevel(0.6f), 0.5f);
    World same(lampLevel(0.6f), 0.5f);
    const auto levels = levelsOver(world, 600);

    CHECK(levels == levelsOver(same, 600));
    const auto [low, high] = std::minmax_element(levels.begin(), levels.end());
    CHECK(*low >= 0.4f - 1e-5f);
    CHECK(*high <= 1.0f);
    CHECK(*high - *low > 0.3f);
    CHECK(world.lightLevels()[0] == 1.0f); // steady lamps stay steady

    world.useSwitch(0);
    CHECK(levelsOver(world, 30) == std::vector<float>(30, 0.0f));
}

TEST_CASE("a switch is in view only when close and looked at") {
    const World world(lampLevel(), 0.5f);
    const glm::vec3 eye{0, 1.25f, 1.5f};

    CHECK(world.switchInView(eye, {0, 0, -1}, 2.0f) == std::size_t{0});
    CHECK_FALSE(world.switchInView(eye, {0, 0, -1}, 1.0f).has_value());
    CHECK_FALSE(world.switchInView(eye, {0, 0, 1}, 2.0f).has_value());
    CHECK_FALSE(world.switchInView({1, 1.25f, 1.5f}, {0, 0, -1}, 2.0f).has_value());
}

TEST_CASE("a closed door hides the switch behind it") {
    Level level = lampLevel();
    level.doors = {{"door", {0, 1.1f, 0.5f}, {1.4f, 2.2f, 0.15f}, false}};
    World world(level, 0.5f);
    const glm::vec3 eye{0, 1.25f, 1.5f};

    CHECK_FALSE(world.switchInView(eye, {0, 0, -1}, 2.0f).has_value());

    world.useDoor(0);
    for (int i = 0; i < 40; ++i) {
        world.update(tick, farAway);
    }
    CHECK(world.switchInView(eye, {0, 0, -1}, 2.0f) == std::size_t{0});
}
