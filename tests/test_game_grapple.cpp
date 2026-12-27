// The grappling hook, and the gadgets Mission 2 brings, used in a mission.
#include "game/grapple.h"
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>

using namespace ns;
using namespace ns::test;

namespace {

constexpr float radius = 0.3f;
constexpr float crouched = 1.15f;

// A platform 4 m up, five metres ahead, with a ring over its near edge.
world::Level ledge() {
    world::Level level = openLevel();
    level.guards.clear();
    level.boxes.push_back({"platform", {0, 3.85f, 8}, {4, 0.3f, 6}, world::Material::Metal});
    level.anchors = {{"a1", {0, 4.6f, 5.4f}, {0, 4.0f, 6.0f}}};
    level.entryPoints = {{"e1", "start", {0, 0, 1}, 0.0f}};
    return level;
}

std::optional<game::GrappleShot> aim(const world::Level& level, const glm::vec3& feet,
                                     const glm::vec3& direction) {
    const world::World world(level, 0.5f);
    return game::grappleShot(world, level.anchors, feet + glm::vec3(0, 1.65f, 0), direction,
                             {feet, radius, crouched}, shippedGadgets().grapple);
}

glm::vec3 towards(const glm::vec3& feet, const glm::vec3& point) {
    return glm::normalize(point - feet - glm::vec3(0, 1.65f, 0));
}

struct Mission {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;

    static game::SessionSettings settings(game::Loadout loadout) {
        game::SessionSettings settings;
        settings.player = shippedPlayer();
        settings.noise = shippedNoise();
        settings.guards = shippedGuards();
        settings.gadgets = shippedGadgets();
        settings.loadout = loadout;
        return settings;
    }
    Mission(const world::Level& level, game::Loadout loadout)
        : session(level, settings(loadout), log) {}

    // Turns by this much to the right and upwards.
    void look(float yaw, float pitch) {
        session.turn({70.0f, 1.0f, false, 89.0f, 1.0f, 1.0f}, yaw, -pitch);
    }
    void tick(bool fire = false, std::optional<game::Gadget> select = std::nullopt) {
        session.tick({game::PlayerInput{}, false, false, fire, select}, test::tick);
    }
    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(std::lround(seconds / test::tick)); ++i) {
            tick();
        }
    }
};

constexpr game::Loadout tools{game::Gadget::Grapple, game::Gadget::SmokeBomb,
                              game::Gadget::Jammer, game::Gadget::Coin};

// The angle up from the eye of ledge()'s entry to its ring.
float pitchToRing() {
    return glm::degrees(std::atan2(4.6f - 1.65f, 5.4f - 1.0f));
}

} // namespace

TEST_CASE("the hook takes the ring aimed at, up and over to its landing") {
    const world::Level level = ledge();
    const glm::vec3 feet{0, 0, 1};
    const auto shot = aim(level, feet, towards(feet, level.anchors[0].position));
    REQUIRE(shot.has_value());
    CHECK(shot->anchor == 0);
    REQUIRE(shot->path.size() == 4);
    CHECK(shot->path.front() == feet);
    CHECK(shot->path.back() == level.anchors[0].land);
    CHECK(shot->path[1].y > 4.0f);
}

TEST_CASE("the hook is not offered out of range, off aim or with the way blocked") {
    world::Level level = ledge();
    const glm::vec3 feet{0, 0, 1};
    const glm::vec3 ring = level.anchors[0].position;
    CHECK_FALSE(aim(level, feet, {0, 0, 1}).has_value());
    const glm::vec3 far{0, 0, -15};
    CHECK_FALSE(aim(level, far, towards(far, ring)).has_value());
    // Under the platform the ring is hidden, and the rope would go through the floor.
    const glm::vec3 under{0, 0, 7};
    CHECK_FALSE(aim(level, under, towards(under, ring)).has_value());

    level.boxes.push_back({"roof", {0, 3.0f, 1}, {3, 0.2f, 3}, world::Material::Metal});
    CHECK_FALSE(aim(level, feet, towards(feet, ring)).has_value());
}

TEST_CASE("a path is followed by distance along it") {
    const std::vector<glm::vec3> path{{0, 0, 0}, {0, 2, 0}, {0, 2, 3}};
    CHECK(game::pathLength(path) == doctest::Approx(5.0f));
    CHECK(game::alongPath(path, 1.0f).y == doctest::Approx(1.0f));
    CHECK(game::alongPath(path, 3.5f).z == doctest::Approx(1.5f));
    CHECK(game::alongPath(path, 99.0f).z == doctest::Approx(3.0f));
}

TEST_CASE("firing the hook pulls the player onto the ledge, unhurt, and it then cools down") {
    Mission mission(ledge(), tools);
    CHECK_FALSE(mission.session.grappleAim().has_value());
    mission.look(0, pitchToRing());
    REQUIRE(mission.session.grappleAim().has_value());
    CHECK(mission.session.hud().grappleReady);

    mission.tick(true);
    CHECK(mission.session.kit().pull.has_value());
    CHECK_FALSE(mission.session.noises().empty()); // the shot is heard
    mission.run(2.0f);

    CHECK_FALSE(mission.session.kit().pull.has_value());
    CHECK(mission.session.player().feet().y == doctest::Approx(4.0f).epsilon(0.01));
    CHECK(mission.session.player().feet().z == doctest::Approx(6.0f).epsilon(0.01));
    CHECK(mission.session.player().onGround());
    CHECK(mission.session.health().value() == shippedPlayer().health);
    CHECK(mission.session.hud().cooldown > 0.0f);
    CHECK_FALSE(mission.session.grappleAim().has_value());
}

TEST_CASE("a smoke bomb bursts where it lands, is heard, and there are only two") {
    Mission mission(ledge(), tools);
    mission.look(0, -30.0f);
    mission.tick(false, game::Gadget::SmokeBomb);
    mission.tick(true);
    CHECK(mission.session.kit().bombs.size() == 1);
    mission.run(1.0f);
    REQUIRE(mission.session.world().smoke().size() == 1);
    CHECK(mission.session.world().smoke()[0].radius == doctest::Approx(4.0f));

    mission.tick(true);
    mission.run(1.5f);
    mission.tick(true);
    CHECK(mission.session.kit().bombs.empty()); // none left
    CHECK(mission.session.kit().inventory.count(game::Gadget::SmokeBomb) == 0);
}

TEST_CASE("standing in smoke dims the view and the jammer counts down") {
    Mission mission(ledge(), tools);
    mission.look(0, -89.0f); // at the feet
    mission.tick(false, game::Gadget::SmokeBomb);
    mission.tick(true);
    mission.run(1.0f);
    CHECK(mission.session.hud().smoke > 0.5f);

    mission.tick(false, game::Gadget::Jammer);
    mission.tick(true);
    CHECK(mission.session.hud().jamSeconds > 14.0f);
    mission.run(16.0f);
    CHECK(mission.session.hud().jamSeconds == 0.0f);
    CHECK(mission.session.hud().smoke == 0.0f);
}

TEST_CASE("one gadget cooling down does not hold up another") {
    Mission mission(ledge(), tools);
    mission.look(0, pitchToRing());
    mission.tick(true);
    mission.run(2.0f);
    mission.tick(false, game::Gadget::Coin);
    mission.tick(true);
    CHECK(mission.session.kit().coins.size() == 1);
}
