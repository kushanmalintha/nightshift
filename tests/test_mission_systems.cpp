// The things Mission 1 adds: more than one floor, guards that pass each other, cameras,
// objectives, keycards, lifts, lockers and finishing.
#include "ai/pathfinding.h"
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

const world::NavSettings bodySize{0.5f, 0.3f, 1.8f, 0.3f};
const ai::DoorFilter anyDoor = [](std::size_t) { return true; };

// Ten steps up to a platform 2.5 m up, with room to walk under it.
std::vector<world::Box> twoStoreys() {
    std::vector<world::Box> boxes{
        {"floor", {0, -0.15f, 0}, {24, 0.3f, 12}, world::Material::Concrete},
        {"upper", {6.25f, 2.35f, 0}, {5.5f, 0.3f, 8}, world::Material::Concrete}};
    for (int i = 0; i < 10; ++i) {
        const float top = 0.25f * static_cast<float>(i + 1);
        boxes.push_back({"step", {0.175f + 0.35f * static_cast<float>(i), top / 2.0f, 0},
                         {0.35f, top, 1.6f}, world::Material::Concrete});
    }
    return boxes;
}

std::vector<world::Aabb> solidsOf(const std::vector<world::Box>& boxes) {
    std::vector<world::Aabb> solids;
    for (const world::Box& box : boxes) {
        solids.push_back(world::Aabb::fromCenter(box.center, box.size));
    }
    return solids;
}

world::GuardSpawn walking(const char* id, const glm::vec3& from, const glm::vec3& to,
                          float wait) {
    return {id, "patrol", from, {{from, 0.0f, std::nullopt}, {to, wait, std::nullopt}},
            world::RouteLoop::PingPong};
}

world::GuardSpawn standing(const char* id, const glm::vec3& at, float lookDegrees) {
    return {id, "patrol", at, {{at, 1000.0f, lookDegrees}}, world::RouteLoop::Loop};
}

game::SessionSettings shippedSession() {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    return settings;
}

struct Played {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;

    explicit Played(const world::Level& level,
                    const game::SessionSettings& settings = shippedSession())
        : session(level, settings, log) {}

    void tick(const game::PlayerInput& input = {}, bool use = false) {
        session.tick({input, use, use, false, std::nullopt}, test::tick);
    }
    void press() { tick({}, true); }
    void run(float seconds, const game::PlayerInput& input = {}) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / test::tick)); ++i) {
            tick(input);
        }
    }
    game::Action prompt() const { return session.interaction().action; }
};

// An open floor where the player starts at the origin, facing +Z.
world::Level openMission() {
    world::Level level = openLevel();
    level.guards.clear();
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    return level;
}

const float eyes = shippedPlayer().eyeHeightStanding;

} // namespace

TEST_CASE("a grid has a cell for every floor in a column, and stairs join them") {
    const auto solids = solidsOf(twoStoreys());
    const world::NavGrid grid(solids, {}, 0.0f, bodySize);

    const auto below = grid.cellAt({6, 0, 2});
    const auto above = grid.cellAt({6, 2.5f, 2});
    REQUIRE(below);
    REQUIRE(above);
    CHECK(*below != *above);
    CHECK(grid.center(*above).y == doctest::Approx(2.5f));

    const auto path = ai::findPath(grid, {6, 0, 0}, {6, 2.5f, 0}, anyDoor);
    REQUIRE(path);
    CHECK(path->back().y == doctest::Approx(2.5f));
    // Round by the foot of the stairs: there is no other way up.
    CHECK(std::any_of(path->begin(), path->end(),
                      [](const glm::vec3& point) { return point.x < 0.5f; }));
}

TEST_CASE("seeds drop the places that cannot be walked to") {
    auto boxes = twoStoreys();
    boxes.push_back({"shelf", {-8, 2.0f, 0}, {3, 0.2f, 3}, world::Material::Concrete});
    const auto solids = solidsOf(boxes);
    const std::vector<glm::vec3> seeds{{-4, 0, 0}};
    const world::NavGrid grid(solids, {}, 0.0f, bodySize, seeds);

    CHECK_FALSE(grid.cellAt({-8, 2.1f, 0}).has_value());
    CHECK(grid.cellAt({6, 2.5f, 0}).has_value());
}

TEST_CASE("a guard walks its route from one floor to another") {
    world::Level level = openLevel();
    level.boxes = twoStoreys();
    level.guards = {walking("g1", {-4, 0, 0}, {6, 2.5f, 0}, 1000.0f)};
    Scene scene(level);

    scene.run(30.0f);

    CHECK(scene.guard().capsule().feet.y == doctest::Approx(2.5f));
    CHECK(scene.guard().capsule().feet.x == doctest::Approx(6.0f).epsilon(0.1));
    CHECK(scene.logged.str().find("no way") == std::string::npos);
}

TEST_CASE("two guards meeting head on get past each other without overlapping") {
    world::Level level = openLevel();
    level.guards = {walking("g1", {-5, 0, 0}, {5, 0, 0}, 1000.0f),
                    walking("g2", {5, 0, 0}, {-5, 0, 0}, 1000.0f)};
    Scene scene(level);
    const float both = 2.0f * scene.guard().capsule().radius;

    float nearest = 100.0f;
    for (int i = 0; i < 20 * 60; ++i) {
        scene.step();
        const glm::vec3 between = scene.guards.guards()[1].capsule().feet -
                                  scene.guards.guards()[0].capsule().feet;
        nearest = std::min(nearest, std::hypot(between.x, between.z));
    }

    CHECK(nearest > both - 0.05f);
    CHECK(scene.guards.guards()[0].capsule().feet.x == doctest::Approx(5.0f).epsilon(0.05));
    CHECK(scene.guards.guards()[1].capsule().feet.x == doctest::Approx(-5.0f).epsilon(0.05));
}

TEST_CASE("a camera makes out a lit player, raises the alarm and calls guards") {
    world::Level level = openLevel();
    level.guards = {standing("g1", {10, 0, -8}, 90.0f)};
    level.cameras = {{"cam", {0, 3.0f, -5.0f}, 0.0f}};
    addLamp(level, {0, 0, 2});
    Scene scene(level);
    scene.feet = {0, 0, 2};

    float seconds = 0.0f;
    while (!scene.guards.cameras()[0].alarmed() && seconds < 15.0f) {
        scene.step();
        seconds += tick;
    }

    CHECK(scene.guards.cameras()[0].alarmed());
    scene.run(0.5f);
    CHECK(scene.guard().state() != ai::AlertState::Calm);

    scene.guards.disableCamera(0);
    CHECK_FALSE(scene.guards.cameras()[0].alarmed());
    scene.run(5.0f);
    CHECK_FALSE(scene.guards.cameras()[0].alarmed());
}

TEST_CASE("a camera does not make out a player in the dark") {
    world::Level level = openLevel();
    level.guards.clear();
    level.cameras = {{"cam", {0, 3.0f, -5.0f}, 0.0f}};
    Scene scene(level);
    scene.feet = {0, 0, 2};
    scene.crouched = true;

    scene.run(20.0f);

    CHECK_FALSE(scene.guards.cameras()[0].alarmed());
}

namespace {

// Reach the far side, take the core from there, and leave by the start.
world::Level errand() {
    world::Level level = openMission();
    level.zones = {{"far", {-2, -1, 8}, {2, 3, 12}}, {"exit", {-1, -1, -1}, {1, 3, 1}}};
    level.items = {{"core", world::ItemType::Target, "core", {0, eyes, 10.8f}, 0, ""},
                   {"cash", world::ItemType::Loot, "cash", {20, eyes, 20}, 300, ""}};
    level.objectives = {{"reach", world::ObjectiveType::ReachArea, "Reach", {0}},
                        {"take", world::ObjectiveType::Collect, "Take", {}, 0},
                        {"out", world::ObjectiveType::Escape, "Leave", {1}}};
    level.optionals = {{"unseen", world::ObjectiveType::NeverDetected, "Unseen", {}, 0, 2000},
                       {"gentle", world::ObjectiveType::NoHarm, "Gentle", {}, 0, 1000},
                       {"only", world::ObjectiveType::CollectOnly, "Only", {}, 0, 500}};
    return level;
}

} // namespace

TEST_CASE("escaping counts only when everything else is done, and settles the optionals") {
    const world::Level level = errand();
    game::Mission mission(level);

    mission.update({0, 0, 0}, 0.1f); // already at the exit
    CHECK_FALSE(mission.complete());
    CHECK(mission.current() == std::size_t{0});

    mission.update({0, 0, 10}, 0.1f);
    mission.took(0);
    CHECK(mission.current() == std::size_t{2});
    CHECK_FALSE(mission.complete());

    mission.update({0, 0, 0}, 0.1f);
    CHECK(mission.complete());
    for (const game::ObjectiveState& state : mission.optionalStates()) {
        CHECK(state.done);
        CHECK_FALSE(state.failed);
    }
}

TEST_CASE("each optional goal can be lost") {
    const world::Level level = errand();
    game::Mission mission(level);

    mission.detected();
    CHECK(mission.optionalStates()[0].failed);
    CHECK_FALSE(mission.optionalStates()[1].failed);
    mission.guardDown();
    CHECK(mission.optionalStates()[1].failed);
    mission.took(1);
    CHECK(mission.optionalStates()[2].failed);
    CHECK(mission.lootValue() == 300);

    mission.update({0, 0, 10}, 0.1f);
    mission.took(0);
    mission.update({0, 0, 0}, 0.1f);
    REQUIRE(mission.complete());
    for (const game::ObjectiveState& state : mission.optionalStates()) {
        CHECK_FALSE(state.done);
    }
}

TEST_CASE("a mission is played from start to finish") {
    Played played(errand());
    CHECK(played.session.hud().objectives.size() == 6);

    int ticks = 0;
    while (played.prompt() != game::Action::TakeItem) {
        played.tick({1.0f}); // forward, to the far side
        REQUIRE(++ticks < 600);
    }
    REQUIRE(played.session.mission().primaryStates()[0].done);
    CHECK(played.session.hud().promptDetail == "core");
    played.press();
    CHECK(played.session.mission().primaryStates()[1].done);
    CHECK(played.prompt() != game::Action::TakeItem);

    ticks = 0;
    while (!played.session.complete()) {
        played.tick({-1.0f});
        REQUIRE(++ticks < 1200);
    }
    const float seconds = played.session.missionSeconds();
    played.run(1.0f);
    CHECK(played.session.missionSeconds() == seconds); // over is over
}

TEST_CASE("a keycard opens the door that names it, and going back takes it away again") {
    world::Level level = openMission();
    addDoor(level, 3.0f, true);
    level.doors[0].keycard = "vault";
    level.items = {{"card", world::ItemType::Keycard, "keycard", {0, eyes, 1.0f}, 0, "vault"}};
    Played played(level);

    REQUIRE(played.prompt() == game::Action::TakeItem);
    played.press();
    played.run(1.0f, {1.0f});
    REQUIRE(played.prompt() == game::Action::UseKeycard);
    played.press();
    played.run(2.0f);
    CHECK(played.session.world().doorState(0) == world::DoorState::Open);

    played.session.restart();
    CHECK(played.session.kit().keycards.empty());
    CHECK(played.session.world().locked(0));
    CHECK(played.prompt() == game::Action::TakeItem);
}

TEST_CASE("an entry point sets where the player starts and what they carry") {
    world::Level level = openMission();
    level.entryPoints.push_back({"e2", "side", {5, 0, 5}, 90.0f});
    level.entryPoints.back().grants = {"vault"};
    game::SessionSettings settings = shippedSession();
    settings.entry = 1;
    settings.loadout = {game::Gadget::DartPistol, game::Gadget::Coin, game::Gadget::Lockpick,
                        game::Gadget::Grapple};
    Played played(level, settings);

    CHECK(played.session.player().feet().x == doctest::Approx(5.0f));
    CHECK(played.session.kit().keycards == std::vector<std::string>{"vault"});
    CHECK(played.session.kit().selected == game::Gadget::DartPistol);
    CHECK_FALSE(played.session.carries(game::Gadget::Baton));

    played.session.tick({game::PlayerInput{}, false, false, false, game::Gadget::Baton}, tick);
    CHECK(played.session.kit().selected == game::Gadget::DartPistol); // not taken along
    const auto hud = played.session.hud();
    CHECK(hud.slots == settings.loadout);
    CHECK(hud.gadgets[3] == -1); // the hook is not counted
}

TEST_CASE("a lift takes the player to another floor and is heard there, until lockdown") {
    world::Level level = openMission();
    level.lifts = {{"lift", {0, eyes, 1.0f}, {8, 0, 8}, 180.0f, "Roof"}};
    Played played(level);

    REQUIRE(played.prompt() == game::Action::RideLift);
    CHECK(played.session.hud().promptDetail == "Roof");
    played.press();

    CHECK(played.session.player().feet().x == doctest::Approx(8.0f));
    CHECK(played.session.player().look().yawDegrees() == doctest::Approx(180.0f));
    CHECK(std::any_of(played.session.noises().begin(), played.session.noises().end(),
                      [](const world::NoiseEvent& noise) {
                          return noise.source == world::NoiseSource::Lift;
                      }));
}

TEST_CASE("a player in a locker is neither seen nor heard, and comes out where they were") {
    world::Level level = openMission();
    level.lockers = {{"locker", {0, 0, 1.3f}, {0.9f, 2.0f, 0.6f}}};
    level.boxes.push_back({"locker", {0, 1.0f, 1.3f}, {0.9f, 2.0f, 0.6f}, world::Material::Metal});
    addLamp(level, {0, 0, 0});
    // Comes to look from the far side a little later.
    level.guards = {standing("g1", {0, 0, -6}, 180.0f)};
    Played played(level);

    REQUIRE(played.prompt() == game::Action::HideSelf);
    played.press();
    REQUIRE(played.session.hiding());
    CHECK(played.session.visibility() == 0.0f);
    CHECK(played.session.hud().hiding);
    CHECK(played.prompt() == game::Action::LeaveLocker);

    played.run(1.0f, {1.0f, 0.0f, true}); // running on the spot is not running
    CHECK(played.session.noises().empty());
    CHECK(played.session.player().feet().z == doctest::Approx(1.3f));

    played.press();
    CHECK_FALSE(played.session.hiding());
    CHECK(played.session.player().feet().z == doctest::Approx(0.0f));
}

TEST_CASE("a locker says it cannot be used while a guard is looking") {
    world::Level level = openMission();
    level.lockers = {{"locker", {0, 0, 1.3f}, {0.9f, 2.0f, 0.6f}}};
    level.boxes.push_back({"locker", {0, 1.0f, 1.3f}, {0.9f, 2.0f, 0.6f}, world::Material::Metal});
    addLamp(level, {0, 0, 0});
    // In front of the player, looking back at them.
    level.guards = {standing("g1", {3, 0, -2}, 56.0f)};
    Played played(level);

    REQUIRE(played.prompt() == game::Action::HideSelf); // not yet seen
    int ticks = 0;
    while (played.prompt() != game::Action::Watched) {
        played.tick();
        REQUIRE(++ticks < 10 * 60);
    }
    played.press();
    CHECK_FALSE(played.session.hiding());
}

TEST_CASE("a terminal turns a camera off") {
    world::Level level = openMission();
    level.cameras = {{"cam", {20, 3, 20}, 0.0f}};
    level.terminals = {{"t", {0, eyes, 1.0f}, 0, 0.5f, world::TerminalAction::DisableCamera, 0}};
    Played played(level);

    REQUIRE(played.prompt() == game::Action::HackTerminal);
    for (int i = 0; i < 40; ++i) {
        played.session.tick({game::PlayerInput{}, i == 0, true, false, std::nullopt}, tick);
    }
    CHECK(played.session.guards().cameras()[0].disabled());
}

TEST_CASE("a camera's alarm counts as being detected and can lock the building down") {
    world::Level level = openMission();
    level.cameras = {{"cam", {0, 3.0f, 6.0f}, 180.0f}};
    level.optionals = {{"unseen", world::ObjectiveType::NeverDetected, "Unseen", {}, 0, 1}};
    addLamp(level, {0, 0, 0});
    Played played(level);

    int ticks = 0;
    while (!played.session.alarm().ringing()) {
        played.tick();
        REQUIRE(++ticks < 15 * 60);
    }
    CHECK(played.session.mission().everDetected());
    CHECK(played.session.mission().optionalStates()[0].failed);
}

TEST_CASE("the minimap shows the walls of the player's floor and only guards seen or heard") {
    world::Level level = openMission();
    level.floors = {{"low", "G", 0.0f}, {"high", "1", 4.0f}};
    level.boxes.push_back({"wall", {0, 1.5f, -3}, {20, 3, 0.3f}, world::Material::Concrete});
    level.guards = {standing("seen", {1, 0, 6}, 0.0f), standing("hidden", {0, 0, -20}, 180.0f)};
    Played played(level);
    played.run(0.5f);

    const game::MapState map = played.session.hud().map;
    REQUIRE(map.shown);
    CHECK(map.floorLabel == "G");
    CHECK(map.walls.size() == 1);
    REQUIRE(map.guards.size() == 1);
    CHECK(map.guards[0].cone);
    // +Z is up the map and +X to its left.
    CHECK(map.guards[0].position.y < map.player.y);
    CHECK(map.guards[0].position.x < map.player.x);
}
