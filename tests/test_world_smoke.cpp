// Smoke and jamming: what they hide, darken and blind, and that they wear off.
#include "ai/camera.h"
#include "ai/senses.h"
#include "scene.h"

#include <doctest/doctest.h>

using namespace ns;
using namespace ns::test;

namespace {

// An open floor with a lamp five metres in front of the guard, and the player under it.
struct Lit {
    world::Level level = openLevel();
    Lit() { addLamp(level, {0, 0, 5}); }
};

world::Pose standingAt(const glm::vec3& feet) { return {feet, 1.8f, false, true}; }

void age(world::World& world, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds / tick); ++i) {
        world.update(tick, std::span<const world::Capsule>{});
    }
}

} // namespace

TEST_CASE("a line that goes far enough through smoke is blocked, one that clips it is not") {
    world::World world(openLevel(), 0.5f);
    world.addSmoke({0, 1, 0}, 2.0f, 8.0f, 0.8f);

    CHECK(world.smokeBetween({-5, 1, 0}, {5, 1, 0}));
    CHECK(world.smokeBetween({0, 1, 0}, {5, 1, 0}));    // from inside, outwards
    CHECK_FALSE(world.smokeBetween({0, 1, 0}, {0.5f, 1, 0})); // at arm's length inside
    CHECK_FALSE(world.smokeBetween({-5, 1, 1.99f}, {5, 1, 1.99f}));
    CHECK_FALSE(world.smokeBetween({-5, 1, 0}, {-3, 1, 0})); // stops short of it
}

TEST_CASE("smoke clears after its time") {
    world::World world(openLevel(), 0.5f);
    world.addSmoke({0, 1, 0}, 4.0f, 8.0f, 0.8f);
    age(world, 7.5f);
    CHECK(world.smoke().size() == 1);
    age(world, 1.0f);
    CHECK(world.smoke().empty());
    CHECK_FALSE(world.smokeBetween({-5, 1, 0}, {5, 1, 0}));
}

TEST_CASE("smoke hides the player from a guard who would have seen them") {
    const Lit lit;
    Scene clear(lit.level);
    clear.feet = {0, 0, 5};
    CHECK(clear.secondsToDetect(5.0f) > 0.0f);

    Scene smoked(lit.level);
    smoked.feet = {0, 0, 5};
    smoked.world.addSmoke({0, 1, 2.5f}, 2.0f, 100.0f, 0.8f);
    CHECK(smoked.secondsToDetect(5.0f) < 0.0f);
    CHECK(smoked.guard().awareness() == 0.0f);
}

TEST_CASE("smoke between a lamp and the player darkens them") {
    const Lit lit;
    world::World world(lit.level, 0.5f);
    const game::PlayerConfig player = shippedPlayer();
    const float before = world::visibility(world, standingAt({0, 0, 5}), player.visibility);
    world.addSmoke({0, 2.4f, 5}, 0.7f, 8.0f, 0.3f); // just under the lamp
    const float after = world::visibility(world, standingAt({0, 0, 5}), player.visibility);
    CHECK(after < before * 0.5f);
}

TEST_CASE("a jammed camera sees nothing and stops, and works again afterwards") {
    Lit lit;
    world::World world(lit.level, 0.5f);
    const ai::GuardSettings settings = shippedGuards();
    ai::SecurityCamera camera({"c", {0, 2.8f, 0}, 0.0f}, *settings.camera);
    const game::PlayerConfig player = shippedPlayer();
    const ai::SightTarget target{{0, 0, 5}, 1.8f, true, 100.0f, player.visibility.sampleHeights};

    const auto watch = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds / tick); ++i) {
            world.update(tick, std::span<const world::Capsule>{});
            camera.update(world, &target, tick);
        }
    };
    watch(4.0f);
    REQUIRE(camera.alarmed());

    world.jam({0, 1, 2}, 10.0f, 5.0f);
    const float stopped = camera.yawDegrees();
    watch(1.0f);
    CHECK(camera.jammed());
    CHECK_FALSE(camera.alarmed());
    CHECK(camera.awareness() == 0.0f);
    CHECK_FALSE(camera.callOut().has_value());
    CHECK(camera.yawDegrees() == doctest::Approx(stopped));

    watch(6.0f);
    CHECK_FALSE(camera.jammed());
    CHECK(camera.awareness() > 0.0f);
}

TEST_CASE("the jammer reaches only so far") {
    world::World world(openLevel(), 0.5f);
    world.jam({0, 0, 0}, 10.0f, 15.0f);
    CHECK(world.jammed({9.9f, 0, 0}));
    CHECK_FALSE(world.jammed({10.1f, 0, 0}));
    age(world, 16.0f);
    CHECK_FALSE(world.jammed({0, 0, 0}));
}

TEST_CASE("smoke hides nothing on the far side of a wall") {
    world::Level level = openLevel();
    level.boxes.push_back({"wall", {1.0f, 1.5f, 0}, {0.2f, 3.0f, 20.0f}, world::Material::Concrete});
    world::World world(level, 0.5f);
    world.addSmoke({0, 1, 0}, 4.0f, 8.0f, 0.8f);

    CHECK(world.smokeBetween({0.5f, 1, -5}, {0.5f, 1, 5}));       // on the side it burst
    CHECK_FALSE(world.smokeBetween({1.5f, 1, -5}, {1.5f, 1, 5})); // beyond the wall
}
