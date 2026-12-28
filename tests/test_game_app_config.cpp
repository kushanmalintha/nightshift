#include "core/json_reader.h"
#include "game/app_config.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace {

nlohmann::json shippedConfig() {
    return ns::core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" /
                                  "app.json");
}

} // namespace

TEST_CASE("the shipped data/app.json loads without warnings") {
    std::vector<std::string> warnings;
    const auto config = ns::game::parseAppConfig(shippedConfig(), "data/app.json", warnings);

    CHECK(warnings.empty());
    CHECK(config.window.width > 0);
    CHECK_FALSE(config.window.title.empty());
    CHECK(std::filesystem::exists(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" /
                                  config.campaign));
}

TEST_CASE("app config rejects a missing field and an unknown version") {
    std::vector<std::string> warnings;

    auto missing = shippedConfig();
    missing["render"]["metresPerTile"].erase("metal");
    CHECK_THROWS_WITH_AS(ns::game::parseAppConfig(missing, "app.json", warnings),
                         "app.json: render.metresPerTile.metal: missing required field",
                         ns::core::ConfigError);

    auto future = shippedConfig();
    future["version"] = 8;
    CHECK_THROWS_WITH_AS(ns::game::parseAppConfig(future, "app.json", warnings),
                         "app.json: version: expected 7, found 8", ns::core::ConfigError);
}
