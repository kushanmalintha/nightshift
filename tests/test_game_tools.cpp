// The player's tools in a running mission: inventory, takedown, dart, coin, lockpick,
// terminal and bodies (GDD section 9).
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>
#include <optional>
#include <sstream>
#include <vector>

using namespace ns;
using namespace ns::test;
using game::Action;
using game::Gadget;

namespace {

game::SessionSettings toolSettings() {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    return settings;
}

// One degree per count, so a test can say where to look.
constexpr game::CameraSettings mouse{70.0f, 1.0f, false, 89.0f, 1.0f, 1.0f};

struct Mission {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;
    std::vector<world::NoiseEvent> heard; // every noise since the start

    explicit Mission(const world::Level& level, const game::SessionSettings& settings = toolSettings())
        : session(level, settings, log) {}

    void tick(const game::TickInput& input) {
        session.tick(input, test::tick);
        heard.insert(heard.end(), session.noises().begin(), session.noises().end());
    }
    void wait(float seconds) { run(seconds, {}); }
    void run(float seconds, const game::PlayerInput& move, bool hold = false) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / test::tick)); ++i) {
            tick({move, false, hold, false, std::nullopt});
        }
    }
    void press() { tick({game::PlayerInput{}, true, true, false, std::nullopt}); }
    void hold(float seconds) { run(seconds, {}, true); }
    void fire() { tick({game::PlayerInput{}, false, false, true, std::nullopt}); }
    void select(Gadget gadget) { tick({game::PlayerInput{}, false, false, false, gadget}); }
    // Degrees to the right and downwards.
    void look(float right, float down) { session.turn(mouse, right, down); }

    const ai::Guard& guard(std::size_t i = 0) const { return session.guards().guards()[i]; }
    Action prompt() const { return session.hud().prompt; }
    int count(Gadget gadget) const { return session.kit().inventory.count(gadget); }
    int noisesFrom(world::NoiseSource source) const {
        int n = 0;
        for (const world::NoiseEvent& noise : heard) {
            n += noise.source == source ? 1 : 0;
        }
        return n;
    }
    std::optional<world::NoiseEvent> firstNoise(world::NoiseSource source) const {
        for (const world::NoiseEvent& noise : heard) {
            if (noise.source == source) {
                return noise;
            }
        }
        return std::nullopt;
    }
};

world::GuardSpawn standing(const char* id, const glm::vec3& at, float lookDegrees) {
    return {id, "patrol", at, {{at, 1000.0f, lookDegrees}}, world::RouteLoop::Loop};
}

// A dark open floor. The player starts at the origin facing +Z.
world::Level openMission() {
    world::Level level = openLevel();
    level.guards.clear();
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    return level;
}

// A guard an arm's length ahead with its back to the player.
world::Level behindAGuard() {
    world::Level level = openMission();
    level.guards = {standing("g1", {0, 0, 1.0f}, 0.0f)};
    return level;
}

void addLocker(world::Level& level, const glm::vec3& at) {
    const glm::vec3 size{0.9f, 2.0f, 0.6f};
    level.boxes.push_back({"locker", at + glm::vec3(0, 1.0f, 0), size, world::Material::Metal});
    level.lockers.push_back({"locker", at, size, true});
}

// Knocks out the guard of behindAGuard.
void takeDown(Mission& mission) {
    mission.press();
    mission.wait(1.6f);
    REQUIRE(mission.guard().condition() == ai::GuardCondition::Down);
}

} // namespace

TEST_CASE("the player starts with a full load") {
    Mission mission(openMission());
    CHECK(mission.count(Gadget::DartPistol) == 6);
    CHECK(mission.count(Gadget::Coin) == 10);
    CHECK(mission.count(Gadget::Lockpick) == 3);
    const game::HudState hud = mission.session.hud();
    CHECK(hud.gadgets == std::array<int, 4>{-1, 6, 10, 3});
    CHECK(hud.selected == Gadget::Baton);
}

TEST_CASE("a takedown from behind takes 1.5 s, holds the player still and makes no noise") {
    Mission mission(behindAGuard());
    CHECK(mission.prompt() == Action::TakeDown);
    mission.press();
    CHECK(mission.guard().condition() == ai::GuardCondition::Held);

    mission.run(1.4f, {1.0f}); // tries to walk away
    CHECK(mission.guard().condition() == ai::GuardCondition::Held);
    CHECK(mission.session.player().feet().z == doctest::Approx(0.0f));
    CHECK(mission.session.hud().progress > 0.8f);

    mission.wait(0.2f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Down);
    CHECK(mission.guard().state() == ai::AlertState::Calm);
    CHECK(mission.heard.empty());
    CHECK(mission.session.hud().progress < 0.0f);
}

TEST_CASE("the baton takes down with the gadget button too") {
    Mission mission(behindAGuard());
    mission.fire();
    mission.wait(1.6f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Down);
}

TEST_CASE("a dart puts a guard to sleep in a second, and the shot is heard at 5 m") {
    world::Level level = openMission();
    level.guards = {standing("g1", {0, 0, 9.0f}, 0.0f)};
    Mission mission(level);
    mission.select(Gadget::DartPistol);
    mission.fire();
    CHECK(mission.count(Gadget::DartPistol) == 5);
    REQUIRE(mission.firstNoise(world::NoiseSource::Dart));
    CHECK(mission.firstNoise(world::NoiseSource::Dart)->radius == doctest::Approx(5.0f));
    CHECK(mission.guard().drugged());

    mission.wait(0.9f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Awake);
    mission.wait(0.2f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Down);
}

TEST_CASE("darts run out, and the pistol needs a moment between shots") {
    Mission mission(openMission());
    mission.select(Gadget::DartPistol);
    mission.fire();
    mission.fire(); // too soon
    CHECK(mission.count(Gadget::DartPistol) == 5);
    for (int i = 0; i < 8; ++i) {
        mission.wait(1.1f);
        mission.fire();
    }
    CHECK(mission.count(Gadget::DartPistol) == 0);
    CHECK(mission.noisesFrom(world::NoiseSource::Dart) == 6);
}

TEST_CASE("a dart reaches 20 m and does not go through walls") {
    world::Level far = openMission();
    far.guards = {standing("g1", {0, 0, 22.0f}, 0.0f)};
    Mission tooFar(far);
    tooFar.select(Gadget::DartPistol);
    tooFar.fire();
    CHECK_FALSE(tooFar.guard().drugged());

    world::Level level = openMission();
    level.guards = {standing("g1", {0, 0, 9.0f}, 0.0f)};
    level.boxes.push_back({"wall", {0, 1.5f, 5}, {6, 3, 0.3f}, world::Material::Concrete});
    Mission walled(level);
    walled.select(Gadget::DartPistol);
    walled.fire();
    CHECK_FALSE(walled.guard().drugged());
}

TEST_CASE("a dart puts out the lamp it hits") {
    world::Level level = openMission();
    addLamp(level, {0, 0, 4}); // at 2.8 m
    Mission mission(level);
    mission.look(0.0f, -16.04f);
    mission.select(Gadget::DartPistol);
    mission.fire();
    CHECK(mission.session.world().lightBroken(0));
    CHECK(mission.session.world().lightLevels()[0] == 0.0f);
}

TEST_CASE("a thrown coin rings 12 m where it lands and draws a guard there") {
    world::Level level = openMission();
    level.guards = {standing("g1", {5, 0, 11.0f}, 0.0f)}; // its back to the player
    Mission mission(level);
    mission.select(Gadget::Coin);
    mission.fire();
    CHECK(mission.count(Gadget::Coin) == 9);
    CHECK(mission.session.kit().coins.size() == 1);
    mission.wait(1.0f);

    CHECK(mission.session.kit().coins.empty());
    const auto noise = mission.firstNoise(world::NoiseSource::Coin);
    REQUIRE(noise);
    CHECK(noise->radius == doctest::Approx(12.0f));
    CHECK(noise->position.z > 4.0f);
    CHECK(noise->position.y == doctest::Approx(0.0f).epsilon(0.01));
    CHECK(mission.noisesFrom(world::NoiseSource::Coin) == 1);
    CHECK(mission.guard().state() == ai::AlertState::Suspicious);
    CHECK(mission.guard().activity() == ai::GuardActivity::Investigating);
}

TEST_CASE("a coin is dulled by carpet and heard below the wall it hits") {
    world::Level level = openMission();
    level.boxes[0].material = world::Material::Carpet;
    level.boxes.push_back({"wall", {0, 1.5f, 3}, {6, 3, 0.3f}, world::Material::Concrete});
    Mission mission(level);
    mission.select(Gadget::Coin);
    mission.fire();
    mission.wait(1.0f);
    const auto noise = mission.firstNoise(world::NoiseSource::Coin);
    REQUIRE(noise);
    CHECK(noise->radius == doctest::Approx(6.0f));
    CHECK(noise->position.z < 2.85f);
    CHECK(noise->position.y == doctest::Approx(0.0f).epsilon(0.01));
}

TEST_CASE("no more than ten coins can be thrown") {
    Mission mission(openMission());
    mission.select(Gadget::Coin);
    for (int i = 0; i < 13; ++i) {
        mission.fire();
        mission.wait(0.7f);
    }
    CHECK(mission.count(Gadget::Coin) == 0);
    CHECK(mission.noisesFrom(world::NoiseSource::Coin) == 10);
}

TEST_CASE("a lock takes its tier's time to pick, quietly, and uses nothing up") {
    for (const auto& [tier, seconds] : {std::pair{1, 3.0f}, {2, 5.0f}, {3, 8.0f}}) {
        world::Level level = openMission();
        level.doors = {{"door", {0, 1.1f, 1.5f}, {1.4f, 2.2f, 0.15f}, true, tier}};
        Mission mission(level);
        REQUIRE(mission.prompt() == Action::PickLock);
        mission.press();
        mission.hold(seconds - 0.1f);
        CHECK(mission.session.world().locked(0));
        mission.hold(0.2f);
        CHECK_FALSE(mission.session.world().locked(0));
        CHECK(mission.session.world().doorState(0) != world::DoorState::Closed);
        CHECK(mission.count(Gadget::Lockpick) == 3);
        REQUIRE(mission.firstNoise(world::NoiseSource::Lockpick));
        CHECK(mission.firstNoise(world::NoiseSource::Lockpick)->radius == doctest::Approx(2.0f));
    }
}

TEST_CASE("letting go of a lock, or stepping away, loses the progress") {
    world::Level level = openMission();
    level.doors = {{"door", {0, 1.1f, 1.5f}, {1.4f, 2.2f, 0.15f}, true, 1}};
    Mission mission(level);
    mission.press();
    mission.hold(2.0f);
    mission.wait(0.1f); // lets go
    CHECK_FALSE(mission.session.kit().busy);
    mission.press();
    mission.hold(2.0f);
    CHECK(mission.session.world().locked(0));

    mission.run(0.1f, {-1.0f}, true); // steps back with the key still down
    CHECK_FALSE(mission.session.kit().busy);
}

TEST_CASE("without a lockpick a locked door can only be looked at") {
    world::Level level = openMission();
    level.doors = {{"door", {0, 1.1f, 1.5f}, {1.4f, 2.2f, 0.15f}, true}};
    game::SessionSettings settings = toolSettings();
    settings.player.carryLimits.lockpicks = 0;
    Mission mission(level, settings);
    CHECK(mission.prompt() == Action::LockedDoor);
    mission.press();
    mission.hold(10.0f);
    CHECK(mission.session.world().locked(0));
}

TEST_CASE("a door sealed by a lockdown can be picked, at half the speed") {
    // A guard sees the player over a wall behind and cannot reach it.
    world::Level level = openMission();
    level.boxes.push_back({"low", {0, 0.5f, -1.0f}, {60, 1.0f, 0.3f}, world::Material::Concrete});
    level.guards = {standing("g1", {0, 0, -2.3f}, 0.0f)};
    level.doors = {{"door", {0, 1.1f, 1.5f}, {1.4f, 2.2f, 0.15f}, false, 1}};
    game::SessionSettings settings = toolSettings();
    settings.guards.alarm.lockdownAfterSeconds = 1.0f;
    Mission mission(level, settings);
    mission.wait(3.0f);
    REQUIRE(mission.session.alarm().lockedDown());

    REQUIRE(mission.prompt() == Action::PickSealedLock);
    mission.press();
    mission.hold(5.8f);
    CHECK(mission.session.world().locked(0));
    mission.hold(0.4f);
    CHECK_FALSE(mission.session.world().locked(0));
}

TEST_CASE("hacking a terminal opens its door, once") {
    world::Level level = openMission();
    level.doors = {{"door", {8, 1.1f, 8}, {1.4f, 2.2f, 0.15f}, true}};
    level.terminals = {{"t1", {0, 1.65f, 1.5f}, 0, 2.0f}};
    Mission mission(level);
    REQUIRE(mission.prompt() == Action::HackTerminal);
    mission.press();
    mission.hold(1.9f);
    CHECK(mission.session.world().locked(0));
    mission.hold(0.2f);
    CHECK_FALSE(mission.session.world().locked(0));
    mission.wait(1.0f);
    CHECK(mission.session.world().doorState(0) == world::DoorState::Open);
    CHECK(mission.prompt() == Action::None);
    CHECK(mission.noisesFrom(world::NoiseSource::Lockpick) == 0);
}

TEST_CASE("a body is picked up, slows the player and is hidden in a locker") {
    world::Level level = behindAGuard();
    addLocker(level, {0, 0, -2.0f});
    Mission mission(level);
    takeDown(mission);

    mission.look(0.0f, 55.0f); // down at it
    REQUIRE(mission.prompt() == Action::CarryBody);
    mission.press();
    CHECK(mission.guard().condition() == ai::GuardCondition::Carried);

    const float before = mission.session.player().feet().x;
    mission.run(1.0f, {0.0f, 1.0f, true}); // tries to run sideways
    CHECK(std::abs(mission.session.player().feet().x - before) ==
          doctest::Approx(3.5f * 0.6f).epsilon(0.05));
    mission.run(1.0f, {0.0f, -1.0f});

    mission.look(180.0f, -55.0f); // round to the locker
    REQUIRE(mission.prompt() == Action::HideBody);
    mission.press();
    CHECK(mission.guard().condition() == ai::GuardCondition::Hidden);
    CHECK(mission.session.kit().fullLockers[0]);
    CHECK_FALSE(mission.session.kit().carried);
}

TEST_CASE("a carried body can be put down again") {
    Mission mission(behindAGuard());
    takeDown(mission);
    mission.look(0.0f, 55.0f);
    mission.press();
    mission.look(90.0f, -55.0f);
    REQUIRE(mission.prompt() == Action::DropBody);
    mission.press();
    CHECK(mission.guard().condition() == ai::GuardCondition::Down);
    CHECK(glm::distance(mission.guard().capsule().feet, mission.session.player().feet()) < 1.0f);
}

TEST_CASE("a guard who sees a body in the light goes to search") {
    for (const bool lit : {true, false}) {
        world::Level level = openMission();
        level.guards = {standing("victim", {0, 0, 9.0f}, 0.0f),
                        standing("finder", {0, 0, 17.0f}, 180.0f)};
        if (lit) {
            addLamp(level, {0, 0, 9.0f});
        }
        game::SessionSettings settings = toolSettings();
        settings.guards.types.at("patrol").vision.closeAwareness = 0.0f;
        Mission mission(level, settings);
        // The finder would see the victim standing too; it is the lying body that matters.
        mission.select(Gadget::DartPistol);
        mission.fire();
        mission.wait(8.0f);
        REQUIRE(mission.guard(0).condition() == ai::GuardCondition::Down);
        CHECK(mission.guard(1).knowsBody(0) == lit);
        CHECK((mission.guard(1).state() == ai::AlertState::Searching) == lit);
    }
}

TEST_CASE("going back to a checkpoint gives back what was used") {
    world::Level level = behindAGuard();
    addLamp(level, {0, 0, -4});
    Mission mission(level);
    takeDown(mission);
    mission.select(Gadget::Coin);
    mission.fire();
    mission.wait(0.1f);
    CHECK(mission.count(Gadget::Coin) == 9);

    mission.session.restart();
    CHECK(mission.count(Gadget::Coin) == 10);
    CHECK(mission.session.kit().coins.empty());
    CHECK(mission.session.kit().selected == Gadget::Baton);
    CHECK(mission.guard().condition() == ai::GuardCondition::Awake);
}

TEST_CASE("a sleep grenade puts everyone near it to sleep, but not through a wall") {
    world::Level level = openMission();
    level.guards = {standing("ahead", {0, 0, 5}, 0.0f), standing("beside", {2, 0, 4}, 0.0f),
                    standing("far", {0, 0, 14}, 0.0f), standing("walled", {-3, 0, 4}, 0.0f)};
    level.boxes.push_back({"wall", {-2, 1.5f, 4}, {0.3f, 3, 5}, {}});
    game::SessionSettings settings = toolSettings();
    settings.loadout = {Gadget::SleepGrenade, Gadget::DartPistol, Gadget::Coin, Gadget::Lockpick};
    Mission mission(level, settings);
    CHECK(mission.count(Gadget::SleepGrenade) == 2);

    mission.select(Gadget::SleepGrenade);
    mission.look(0.0f, 20.0f); // at the floor, a few metres ahead
    mission.fire();
    mission.wait(2.5f);

    CHECK(mission.count(Gadget::SleepGrenade) == 1);
    CHECK(mission.noisesFrom(world::NoiseSource::Gas) == 1);
    CHECK(mission.firstNoise(world::NoiseSource::Gas)->radius == doctest::Approx(5.0f));
    CHECK(mission.guard(0).condition() == ai::GuardCondition::Down);
    CHECK(mission.guard(1).condition() == ai::GuardCondition::Down);
    CHECK(mission.guard(2).condition() == ai::GuardCondition::Awake);
    CHECK(mission.guard(3).condition() == ai::GuardCondition::Awake);
    CHECK(mission.session.health().value() == doctest::Approx(100.0f));

    mission.wait(2.0f); // the gas has gone
    CHECK(mission.session.world().gas().empty());
}

namespace {

world::GuardSpawn heavy(const char* id, const glm::vec3& at, float lookDegrees) {
    world::GuardSpawn spawn = standing(id, at, lookDegrees);
    spawn.type = "heavy";
    return spawn;
}

} // namespace

TEST_CASE("a heavy guard is slow, hears well, sees less and takes two doses") {
    const ai::GuardSettings settings = shippedGuards();
    const ai::GuardType& big = settings.types.at("heavy");
    const ai::GuardType& patrol = settings.types.at("patrol");

    CHECK(big.walkSpeed == doctest::Approx(2.0f));
    CHECK(big.vision.range == doctest::Approx(15.0f));
    CHECK(big.vision.fovDegrees == doctest::Approx(90.0f));
    CHECK(big.hearingSensitivity > patrol.hearingSensitivity);
    CHECK(big.dartsToSleep == 2);
    CHECK_FALSE(big.takedown);
    CHECK(patrol.dartsToSleep == 1);
    CHECK(patrol.takedown);
}

TEST_CASE("one dart leaves a heavy guard up and searching, and a second puts it to sleep") {
    world::Level level = openMission();
    level.guards = {heavy("h1", {0, 0, 9.0f}, 0.0f)}; // its back to the player
    Mission mission(level);
    mission.select(Gadget::DartPistol);
    mission.fire();
    CHECK(mission.session.hud().stillStandingMessage);
    mission.wait(0.2f);
    CHECK(mission.guard().doses() == 1);
    CHECK_FALSE(mission.guard().drugged());
    CHECK(mission.guard().state() == ai::AlertState::Searching);

    mission.wait(1.0f); // it comes to where the dart came from
    CHECK(mission.guard().capsule().feet.z < 8.0f);
    mission.fire();
    CHECK(mission.guard().drugged());
    mission.wait(1.1f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Down);
}

TEST_CASE("going back to a checkpoint takes back the dose a heavy guard had") {
    world::Level level = openMission();
    level.guards = {heavy("h1", {0, 0, 9.0f}, 0.0f)};
    Mission mission(level);
    mission.select(Gadget::DartPistol);
    mission.fire();
    REQUIRE(mission.guard().doses() == 1);

    mission.session.restart();
    CHECK(mission.guard().doses() == 0);
}

TEST_CASE("the baton does not take down a heavy guard, and says why") {
    world::Level level = openMission();
    level.guards = {heavy("h1", {0, 0, 1.0f}, 0.0f)};
    Mission mission(level);
    CHECK(mission.prompt() == Action::TooStrong);

    mission.press();
    mission.fire();
    mission.wait(1.6f);
    CHECK(mission.guard().condition() == ai::GuardCondition::Awake);
}

TEST_CASE("one cloud of sleep gas is one dose for a heavy guard") {
    world::Level level = openMission();
    level.guards = {heavy("h1", {0, 0, 5}, 0.0f), standing("g1", {2, 0, 4}, 0.0f)};
    game::SessionSettings settings = toolSettings();
    settings.loadout = {Gadget::SleepGrenade, Gadget::DartPistol, Gadget::Coin, Gadget::Lockpick};
    Mission mission(level, settings);

    mission.select(Gadget::SleepGrenade);
    mission.look(0.0f, 20.0f); // at the floor, a few metres ahead
    mission.fire();
    mission.wait(2.5f);
    CHECK(mission.guard(1).condition() == ai::GuardCondition::Down);
    CHECK(mission.guard(0).condition() == ai::GuardCondition::Awake);
    CHECK(mission.guard(0).doses() == 1); // though it stood in the cloud for a while

    mission.fire(); // the second grenade, at the same spot
    mission.wait(3.0f);
    CHECK(mission.guard(0).condition() == ai::GuardCondition::Down);
}
