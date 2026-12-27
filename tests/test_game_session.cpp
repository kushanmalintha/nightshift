// The whole mission loop without a window: alarm, lockdown, failure and checkpoints.
#include "ai/pathfinding.h"
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

game::SessionSettings shippedSession() {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    return settings;
}

struct Mission {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;

    explicit Mission(const world::Level& level) : session(level, shippedSession(), log) {}

    void tick(const game::PlayerInput& input = {}, bool use = false) {
        session.tick({input, use, use, false, std::nullopt}, test::tick);
    }
    void run(float seconds, const game::PlayerInput& input = {}) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / test::tick)); ++i) {
            tick(input);
        }
    }
    const ai::Guard& guard(std::size_t i = 0) const { return session.guards().guards()[i]; }
};

constexpr game::PlayerInput walkForward{1.0f};

world::GuardSpawn standing(const char* id, const glm::vec3& at, float lookDegrees) {
    return {id, "patrol", at, {{at, 1000.0f, lookDegrees}}, world::RouteLoop::Loop};
}

// An open floor where the player starts at the origin, facing +Z.
world::Level openMission() {
    world::Level level = openLevel();
    level.guards.clear();
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    return level;
}

// The player stands behind a wall too high to climb and low enough to see over, close to
// guards who therefore see it for as long as the test likes and cannot reach it.
world::Level behindAWall(int guards) {
    world::Level level = openMission();
    level.boxes.push_back({"low", {0, 0.5f, -1.0f}, {60, 1.0f, 0.3f}, world::Material::Concrete});
    const float xs[] = {0.0f, -1.0f, 1.0f};
    const char* ids[] = {"g1", "g2", "g3"};
    for (int i = 0; i < guards; ++i) {
        level.guards.push_back(standing(ids[i], {xs[i], 0, -2.3f}, 0.0f));
    }
    return level;
}

} // namespace

TEST_CASE("scenario: an alarm that rings for 60 s locks the building down") {
    world::Level level = behindAWall(1);
    level.doors = {{"door", {10, 1.1f, 5}, {1.4f, 2.2f, 0.15f}, false}};
    level.reinforcements = {standing("r1", {20, 0, -10}, 180.0f),
                            standing("r2", {-20, 0, -10}, 180.0f),
                            standing("r3", {-20, 0, -12}, 180.0f)};
    Mission mission(level);

    int ticks = 0;
    while (mission.guard().state() != ai::AlertState::Alert) {
        mission.tick();
        REQUIRE(++ticks < 120);
    }
    CHECK(mission.session.alarm().ringing());
    CHECK(mission.session.hud().status == game::SecurityStatus::Spotted);
    CHECK(mission.session.hud().guardsAlerted == 1);

    mission.run(59.0f);
    CHECK_FALSE(mission.session.alarm().lockedDown());
    CHECK(mission.session.hud().lockdownSeconds == doctest::Approx(1.0f).epsilon(0.05));
    CHECK_FALSE(mission.session.world().locked(0));
    CHECK(mission.session.guards().guards().size() == 1);

    mission.run(1.1f);
    CHECK(mission.session.alarm().lockedDown());
    CHECK(mission.session.hud().status == game::SecurityStatus::Lockdown);
    CHECK(mission.session.hud().lockdownSeconds < 0.0f);
    CHECK(mission.session.world().locked(0));
    REQUIRE(mission.session.guards().guards().size() == 3); // two more, not all three
    CHECK(mission.guard(1).state() == ai::AlertState::Searching);

    mission.session.restart();
    CHECK_FALSE(mission.session.alarm().lockedDown());
    CHECK_FALSE(mission.session.world().locked(0));
    CHECK(mission.session.guards().guards().size() == 1);
    CHECK(mission.guard().state() == ai::AlertState::Calm);
}

TEST_CASE("scenario: three guards seeing the player at once end the mission") {
    Mission two(behindAWall(2));
    two.run(5.0f);
    CHECK(two.guard(0).seesPlayer());
    CHECK(two.guard(1).seesPlayer());
    CHECK(two.session.failure() == game::Failure::None);

    Mission three(behindAWall(3));
    three.run(5.0f);
    CHECK(three.session.failure() == game::Failure::Seen);
    CHECK(three.session.hud().failure == game::Failure::Seen);

    // Nothing more happens until the player goes back.
    const glm::vec3 feet = three.guard().capsule().feet;
    three.run(2.0f, walkForward);
    CHECK(three.guard().capsule().feet == feet);
    CHECK(glm::length(three.session.player().feet()) < 0.01f);

    three.session.restart();
    CHECK(three.session.failure() == game::Failure::None);
    CHECK(three.guard().state() == ai::AlertState::Calm);
}

TEST_CASE("scenario: a checkpoint is restored with the world as it was") {
    world::Level level = openMission();
    level.checkpoints = {{"cp", {0, 0, 4}}};
    level.doors = {{"door", {-1.5f, 1.1f, 3.0f}, {0.15f, 2.2f, 1.4f}, false}};
    level.guards = {standing("g1", {0, 0, 16}, 0.0f)}; // facing away
    Mission mission(level);

    for (int i = 0; i < 300 && !mission.session.checkpoint(); ++i) {
        mission.tick(walkForward);
    }
    REQUIRE(mission.session.checkpoint() == 0);
    CHECK(mission.session.hud().checkpointMessage);
    const glm::vec3 savedPlayer = mission.session.player().feet();
    const glm::vec3 savedGuard = mission.guard().capsule().feet;
    const float savedYaw = mission.session.player().look().yawDegrees();

    // Then open the door, walk up to the guard and be beaten.
    const game::CameraSettings camera{70.0f, 0.1f, false, 89.0f};
    mission.session.turn(camera, 900.0f, 0.0f); // to the right, towards -X
    mission.tick({}, true);
    mission.run(1.0f);
    CHECK(mission.session.world().doorState(0) == world::DoorState::Open);
    mission.session.turn(camera, -900.0f, 0.0f);
    mission.run(2.0f, walkForward);
    mission.run(20.0f);
    REQUIRE(mission.session.failure() == game::Failure::Health);
    CHECK(mission.session.health().value() == 0.0f);
    CHECK(mission.session.hud().damageFlash > 0.5f);

    mission.session.restart();
    CHECK(mission.session.failure() == game::Failure::None);
    CHECK(mission.session.health().value() == 100.0f);
    CHECK(mission.session.player().feet() == savedPlayer);
    CHECK(mission.session.player().look().yawDegrees() == doctest::Approx(savedYaw));
    CHECK(mission.guard().capsule().feet == savedGuard);
    CHECK(mission.guard().state() == ai::AlertState::Calm);
    CHECK(mission.guard().awareness() == 0.0f);
    CHECK(mission.session.world().doorState(0) == world::DoorState::Closed);
    CHECK_FALSE(mission.session.alarm().ringing());
    CHECK(mission.session.hud().damageFlash == 0.0f);
    CHECK(mission.session.checkpoint() == 0);

    mission.run(5.0f);
    CHECK(mission.session.failure() == game::Failure::None);
    CHECK(mission.guard().state() == ai::AlertState::Calm);
}

TEST_CASE("before any checkpoint, going back means the start") {
    Mission mission(openMission());
    mission.run(2.0f, walkForward);
    CHECK(mission.session.player().feet().z > 5.0f);
    mission.session.restart();
    CHECK(glm::length(mission.session.player().feet()) < 0.01f);
}

TEST_CASE("a checkpoint is not kept while guards are stirred up") {
    world::Level level = openMission();
    level.checkpoints = {{"cp", {0, 0, 4}}};
    level.guards = {standing("g1", {0, 0, 10}, 0.0f)}; // hears the walking
    Mission mission(level);
    CHECK(mission.session.hud().status == game::SecurityStatus::Undetected);
    int suspected = 0;
    int hunted = 0;
    for (int i = 0; i < 180; ++i) {
        // Up to 6 m from the guard, then from side to side, so footsteps go on.
        const float side = (i / 20) % 2 == 0 ? 1.0f : -1.0f;
        mission.tick(i < 60 ? walkForward : game::PlayerInput{0.0f, side});
        const game::SecurityStatus status = mission.session.hud().status;
        suspected += status == game::SecurityStatus::Suspected ? 1 : 0;
        hunted += status == game::SecurityStatus::Hunted ? 1 : 0;
    }
    CHECK(suspected > 0);
    CHECK(hunted > 0);
    CHECK(mission.guard().state() != ai::AlertState::Calm);
    CHECK_FALSE(mission.session.checkpoint());
}

TEST_CASE("a long fall hurts") {
    world::Level level = openMission();
    level.boxes.push_back({"ledge", {0, 8.85f, 0}, {2, 0.3f, 2}, world::Material::Concrete});
    level.entryPoints[0].position = {0, 9, 0};
    Mission mission(level);
    mission.run(0.5f, walkForward); // off the edge
    mission.run(2.0f);
    CHECK(mission.session.player().onGround());
    CHECK(mission.session.player().feet().y == doctest::Approx(0.0f).epsilon(0.01));
    // About 9 m: 5 of the 8 m from harmless to lethal, then a little healing.
    CHECK(mission.session.health().value() > 35.0f);
    CHECK(mission.session.health().value() < 45.0f);

    mission.run(20.0f);
    CHECK(mission.session.health().value() == 50.0f);
}

TEST_CASE("jumping does not hurt") {
    Mission mission(openMission());
    mission.tick({0.0f, 0.0f, false, false, true});
    mission.run(2.0f);
    CHECK(mission.session.health().value() == 100.0f);
}

TEST_CASE("the greybox checkpoints can be walked to and its reinforcements have room") {
    std::vector<std::string> warnings;
    const auto level = world::parseLevel(shippedJson("missions/greybox.json"), "greybox.json",
                                         warnings);
    CHECK(warnings.empty());
    REQUIRE(level.checkpoints.size() == 2);
    REQUIRE(level.reinforcements.size() == 2);

    std::ostringstream logged;
    core::Logger log(&logged);
    world::World world(level, 0.5f);
    ai::GuardSystem guards(level, shippedGuards(), world, log);
    CHECK(guards.allFlashlights().size() == 3);
    CHECK(guards.reinforce(2, level.entryPoints[0].position) == 2);
    CHECK(logged.str().empty());

    const auto unlocked = [&world](std::size_t door) { return !world.door(door).locked; };
    for (const world::Checkpoint& checkpoint : level.checkpoints) {
        CHECK(ai::findPath(guards.grid(0), level.entryPoints[0].position, checkpoint.position,
                           unlocked));
    }
    for (std::size_t i = 1; i < 3; ++i) { // and the reinforcements can get out of where they are
        CHECK(ai::findPath(guards.grid(i), guards.guards()[i].capsule().feet,
                           level.entryPoints[0].position, unlocked));
    }
}
