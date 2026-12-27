#include "world/visibility.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace ns::world;

namespace {

const VisibilitySettings settings{0.8f, {0.1f, 0.55f, 0.9f}, 0.6f, 0.8f};
constexpr float standing = 1.8f;
constexpr float crouched = 1.15f;

// A floor with one bright point lamp 3 m above x = 0.
Level lampRoom() {
    Level level;
    level.ambientLight = 0.06f;
    level.boxes = {{"floor", {0, -0.15f, 0}, {40, 0.3f, 40}, Material::Carpet}};
    Light lamp;
    lamp.id = "lamp";
    lamp.position = {0, 3, 0};
    lamp.intensity = 2.0f;
    lamp.range = 10.0f;
    level.lights = {lamp};
    return level;
}

float standingAt(const World& world, const glm::vec3& feet) {
    return visibility(world, {feet, standing, false, true}, settings);
}

} // namespace

TEST_CASE("standing under a lamp reads as lit") {
    const World world(lampRoom(), 0.5f);
    CHECK(standingAt(world, {0.5f, 0, 0}) > 67.0f);
}

TEST_CASE("only the ambient light is left out of a lamp's reach") {
    const World world(lampRoom(), 0.5f);
    CHECK(standingAt(world, {15, 0, 0}) == doctest::Approx(0.06f / 0.8f * 100.0f));
}

TEST_CASE("visibility falls with distance") {
    const World world(lampRoom(), 0.5f);
    const float near = standingAt(world, {1, 0, 0});
    const float middle = standingAt(world, {4, 0, 0});
    const float far = standingAt(world, {7, 0, 0});
    CHECK(near > middle);
    CHECK(middle > far);
}

TEST_CASE("a wall between lamp and player puts the player in shadow") {
    Level level = lampRoom();
    level.boxes.push_back({"wall", {2, 1.5f, 0}, {0.3f, 3, 6}, Material::Concrete});
    const World world(level, 0.5f);

    CHECK(standingAt(world, {3, 0, 0}) == doctest::Approx(0.06f / 0.8f * 100.0f));
    CHECK(standingAt(world, {1, 0, 0}) > 67.0f); // the lit side

    const auto shares = lampShares(world, {{3, 0, 0}, standing, false, true}, settings);
    REQUIRE(shares.size() == 1);
    CHECK(shares[0].amount == 0.0f);
    CHECK(shares[0].blockedSamples == 3);
}

TEST_CASE("low cover shades only the part of the body behind it") {
    Level level = lampRoom();
    const World open(level, 0.5f);
    level.boxes.push_back({"crate", {3, 0.4f, 0}, {0.6f, 0.8f, 3}, Material::Metal});
    const World covered(level, 0.5f);

    const glm::vec3 behind{4, 0, 0};
    CHECK(standingAt(covered, behind) < standingAt(open, behind));
    CHECK(standingAt(covered, behind) > 0.06f / 0.8f * 100.0f);
}

TEST_CASE("crouching and holding still lower the value") {
    const World world(lampRoom(), 0.5f);
    const glm::vec3 feet{4.5f, 0, 0};
    const float walking = visibility(world, {feet, standing, false, true}, settings);
    const float still = visibility(world, {feet, standing, false, false}, settings);
    const float low = visibility(world, {feet, crouched, true, true}, settings);
    const float lowAndStill = visibility(world, {feet, crouched, true, false}, settings);

    CHECK(walking < 100.0f);
    CHECK(still == doctest::Approx(walking * 0.8f));
    CHECK(low < walking);
    CHECK(lowAndStill < low);
}

TEST_CASE("a lamp without shadows lights through walls, as it is drawn") {
    Level level = lampRoom();
    level.lights[0].castsShadow = false;
    level.boxes.push_back({"wall", {2, 1.5f, 0}, {0.3f, 3, 6}, Material::Concrete});
    const World world(level, 0.5f);
    CHECK(standingAt(world, {3, 0, 0}) > 34.0f);
}

TEST_CASE("switching a lamp off darkens the player, and a closed door blocks light") {
    Level level = lampRoom();
    level.switches = {{"switch", {0, 1.2f, -5}, {0}}};
    level.doors = {{"door", {2, 1.5f, 0}, {0.3f, 3, 6}, false}};
    World world(level, 0.5f);
    const Capsule farAway{{50, 0, 50}, 0.3f, standing};

    const float shut = standingAt(world, {3, 0, 0});
    world.useDoor(0);
    for (int i = 0; i < 40; ++i) {
        world.update(1.0f / 60.0f, farAway);
    }
    CHECK(standingAt(world, {3, 0, 0}) > shut);

    world.useSwitch(0);
    CHECK(standingAt(world, {0.5f, 0, 0}) == doctest::Approx(0.06f / 0.8f * 100.0f));
}

TEST_CASE("a spot lamp lights only its cone") {
    Level level = lampRoom();
    level.lights[0].type = LightType::Spot;
    level.lights[0].coneDegrees = 60.0f;
    const World world(level, 0.5f);

    CHECK(world.lampLight(0, {0, 1, 0}).amount > 0.0f);
    CHECK(world.lampLight(0, {4, 1, 0}).amount == 0.0f);
    CHECK_FALSE(world.lampLight(0, {4, 1, 0}).blocked); // outside the cone, not shadowed
}

TEST_CASE("falloff reaches zero at the range and the cone edges behave") {
    const Light lamp = [] {
        Light light;
        light.type = LightType::Spot;
        light.coneDegrees = 90.0f;
        light.range = 5.0f;
        return light;
    }();
    const LightingSettings lighting;

    CHECK(lightFalloff(lamp, 0.0f, lighting) == 1.0f);
    CHECK(lightFalloff(lamp, 5.0f, lighting) == 0.0f);
    CHECK(lightFalloff(lamp, 9.0f, lighting) == 0.0f);
    CHECK(coneFactor(lamp, {0, -1, 0}, lighting) == 1.0f);
    CHECK(coneFactor(lamp, {1, 0, 0}, lighting) == 0.0f);
}

TEST_CASE("the floor under the feet is found") {
    Level level = lampRoom();
    level.boxes.push_back({"plate", {5, 0.05f, 0}, {2, 0.1f, 2}, Material::Metal});
    const World world(level, 0.5f);

    CHECK(world.surfaceUnder({0, 0, 0}) == Material::Carpet);
    CHECK(world.surfaceUnder({5, 0.1f, 0}) == Material::Metal);
    CHECK_FALSE(world.surfaceUnder({0, 4, 0}).has_value());
}

TEST_CASE("a guard's body shades the player, but not from the flashlight it holds") {
    World world(lampRoom(), 0.5f);
    const glm::vec3 feet{2, 0, 0};
    const float open = standingAt(world, feet);

    // Between the lamp and the player.
    const Aabb body{{0.8f, 0, -0.2f}, {1.2f, 1.8f, 0.2f}};
    world.setBodies({&body, 1});
    CHECK(standingAt(world, feet) < open);

    Light torch;
    torch.position = {1.0f, 1.2f, 0};
    torch.intensity = 3.0f;
    torch.range = 10.0f;
    world.setFlashlights({&torch, 1});
    const std::size_t index = world.lightCount() - 1;
    CHECK(world.lampLight(index, {3, 1.0f, 0}).amount > 0.0f);

    const Aabb others[2] = {{{50, 0, 50}, {51, 2, 51}}, body};
    world.setBodies(others); // the same body, now not the holder
    CHECK(world.lampLight(index, {3, 1.0f, 0}).blocked);
}
