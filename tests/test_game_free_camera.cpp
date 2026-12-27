#include "game/free_camera.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

using ns::game::CameraSettings;
using ns::game::FreeCamera;
using ns::game::Look;

namespace {

CameraSettings settings() {
    CameraSettings s;
    s.mouseDegreesPerCount = 0.1f;
    s.pitchLimitDegrees = 80.0f;
    s.flySpeed = 2.0f;
    s.flyFastMultiplier = 3.0f;
    return s;
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    CHECK(glm::distance(actual, expected) < 1e-4f);
}

} // namespace

TEST_CASE("yaw 0 faces +Z and turning right from there faces -X") {
    FreeCamera camera(settings(), {0, 0, 0}, Look(0.0f));
    checkNear(camera.look().direction(), {0, 0, 1});

    camera.turn(900.0f, 0.0f); // 90 degrees to the right
    CHECK(camera.look().yawDegrees() == doctest::Approx(90.0f));
    checkNear(camera.look().direction(), {-1, 0, 0});
}

TEST_CASE("forward, strafe and vertical movement follow the yaw") {
    FreeCamera camera(settings(), {0, 1, 0}, Look(0.0f));

    camera.update({1, 0, 0, false}, 0.5f);
    checkNear(camera.position(1.0f), {0, 1, 1});
    camera.update({0, 1, 0, false}, 0.5f); // right of +Z is -X
    checkNear(camera.position(1.0f), {-1, 1, 1});
    camera.update({0, 0, 1, true}, 0.5f);
    checkNear(camera.position(1.0f), {-1, 4, 1});
}

TEST_CASE("diagonal movement is not faster and looking up does not lift the camera") {
    FreeCamera camera(settings(), {0, 0, 0}, Look(0.0f));
    camera.turn(0.0f, -500.0f);
    camera.update({1, 1, 0, false}, 1.0f);

    CHECK(glm::length(camera.position(1.0f)) == doctest::Approx(2.0f));
    CHECK(camera.position(1.0f).y == 0.0f);
}

TEST_CASE("mouse up looks up, pitch is limited and invertY flips it") {
    FreeCamera camera(settings(), {0, 0, 0}, Look(0.0f));
    camera.turn(0.0f, -100.0f);
    CHECK(camera.look().pitchDegrees() == doctest::Approx(10.0f));
    camera.turn(0.0f, -100000.0f);
    CHECK(camera.look().pitchDegrees() == doctest::Approx(80.0f));

    CameraSettings inverted = settings();
    inverted.invertY = true;
    FreeCamera other(inverted, {0, 0, 0}, Look(0.0f));
    other.turn(0.0f, -100.0f);
    CHECK(other.look().pitchDegrees() == doctest::Approx(-10.0f));
}

TEST_CASE("position interpolates between the last two ticks") {
    FreeCamera camera(settings(), {0, 0, 0}, Look(0.0f));
    camera.update({1, 0, 0, false}, 1.0f);

    checkNear(camera.position(0.25f), {0, 0, 0.5f});
    camera.update({}, 1.0f);
    checkNear(camera.position(0.0f), {0, 0, 2});
    checkNear(camera.position(1.0f), {0, 0, 2});
}
