#include "ai/guard_system.h"
#include "core/json_reader.h"
#include "game/awareness.h"

#include <doctest/doctest.h>

#include <glm/gtc/matrix_transform.hpp>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;

TEST_CASE("a guard has a ring only when aware, on screen and in sight") {
    std::vector<std::string> warnings;
    const auto settings = ai::parseGuardSettings(
        core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "guards.json"),
        "guards.json", warnings);

    world::Level level;
    level.boxes = {{"floor", {0, -0.15f, 0}, {100, 0.3f, 100}, world::Material::Concrete},
                   {"wall", {10, 1.5f, 0}, {0.3f, 3, 10}, world::Material::Concrete}};
    level.guards = {{"g1", "patrol", {0, 0, 0}, {{{0, 0, 0}, 1000.0f, 0.0f}},
                     world::RouteLoop::Loop}};
    std::ostringstream logged;
    core::Logger log(&logged);
    world::World world(level, 0.5f);
    ai::GuardSystem guards(level, settings, world, log);

    const game::MarkerSettings marker;
    const auto from = [&](const glm::vec3& eye, const glm::vec3& towards) {
        const glm::mat4 view = glm::lookAt(eye, towards, glm::vec3(0, 1, 0));
        const glm::mat4 projection = glm::perspective(1.2f, 16.0f / 9.0f, 0.05f, 200.0f);
        return game::awarenessMarkers(world, guards.guards(), eye, projection * view, marker,
                                      1.0f);
    };
    const glm::vec3 eye{0, 1.65f, 6};
    const glm::vec3 guard{0, 1.65f, 0};
    CHECK(from(eye, guard).empty()); // nothing to show

    const world::NoiseEvent noise{{0, 0, 3}, 8.0f, world::NoiseSource::Walk};
    guards.update(world, {{100, 0, 100}, 0.3f, 1.8f}, 9.81f, 1.0f / 60.0f,
                  {nullptr, {&noise, 1}, {}});

    const auto seen = from(eye, guard);
    REQUIRE(seen.size() == 1);
    CHECK(seen[0].attending);
    CHECK_FALSE(seen[0].detected);
    CHECK(seen[0].fill == 0.0f);
    CHECK(seen[0].position.x == doctest::Approx(0.5f));
    CHECK(seen[0].position.y < 0.5f); // above the middle: over the head

    CHECK(from(eye, {0, 1.65f, 12}).empty());        // facing away
    CHECK(from({20, 1.65f, 0}, guard).empty());      // behind the wall
    CHECK(from({0, 1.65f, 40}, guard).empty());      // too far
}
