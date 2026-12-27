#include "core/json_reader.h"
#include "ui/hud.h"
#include "ui/hud_config.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

using namespace ns::ui;

namespace {

nlohmann::json shippedJson() {
    return ns::core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" /
                                  "hud.json");
}

HudConfig shippedHud() {
    std::vector<std::string> warnings;
    auto config = parseHudConfig(shippedJson(), "data/hud.json", warnings);
    CHECK(warnings.empty());
    return config;
}

} // namespace

TEST_CASE("meter bands match the UI specification") {
    const HudConfig config = shippedHud();
    CHECK(bandFor(0.0f, config) == Band::InShadow);
    CHECK(bandFor(33.0f, config) == Band::InShadow);
    CHECK(bandFor(34.0f, config) == Band::Dim);
    CHECK(bandFor(66.0f, config) == Band::Dim);
    CHECK(bandFor(67.0f, config) == Band::Lit);
    CHECK(bandFor(100.0f, config) == Band::Lit);
    CHECK(bandFor(66.6f, config) == Band::Lit); // shown as 67
    CHECK(bandName(Band::InShadow) == "IN SHADOW");
}

TEST_CASE("noise bars match the UI specification") {
    const HudConfig config = shippedHud();
    CHECK(noiseBars(0.0f, config) == 1);
    CHECK(noiseBars(1.0f, config) == 1);
    CHECK(noiseBars(3.0f, config) == 2);
    CHECK(noiseBars(8.0f, config) == 3);
    CHECK(noiseBars(14.0f, config) == 4);
    CHECK(noiseBars(18.0f, config) == 5);
    CHECK(noiseName(2) == "LOW");
    CHECK(noiseName(3) == "MEDIUM");
    CHECK(noiseName(5) == "HIGH");
}

TEST_CASE("the HUD config rejects a bad colour") {
    auto json = shippedJson();
    json["colours"]["accent"] = "blue";
    std::vector<std::string> warnings;
    CHECK_THROWS_AS(parseHudConfig(json, "hud.json", warnings), ns::core::ConfigError);
}

TEST_CASE("the meter panel stays in the bottom left corner at any size") {
    const HudConfig config = shippedHud();
    for (const auto& [width, height] : {std::pair{1280, 720}, {1920, 1080}, {3440, 1440}}) {
        ns::render::Canvas canvas;
        drawHud(canvas, {100.0f, 18.0f, ns::game::Stance::Crouching}, config, width, height);
        REQUIRE_FALSE(canvas.vertices().empty());

        const float scale = static_cast<float>(height) / 900.0f;
        for (const auto& vertex : canvas.vertices()) {
            CHECK(vertex.position.x >= 31.0f * scale);
            CHECK(vertex.position.x <= 453.0f * scale);
            CHECK(vertex.position.y >= static_cast<float>(height) - 217.0f * scale);
            CHECK(vertex.position.y <= static_cast<float>(height) - 31.0f * scale);
        }
    }
}
