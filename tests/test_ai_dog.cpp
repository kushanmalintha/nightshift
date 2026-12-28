// Guard dogs: they see in the dark, go to what they hear, bark for the guards, bite, stay
// behind closed doors, and can only be put to sleep (D-067).
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>
#include <sstream>
#include <string>

using namespace ns;
using namespace ns::test;

namespace {

// The open floor of the senses tests, with a dog where the guard stood, facing +Z.
world::Level kennel() {
    world::Level level = openLevel();
    level.guards[0].type = "dog";
    return level;
}

world::GuardSpawn stander(const std::string& id, const std::string& type, const glm::vec3& at,
                          float lookDegrees = 0.0f) {
    return {id, type, at, {{at, 1000.0f, lookDegrees}}, world::RouteLoop::Loop};
}

float flat(const glm::vec3& a, const glm::vec3& b) { return std::hypot(b.x - a.x, b.z - a.z); }

} // namespace

TEST_CASE("a dog is a small, fast guard with no torch that sees in the dark") {
    const ai::GuardSettings settings = shippedGuards();
    const ai::GuardType& dog = settings.types.at("dog");
    const ai::GuardType& patrol = settings.types.at("patrol");

    CHECK(dog.dog);
    CHECK_FALSE(patrol.dog);
    CHECK(dog.vision.ignoresShadow);
    CHECK(dog.vision.range == doctest::Approx(12.0f));
    CHECK(dog.vision.fovDegrees == doctest::Approx(120.0f));
    CHECK(dog.chaseSpeed == doctest::Approx(5.0f));
    CHECK(dog.chaseSpeed < shippedPlayer().runSpeed); // it can be outrun
    CHECK(dog.melee.damage < patrol.melee.damage);
    CHECK(dog.hearingSensitivity > patrol.hearingSensitivity);
    CHECK(dog.flashlight.intensity == 0.0f);
}

TEST_CASE("a dog finds somebody crouched in the dark, where a guard does not") {
    Scene guard(openLevel());
    guard.feet = {0, 0, 8};
    guard.crouched = true;
    CHECK(guard.secondsToDetect(6.0f) < 0.0f);

    Scene dog(kennel());
    dog.feet = {0, 0, 8};
    dog.crouched = true;
    const float seconds = dog.secondsToDetect(6.0f);
    CHECK(seconds > 0.5f);
    CHECK(seconds < 3.0f);
}

TEST_CASE("a dog goes to see what it hears, from further than a guard would hear it") {
    const glm::vec3 behind{0, 0, -11};
    Scene guard(openLevel());
    guard.noises = {{behind, 8.0f, world::NoiseSource::Walk}};
    guard.run(3.0f);
    CHECK(guard.guard().state() == ai::AlertState::Calm);

    Scene dog(kennel());
    dog.noises = {{behind, 8.0f, world::NoiseSource::Walk}};
    dog.run(3.0f);
    CHECK(dog.guard().state() == ai::AlertState::Suspicious);
    CHECK(flat(dog.guard().capsule().feet, behind) < 9.0f);
}

TEST_CASE("a dog that sees somebody barks, and the guards in earshot come") {
    world::Level level = kennel();
    level.guards.push_back(stander("far", "patrol", {18, 0, 0}, 90.0f));
    Scene scene(level);
    scene.feet = {0, 0, 7};
    scene.run(4.0f);

    CHECK(scene.guard().state() == ai::AlertState::Alert);
    CHECK(scene.barks > 0);
    CHECK(scene.guards.guards()[1].state() == ai::AlertState::Searching);
}

TEST_CASE("a dog bites, for less than a guard's blow") {
    Scene scene(kennel());
    scene.feet = {0, 0, 1.0f};
    scene.run(2.0f);

    CHECK(scene.damage > 0.0f);
    CHECK(std::fmod(scene.damage, 10.0f) == doctest::Approx(0.0f));
    CHECK(scene.damage <= 20.0f);
}

TEST_CASE("a closed door keeps a dog out, and an open one lets it through") {
    world::Level level = kennel();
    addDoor(level, 3.0f);
    level.boxes.push_back({"left", {-15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, {}});
    level.boxes.push_back({"right", {15.35f, 1.5f, 3}, {29.3f, 3, 0.3f}, {}});
    const glm::vec3 beyond{0, 0, 7};

    Scene scene(level);
    scene.guards.call(beyond, 30.0f);
    scene.run(5.0f);
    CHECK(scene.guard().capsule().feet.z < 3.0f);
    CHECK(scene.world.doorState(0) == world::DoorState::Closed);

    scene.world.useDoor(0);
    scene.run(1.0f);
    scene.guards.call(beyond, 30.0f);
    scene.run(5.0f);
    CHECK(scene.guard().capsule().feet.z > 4.0f);
}

TEST_CASE("torches are only for the guards, and the dogs' bodies come after theirs") {
    world::Level level = kennel(); // the dog is listed first
    level.guards.push_back(stander("man", "patrol", {5, 0, 0}));
    Scene scene(level);

    CHECK(scene.guards.flashlights().size() == 1);
    CHECK(scene.guards.allFlashlights().size() == 1);
    const auto boxes = scene.guards.shadowBoxes();
    REQUIRE(boxes.size() == 2);
    CHECK(boxes[0].max.y == doctest::Approx(1.8f)); // the man, who holds torch 0
    CHECK(boxes[1].max.y == doctest::Approx(0.8f));
}

TEST_CASE("a sleeping dog is not missed on the radio, nor sent to look") {
    world::Level level = openLevel();
    level.guards = {stander("boss", "supervisor", {0, 0, 0}),
                    stander("rex", "dog", {10, 0, 10}), stander("man", "patrol", {-10, 0, 10})};
    Scene scene(level);
    scene.feet = {25, 0, -25};
    scene.guards.guard(1).knockOut();
    scene.run(31.0f);
    CHECK(scene.guards.guards()[2].state() == ai::AlertState::Calm);

    scene.guards.restore(Scene(level).guards.save());
    scene.guards.guard(2).knockOut();
    scene.run(31.0f);
    CHECK(scene.guards.guards()[1].state() == ai::AlertState::Calm); // the dog stays put
}

TEST_CASE("a dog cannot be taken down or carried, only darted") {
    world::Level level = openLevel();
    level.guards = {stander("rex", "dog", {0, 0, 1.2f})}; // its back to the player
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    std::ostringstream logged;
    core::Logger log(&logged);
    game::Session session(level, settings, log);
    constexpr game::CameraSettings mouse{70.0f, 1.0f, false, 89.0f, 1.0f, 1.0f};
    session.turn(mouse, 0.0f, 45.0f); // down at it

    const auto run = [&session](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds / tick); ++i) {
            session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
        }
    };
    run(0.1f);
    CHECK(session.interaction().action != game::Action::TakeDown);
    CHECK(session.hud().guardCount == 0); // a dog is not counted among the guards

    session.tick({game::PlayerInput{}, false, false, false, game::Gadget::DartPistol}, tick);
    session.tick({game::PlayerInput{}, false, false, true, std::nullopt}, tick);
    run(1.5f);
    CHECK(session.guards().guards()[0].condition() == ai::GuardCondition::Down);
    CHECK(session.interaction().action != game::Action::CarryBody);
}

TEST_CASE("being seen by any number of dogs does not fail the mission") {
    world::Level level = openLevel();
    level.guards = {stander("a", "dog", {0, 0, 5}, 180.0f), stander("b", "dog", {5, 0, 0}, 90.0f),
                    stander("c", "dog", {-5, 0, 0}, 270.0f)};
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    std::ostringstream logged;
    core::Logger log(&logged);
    game::Session session(level, settings, log);

    bool allSaw = false;
    for (int i = 0; i < 180; ++i) {
        session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
        int seeing = 0;
        for (const ai::Guard& dog : session.guards().guards()) {
            seeing += dog.seesPlayer() ? 1 : 0;
        }
        allSaw = allSaw || seeing == 3;
    }
    CHECK(allSaw);
    CHECK(session.failure() == game::Failure::None);
    CHECK(session.mission().everDetected());
}
