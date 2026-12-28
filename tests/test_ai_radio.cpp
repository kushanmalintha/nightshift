// Supervisors: the type they inherit, their radio check-ins, and what a missed one leads to.
#include "ai/guard_system.h"
#include "core/json_reader.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

world::GuardSpawn stander(const std::string& id, const std::string& type, const glm::vec3& at) {
    return {id, type, at, {{at, 1000.0f, 0.0f}}, world::RouteLoop::Loop};
}

// A wide floor with a supervisor, a guard with a two-point round, and four others further
// and further from where that round starts.
world::Level station() {
    world::Level level = openLevel();
    level.guards = {
        stander("boss", "supervisor", {0, 0, 0}),
        {"gone", "patrol", {10, 0, 10}, {{{10, 0, 10}, 1000.0f, {}}, {{14, 0, 10}, 1000.0f, {}}},
         world::RouteLoop::Loop},
        stander("near", "patrol", {10, 0, 6}),
        stander("middle", "patrol", {2, 0, 10}),
        stander("far", "patrol", {-20, 0, -20}),
    };
    return level;
}

struct Watch {
    world::Level level;
    std::ostringstream logged;
    core::Logger log{&logged};
    world::World world;
    ai::GuardSystem guards;
    int checkIns = 0;
    int missing = 0;

    explicit Watch(world::Level from = station(), const ai::GuardSettings& settings =
                                                      shippedGuards())
        : level(std::move(from)), world(level, 0.5f), guards(level, settings, world, log) {}

    void run(float seconds) {
        const world::Capsule nobody{{25, 0, -25}, 0.3f, 1.8f};
        for (int i = 0; i < static_cast<int>(seconds / tick + 0.5f); ++i) {
            const ai::GuardReport report = guards.update(world, nobody, 9.81f, tick);
            checkIns += static_cast<int>(report.checkIns.size());
            missing += report.missing;
        }
    }

    ai::Guard& named(const std::string& id) {
        for (std::size_t i = 0; i < guards.guards().size(); ++i) {
            if (guards.guards()[i].id() == id) {
                return guards.guard(i);
            }
        }
        FAIL("no guard " << id);
        return guards.guard(0);
    }

    bool searching(const std::string& id) {
        return named(id).state() == ai::AlertState::Searching;
    }
};

} // namespace

TEST_CASE("a supervisor is a patrol guard who sees further, walks faster and has a radio") {
    const ai::GuardSettings settings = shippedGuards();
    const ai::GuardType& patrol = settings.types.at("patrol");
    const ai::GuardType& boss = settings.types.at("supervisor");

    CHECK(boss.vision.range == doctest::Approx(20.0f));
    CHECK(boss.vision.fovDegrees == doctest::Approx(110.0f));
    CHECK(boss.walkSpeed == doctest::Approx(3.0f));
    CHECK(boss.radioIntervalSeconds == doctest::Approx(30.0f));
    CHECK(patrol.radioIntervalSeconds == 0.0f);
    // The rest comes from the patrol guard.
    CHECK(boss.vision.unseenBelow == patrol.vision.unseenBelow);
    CHECK(boss.flashlight.range == patrol.flashlight.range);
    CHECK(boss.melee.damage == patrol.melee.damage);
    CHECK(settings.radio.responders == 3);
}

TEST_CASE("a type can only inherit from another guard type, and not in a circle") {
    const auto errorFor = [](const char* name, const char* base) {
        auto json = shippedJson("guards.json");
        json["types"][name]["inherits"] = base;
        std::vector<std::string> warnings;
        try {
            ai::parseGuardSettings(json, "guards.json", warnings);
        } catch (const core::ConfigError& error) {
            return std::string(error.what());
        }
        return std::string();
    };
    CHECK(errorFor("supervisor", "nobody") ==
          "guards.json: types.supervisor.inherits: no guard type of that name");
    CHECK(errorFor("supervisor", "camera") ==
          "guards.json: types.supervisor.inherits: no guard type of that name");
    CHECK(errorFor("patrol", "supervisor").find("goes round in a circle") != std::string::npos);
    CHECK(errorFor("supervisor", "supervisor").find("goes round in a circle") !=
          std::string::npos);
}

TEST_CASE("a supervisor checks in every thirty seconds") {
    Watch watch;
    watch.run(29.9f);
    CHECK(watch.checkIns == 0);
    watch.run(0.2f);
    CHECK(watch.checkIns == 1);
    watch.run(60.0f);
    CHECK(watch.checkIns == 3);
    CHECK(watch.missing == 0);
}

TEST_CASE("a knocked out guard is missed at the next check-in, and the nearest go to look") {
    Watch watch;
    watch.named("gone").knockOut();
    watch.run(29.0f);
    CHECK(watch.missing == 0);
    CHECK_FALSE(watch.searching("near"));

    watch.run(2.0f);
    CHECK(watch.missing == 1);
    CHECK(watch.searching("near"));
    CHECK(watch.searching("middle"));
    CHECK(watch.searching("boss"));
    CHECK_FALSE(watch.searching("far")); // only so many are sent
    // They look where that guard patrolled, a different spot each.
    const auto goal = [&watch](const char* id) { return *watch.named(id).attention(); };
    CHECK(goal("near").x == doctest::Approx(10.0f));
    CHECK(goal("middle").x == doctest::Approx(14.0f));

    watch.run(120.0f);
    CHECK(watch.missing == 1); // told once
    CHECK(watch.named("near").state() == ai::AlertState::Calm);
}

TEST_CASE("hiding the body does not keep a guard from being missed") {
    Watch watch;
    watch.named("gone").knockOut();
    watch.named("gone").hide();
    watch.run(31.0f);
    CHECK(watch.missing == 1);
    CHECK(watch.searching("near"));
}

TEST_CASE("with the supervisor down nobody checks in") {
    Watch watch;
    watch.named("boss").knockOut();
    watch.named("gone").knockOut();
    watch.run(95.0f);
    CHECK(watch.checkIns == 0);
    CHECK(watch.missing == 0);
    CHECK_FALSE(watch.searching("near"));
}

TEST_CASE("a second supervisor misses the first") {
    world::Level level = station();
    level.guards.push_back(stander("chief", "supervisor", {-6, 0, 0}));
    Watch watch(level);
    watch.named("boss").knockOut();
    watch.run(31.0f);
    CHECK(watch.checkIns == 1);
    CHECK(watch.missing == 1);
}

TEST_CASE("going back to a checkpoint puts the radio back too") {
    Watch watch;
    watch.run(20.0f);
    const ai::GuardSystem::Saved saved = watch.guards.save();

    watch.named("gone").knockOut();
    watch.run(15.0f);
    CHECK(watch.missing == 1);

    watch.guards.restore(saved);
    watch.checkIns = 0;
    watch.missing = 0;
    watch.run(9.0f);
    CHECK(watch.checkIns == 0);
    watch.named("gone").knockOut();
    watch.run(2.0f);
    CHECK(watch.checkIns == 1);
    CHECK(watch.missing == 1); // missed again, though it was once reported
}
