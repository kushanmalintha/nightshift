// Laser gates and alarm sensors, alone and in a mission.
#include "game/security.h"
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <cmath>
#include <sstream>

using namespace ns;
using namespace ns::test;

namespace {

constexpr float radius = 0.3f;
constexpr float standing = 1.8f;
constexpr float crouched = 1.15f;

world::Laser gate(std::vector<float> heights, float z = 5.0f) {
    return {"gate", {-2, 0, z}, {2, 0, z}, std::move(heights)};
}

world::Sensor watched(float z = 5.0f) {
    return {"sensor", {0, 3, z}, {-2, 0, z - 1}, {2, 3, z + 1}};
}

game::Intruder at(float z, float height = standing, float speed = 0.0f, bool landed = false) {
    return {{{0, 0, z}, radius, height}, speed, landed};
}

struct Alone {
    world::World world{openLevel(), 0.5f};
    ai::GuardSettings settings = shippedGuards();
    game::Security security;

    Alone(std::vector<world::Laser> lasers, std::vector<world::Sensor> sensors)
        : security(std::move(lasers), std::move(sensors), settings.sensors) {}

    game::SecurityReport step(const game::Intruder* intruder) {
        world.update(tick, std::span<const world::Capsule>{});
        return security.update(world, intruder, tick);
    }
    void wait(float seconds) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / tick)); ++i) {
            step(nullptr);
        }
    }
    // Whether walking in here once sets something off.
    bool trips(const game::Intruder& intruder) {
        step(&intruder);
        return security.ringing();
    }
};

} // namespace

TEST_CASE("a beam is set off by the body that crosses it, and can be crouched under") {
    CHECK(Alone({gate({1.35f})}, {}).trips(at(5.0f, standing)));
    CHECK_FALSE(Alone({gate({1.35f})}, {}).trips(at(5.0f, crouched)));
    CHECK_FALSE(Alone({gate({1.35f})}, {}).trips(at(4.0f)));
    CHECK(Alone({gate({0.3f, 1.35f})}, {}).trips(at(5.2f, crouched)));
}

TEST_CASE("a blinking gate is off between its blinks") {
    world::Laser blinking = gate({1.0f});
    blinking.onSeconds = 2.0f;
    blinking.offSeconds = 1.0f;
    Alone alone({blinking}, {});
    CHECK(alone.security.laserOn(0, alone.world));
    alone.wait(2.5f);
    CHECK_FALSE(alone.security.laserOn(0, alone.world));
    CHECK_FALSE(alone.trips(at(5.0f)));
    alone.wait(1.0f);
    CHECK(alone.security.laserOn(0, alone.world));
    CHECK(alone.trips(at(5.0f)));
}

TEST_CASE("a gate switched off or jammed lets the player through") {
    Alone alone({gate({1.0f})}, {});
    alone.security.disableLaser(0);
    CHECK_FALSE(alone.trips(at(5.0f)));

    Alone jammed({gate({1.0f})}, {});
    jammed.world.jam({0, 1, 0}, 10.0f, 2.0f);
    CHECK_FALSE(jammed.trips(at(5.0f)));
    jammed.wait(3.0f);
    CHECK(jammed.trips(at(5.0f)));

    Alone outOfReach({gate({1.0f}, 30.0f)}, {});
    outOfReach.world.jam({0, 1, 0}, 10.0f, 2.0f);
    CHECK(outOfReach.trips(at(30.0f)));
}

TEST_CASE("a sensor notices speed and landing, not someone creeping or standing") {
    const float creep = shippedPlayer().crouchSpeed;
    const float walk = shippedPlayer().walkSpeed;
    CHECK_FALSE(Alone({}, {watched()}).trips(at(5.0f, standing, 0.0f)));
    CHECK_FALSE(Alone({}, {watched()}).trips(at(5.0f, crouched, creep)));
    CHECK(Alone({}, {watched()}).trips(at(5.0f, standing, walk)));
    CHECK(Alone({}, {watched()}).trips(at(5.0f, standing, 0.0f, true)));
    CHECK_FALSE(Alone({}, {watched()}).trips(at(8.0f, standing, walk)));

    Alone jammed({}, {watched()});
    jammed.world.jam({0, 3, 5}, 10.0f, 5.0f);
    CHECK_FALSE(jammed.trips(at(5.0f, standing, walk)));
}

TEST_CASE("a trip rings for a while, and calls again only after a pause") {
    Alone alone({gate({1.0f})}, {});
    const game::Intruder inside = at(5.0f);
    const game::SecurityReport first = alone.step(&inside);
    CHECK(first.laser == 0u);
    REQUIRE(first.call.has_value());
    CHECK(first.call->z == doctest::Approx(5.0f));

    const game::SecurityReport next = alone.step(&inside);
    CHECK_FALSE(next.laser.has_value()); // it has already gone off
    CHECK_FALSE(next.call.has_value());

    alone.wait(alone.settings.sensors.holdSeconds - 1.0f);
    CHECK(alone.security.ringing());
    alone.wait(2.0f);
    CHECK_FALSE(alone.security.ringing());
}

namespace {

world::Level trapped() {
    world::Level level = openLevel();
    level.guards = {{"g1", "patrol", {10, 0, 0}, {{{10, 0, 0}, 1000.0f, 90.0f}},
                     world::RouteLoop::Loop}};
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    level.lasers = {gate({1.0f}, 1.5f)};
    level.optionals = {
        {"ghost", world::ObjectiveType::NeverDetected, "Never be detected", {}, 0, 100}};
    level.zones = {{"z", {20, 0, 20}, {21, 3, 21}}};
    level.objectives = {{"o", world::ObjectiveType::ReachArea, "Go", {0}}};
    return level;
}

struct Mission {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;

    static game::SessionSettings settings() {
        game::SessionSettings settings;
        settings.player = shippedPlayer();
        settings.noise = shippedNoise();
        settings.guards = shippedGuards();
        settings.gadgets = shippedGadgets();
        return settings;
    }
    explicit Mission(const world::Level& level) : session(level, settings(), log) {}

    void run(float seconds, float forward = 0.0f) {
        game::PlayerInput move;
        move.forward = forward;
        for (int i = 0; i < static_cast<int>(std::lround(seconds / tick)); ++i) {
            session.tick({move, false, false, false, std::nullopt}, tick);
        }
    }
};

} // namespace

TEST_CASE("walking into a laser raises the building alarm and calls the guard") {
    Mission mission(trapped());
    CHECK(mission.session.guards().guards()[0].state() == ai::AlertState::Calm);
    CHECK(mission.session.hud().map.beams.empty()); // no floors, so no map

    mission.run(1.0f, 1.0f);
    CHECK(mission.session.security().ringing());
    CHECK(mission.session.alarm().ringing());
    CHECK(mission.session.hud().lockdownSeconds > 0.0f);
    CHECK(mission.session.mission().optionalStates()[0].failed);
    CHECK(mission.session.guards().guards()[0].state() != ai::AlertState::Calm);
}

TEST_CASE("going back to the checkpoint quiets the lasers' alarm") {
    Mission mission(trapped());
    mission.run(1.0f, 1.0f);
    REQUIRE(mission.session.security().ringing());
    mission.session.restart();
    CHECK_FALSE(mission.session.security().ringing());
    mission.run(0.2f);
    CHECK_FALSE(mission.session.alarm().ringing());
}
