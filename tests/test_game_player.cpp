#include "core/json_reader.h"
#include "game/player.h"
#include "world/world.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace ns::game;
using ns::world::Aabb;

namespace {

constexpr float tick = 1.0f / 60.0f;

nlohmann::json shippedJson(const char* file) {
    return ns::core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / file);
}

PlayerConfig shippedConfig() {
    std::vector<std::string> warnings;
    auto config = parsePlayerConfig(shippedJson("player.json"), "data/player.json", warnings);
    CHECK(warnings.empty());
    return config;
}

const Aabb ground{{-50, -1, -50}, {50, 0, 50}};

void hold(Player& player, const PlayerInput& input, float seconds,
          std::span<const Aabb> solids) {
    for (int i = 0; i < static_cast<int>(seconds / tick + 0.5f); ++i) {
        player.update(input, solids, tick);
    }
}

float distanceAfterOneSecond(const PlayerInput& input) {
    Player player(shippedConfig(), {0, 0, 0}, 0.0f);
    hold(player, input, 1.0f, std::span(&ground, 1));
    return glm::length(glm::vec2(player.feet().x, player.feet().z));
}

} // namespace

TEST_CASE("movement speeds match data/player.json") {
    const PlayerConfig config = shippedConfig();
    const auto json = shippedJson("player.json");

    CHECK(distanceAfterOneSecond({1, 0, false, false, false}) ==
          doctest::Approx(json["walkSpeed"].get<float>()).epsilon(0.001));
    CHECK(distanceAfterOneSecond({1, 0, true, false, false}) ==
          doctest::Approx(json["runSpeed"].get<float>()).epsilon(0.001));
    CHECK(distanceAfterOneSecond({1, 0, true, true, false}) ==
          doctest::Approx(json["crouchSpeed"].get<float>()).epsilon(0.001));
    CHECK(distanceAfterOneSecond({1, 1, false, false, false}) ==
          doctest::Approx(config.walkSpeed).epsilon(0.001)); // diagonal
}

TEST_CASE("crouching lowers the body and the eyes") {
    const PlayerConfig config = shippedConfig();
    Player player(config, {0, 0, 0}, 0.0f);
    CHECK(player.eyePosition(1.0f).y == doctest::Approx(config.eyeHeightStanding));

    hold(player, {0, 0, false, true, false}, 0.5f, std::span(&ground, 1));
    CHECK(player.crouched());
    CHECK(player.capsule().height == config.heightCrouched);
    CHECK(player.eyePosition(1.0f).y == doctest::Approx(config.eyeHeightCrouched));

    hold(player, {}, 0.5f, std::span(&ground, 1));
    CHECK_FALSE(player.crouched());
    CHECK(player.eyePosition(1.0f).y == doctest::Approx(config.eyeHeightStanding));
}

TEST_CASE("the player cannot stand up in a low space") {
    // 1.3 m of headroom from z = 1 to z = 3.
    const std::vector<Aabb> solids{ground, {{-5, 1.3f, 1}, {5, 2.0f, 3}}};
    Player player(shippedConfig(), {0, 0, 0}, 0.0f);

    hold(player, {1, 0, false, false, false}, 1.0f, solids);
    CHECK(player.feet().z <= 0.71f); // too tall to walk in

    hold(player, {1, 0, false, true, false}, 0.8f, solids);
    CHECK(player.feet().z > 1.5f);
    CHECK(player.feet().z < 2.6f);

    hold(player, {}, 1.0f, solids); // lets go of crouch under the obstacle
    CHECK(player.crouched());

    hold(player, {1, 0, false, false, false}, 1.5f, solids);
    CHECK_FALSE(player.crouched());
    CHECK(player.feet().z > 3.3f);
}

TEST_CASE("jumping needs ground under the feet and a standing player") {
    const std::span<const Aabb> floor(&ground, 1);
    Player player(shippedConfig(), {0, 0, 0}, 0.0f);

    player.update({0, 0, false, false, true}, floor, tick);
    CHECK_FALSE(player.onGround());
    hold(player, {}, 0.2f, floor);
    const float height = player.feet().y;
    player.update({0, 0, false, false, true}, floor, tick); // no double jump
    CHECK(player.feet().y - height < 0.05f);

    hold(player, {}, 1.5f, floor);
    player.update({0, 0, false, true, true}, floor, tick); // crouched
    CHECK(player.onGround());
}

TEST_CASE("player config rejects missing and impossible values") {
    std::vector<std::string> warnings;

    auto missing = shippedJson("player.json");
    missing.erase("walkSpeed");
    CHECK_THROWS_WITH_AS(parsePlayerConfig(missing, "player.json", warnings),
                         "player.json: walkSpeed: missing required field", ns::core::ConfigError);

    auto wrong = shippedJson("player.json");
    wrong["heightCrouched"] = 0.5;
    CHECK_THROWS_AS(parsePlayerConfig(wrong, "player.json", warnings), ns::core::ConfigError);
}

TEST_CASE("walkthrough of the greybox: duct, locked door and office door") {
    std::vector<std::string> warnings;
    const auto level = ns::world::parseLevel(shippedJson("missions/greybox.json"),
                                             "greybox.json", warnings);
    const PlayerConfig config = shippedConfig();
    ns::world::World world(level, config.doorOpenSeconds);
    const auto step = [&](Player& player, const PlayerInput& input, float seconds) {
        for (int i = 0; i < static_cast<int>(seconds / tick + 0.5f); ++i) {
            player.update(input, world.solids(), tick);
            world.update(tick, player.capsule());
        }
    };

    // Along the corridor from the start: the duct stops a standing player.
    const auto& start = level.entryPoints.front();
    Player player(config, start.position, start.facingDegrees);
    step(player, {1, 0, false, false, false}, 8.0f);
    CHECK(player.feet().x == doctest::Approx(9.1f).epsilon(0.01));
    CHECK(player.feet().y == doctest::Approx(0.0f));

    // Crouched it passes, as far as the locked door.
    step(player, {1, 0, false, true, false}, 3.0f);
    CHECK(player.feet().x == doctest::Approx(11.625f).epsilon(0.01));
    step(player, {}, 0.5f);
    CHECK_FALSE(player.crouched());

    // The office door: shut, then opened.
    Player visitor(config, {1, 0, 0}, 0.0f); // facing +Z
    step(visitor, {1, 0, false, false, false}, 2.0f);
    CHECK(visitor.feet().z < 1.2f);
    const auto door =
        world.doorInView(visitor.eyePosition(1.0f), visitor.look().direction(), 2.0f);
    REQUIRE(door.has_value());
    CHECK(world.door(*door).id == "d_office");
    world.useDoor(*door);
    step(visitor, {}, 1.0f);
    step(visitor, {1, 0, false, false, false}, 1.0f);
    CHECK(visitor.feet().z > 3.0f);
}
