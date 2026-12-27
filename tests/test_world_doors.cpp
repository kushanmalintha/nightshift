#include "world/world.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

using namespace ns::world;

namespace {

constexpr float tick = 1.0f / 60.0f;

// A wall along X at z = 0 with a 1.4 m doorway around x = 0.
Level doorwayLevel(bool locked = false) {
    Level level;
    level.boxes = {
        {"floor", {0, -0.5f, 0}, {20, 1, 20}, Material::Concrete},
        {"left", {-2.7f, 1.5f, 0}, {4, 3, 0.3f}, Material::Concrete},
        {"right", {2.7f, 1.5f, 0}, {4, 3, 0.3f}, Material::Concrete},
    };
    level.doors = {{"door", {0, 1.1f, 0}, {1.4f, 2.2f, 0.15f}, locked}};
    return level;
}

const Capsule farAway{{8, 0, 8}, 0.3f, 1.8f};

void advance(World& world, float seconds, const Capsule& blocker = farAway) {
    for (int i = 0; i < static_cast<int>(seconds / tick + 0.5f); ++i) {
        world.update(tick, blocker);
    }
}

float walkThroughDoorway(const World& world) {
    Body body{{0, 0, 2}, 0.0f, true};
    for (int i = 0; i < 90; ++i) {
        moveBody(body, {0.3f, 1.8f, 0.3f}, {0.0f, -3.5f * tick}, 9.81f, tick, world.solids());
    }
    return body.feet.z;
}

} // namespace

TEST_CASE("a closed door blocks and an opened door lets through") {
    World world(doorwayLevel(), 0.5f);
    CHECK(walkThroughDoorway(world) == doctest::Approx(0.375f).epsilon(0.01));

    CHECK(world.useDoor(0) == DoorUse::Opening);
    CHECK(world.doorState(0) == DoorState::Opening);
    advance(world, 0.25f);
    CHECK(world.doorBox(0, 1.0f).center.x == doctest::Approx(0.7f).epsilon(0.05));
    advance(world, 0.3f);

    CHECK(world.doorState(0) == DoorState::Open);
    CHECK(world.doorBox(0, 1.0f).center.x == doctest::Approx(1.4f));
    CHECK(walkThroughDoorway(world) < -2.0f);

    CHECK(world.useDoor(0) == DoorUse::Closing);
    advance(world, 0.6f);
    CHECK(world.doorState(0) == DoorState::Closed);
    CHECK(walkThroughDoorway(world) > 0.3f);
}

TEST_CASE("a locked door stays closed") {
    World world(doorwayLevel(true), 0.5f);

    CHECK(world.useDoor(0) == DoorUse::Locked);
    advance(world, 1.0f);
    CHECK(world.doorState(0) == DoorState::Closed);
    CHECK(world.doorBox(0, 1.0f).center.x == 0.0f);
}

TEST_CASE("a door closing on someone opens again") {
    World world(doorwayLevel(), 0.5f);
    world.useDoor(0);
    advance(world, 0.6f);

    const Capsule inDoorway{{0, 0, 0}, 0.3f, 1.8f};
    world.useDoor(0);
    advance(world, 1.5f, inDoorway);

    CHECK(world.doorState(0) == DoorState::Open);
    for (const Aabb& solid : world.solids()) {
        CHECK_FALSE(overlaps(inDoorway, solid));
    }
}

TEST_CASE("a door is in view only when close, unobstructed and looked at") {
    World world(doorwayLevel(), 0.5f);
    const glm::vec3 eye{0, 1.65f, 1.5f};
    const glm::vec3 ahead{0, 0, -1};

    CHECK(world.doorInView(eye, ahead, 2.0f).has_value());
    CHECK_FALSE(world.doorInView(eye, ahead, 1.0f).has_value());
    CHECK_FALSE(world.doorInView(eye, -ahead, 2.0f).has_value());
    CHECK_FALSE(world.doorInView({2, 1.65f, 1.5f}, ahead, 2.0f).has_value()); // the wall
    CHECK_FALSE(
        world.doorInView({2, 1.65f, 1}, glm::normalize(glm::vec3(-2, 0, -2)), 3.0f).has_value());

    // Open, the door sits inside the wall; looking into the doorway still finds it.
    world.useDoor(0);
    advance(world, 0.6f);
    CHECK(world.doorInView(eye, ahead, 2.0f).has_value());
}

TEST_CASE("a lockdown shuts open doors and seals them against anyone without a key") {
    Level level;
    level.doors = {{"a", {0, 1.1f, 0}, {1.4f, 2.2f, 0.15f}, false},
                   {"b", {5, 1.1f, 0}, {1.4f, 2.2f, 0.15f}, false}};
    World world(level, 0.5f);
    const Capsule away{{100, 0, 100}, 0.3f, 1.8f};
    const Capsule inDoorway{{0, 0, 0}, 0.3f, 1.8f};
    const auto run = [&world](const Capsule& blocker) {
        for (int i = 0; i < 90; ++i) {
            world.update(1.0f / 60.0f, blocker);
        }
    };
    world.useDoor(0);
    run(away);
    REQUIRE(world.doorState(0) == DoorState::Open);
    CHECK_FALSE(world.locked(0));

    world.lockDown();
    CHECK(world.lockedDown());
    CHECK(world.locked(0));
    CHECK(world.locked(1));
    CHECK(world.useDoor(1) == DoorUse::Locked);
    CHECK(world.useDoor(1, true) == DoorUse::Opening); // a guard's key

    run(inDoorway); // somebody stands in the first door: it waits
    CHECK(world.doorState(0) == DoorState::Open);
    run(away);
    CHECK(world.doorState(0) == DoorState::Closed);
    CHECK(world.doorState(1) == DoorState::Open); // opened since, so it stays
}

TEST_CASE("a picked door opens to anyone, until a lockdown seals it again") {
    ns::world::Level level;
    level.doors = {{"d", {0, 1.1f, 0}, {1.4f, 2.2f, 0.15f}, true}};
    World world(level, 0.5f);
    CHECK(world.useDoor(0, true) == DoorUse::Locked); // a locked door stops guards too
    world.unlockDoor(0);
    CHECK_FALSE(world.locked(0));
    CHECK(world.useDoor(0) == DoorUse::Opening);

    world.lockDown();
    CHECK(world.locked(0));
    CHECK(world.sealed(0));
    CHECK_FALSE(world.keyLocked(0));
    world.unlockDoor(0);
    CHECK_FALSE(world.locked(0));
    CHECK(world.useDoor(0) == DoorUse::Opening);
}

TEST_CASE("a broken lamp stays dark whatever the switch says") {
    ns::world::Level level;
    ns::world::Light lamp;
    lamp.id = "lamp";
    lamp.position = {0, 2.8f, 0};
    lamp.range = 6.0f;
    level.lights = {lamp};
    level.switches = {{"s", {1, 1, 0}, {0}}};
    World world(level, 0.5f);
    CHECK(world.lampLight(0, {0, 1, 0}).amount > 0.0f);

    world.breakLight(0);
    CHECK_FALSE(world.lightOn(0));
    CHECK(world.lampLight(0, {0, 1, 0}).amount == 0.0f);
    world.useSwitch(0);
    world.useSwitch(0);
    world.update(1.0f / 60.0f, std::span<const ns::world::Capsule>{});
    CHECK(world.lightLevels()[0] == 0.0f);
}
