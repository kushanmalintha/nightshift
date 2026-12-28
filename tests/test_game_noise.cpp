#include "core/json_reader.h"
#include "game/noise.h"
#include "game/player.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

using namespace ns::game;
using ns::world::Material;

namespace {

nlohmann::json shippedJson(const char* file) {
    return ns::core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / file);
}

NoiseSettings shippedNoise() {
    std::vector<std::string> warnings;
    auto noise = parseNoiseSettings(shippedJson("noise.json"), "data/noise.json", warnings);
    CHECK(warnings.empty());
    return noise;
}

} // namespace

TEST_CASE("movement noise follows the action and the floor") {
    const NoiseSettings noise = shippedNoise();
    const auto loudness = [&](Movement movement, Material surface) {
        return movementNoise(noise, movement, surface);
    };
    const Movement still{};
    const Movement walking{true, false, false, true, false};
    const Movement running{true, false, true, true, false};
    const Movement sneaking{true, true, false, true, false};
    const Movement falling{true, false, false, false, false};
    const Movement landing{false, false, false, true, true};

    CHECK(loudness(still, Material::Concrete) == 0.0f);
    CHECK(loudness(sneaking, Material::Concrete) == doctest::Approx(3.0f));
    CHECK(loudness(walking, Material::Concrete) == doctest::Approx(8.0f));
    CHECK(loudness(running, Material::Concrete) == doctest::Approx(18.0f));
    CHECK(loudness(landing, Material::Concrete) == doctest::Approx(14.0f));
    CHECK(loudness(falling, Material::Concrete) == 0.0f);
    CHECK(loudness(walking, Material::Metal) == doctest::Approx(12.0f));
    CHECK(loudness(walking, Material::Carpet) == doctest::Approx(4.0f));
    CHECK(movementNoise(noise, walking, std::nullopt) == doctest::Approx(8.0f));
}

TEST_CASE("the player reports moving, running and landing") {
    std::vector<std::string> warnings;
    const PlayerConfig config =
        parsePlayerConfig(shippedJson("player.json"), "data/player.json", warnings);
    constexpr float tick = 1.0f / 60.0f;
    const std::vector<ns::world::Aabb> solids{{{-50, -1, -50}, {50, 0, 50}},
                                              {{-5, 0, 1}, {5, 3, 2}}}; // a wall ahead
    Player player(config, {0, 0, 0}, 0.0f);

    player.update({}, solids, tick);
    CHECK_FALSE(player.moving());

    player.update({1, 0, true, false, false}, solids, tick);
    CHECK(player.moving());
    CHECK(player.running());

    for (int i = 0; i < 60; ++i) {
        player.update({1, 0, true, false, false}, solids, tick);
    }
    CHECK_FALSE(player.moving()); // pressed against the wall
    CHECK_FALSE(player.running());

    player.update({0, 0, false, false, true}, solids, tick);
    CHECK(player.moving()); // in the air
    int landings = 0;
    for (int i = 0; i < 120; ++i) {
        player.update({}, solids, tick);
        landings += player.landed() ? 1 : 0;
    }
    CHECK(landings == 1);
    CHECK_FALSE(player.moving());
}

TEST_CASE("a movement that can be heard makes a noise event") {
    const Movement running{true, false, true, true, false};
    const auto event = movementEvent(running, 18.0f, {1, 0, 2});
    REQUIRE(event);
    CHECK(event->source == ns::world::NoiseSource::Run);
    CHECK(event->radius == 18.0f);
    CHECK(event->position.z == 2.0f);
    CHECK(movementEvent({false, false, false, true, true}, 14.0f, {})->source ==
          ns::world::NoiseSource::Landing);
    CHECK_FALSE(movementEvent({}, 0.0f, {}));
    CHECK(shippedNoise().coin == doctest::Approx(12.0f));
    CHECK(shippedNoise().sound.closedDoorMultiplier == doctest::Approx(0.4f));
}

TEST_CASE("a polished floor sounds no louder and no softer than concrete") {
    const NoiseSettings noise = shippedNoise();
    const Movement walking{true, false, false, true, false};
    CHECK(movementNoise(noise, walking, Material::Polished) ==
          doctest::Approx(movementNoise(noise, walking, Material::Concrete)));
}
