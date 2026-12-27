#include "core/json_reader.h"
#include "world/level.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

using ns::core::ConfigError;
using ns::world::LightType;
using ns::world::Material;
using ns::world::parseLevel;

namespace {

nlohmann::json smallLevel() {
    return nlohmann::json::parse(R"({
        "version": 1, "id": "test", "name": "Test", "ambientLight": 0.1,
        "geometry": [
            {"id": "floor", "type": "box", "pos": [0, 0, 0], "size": [4, 0.3, 4],
             "material": "carpet", "floor": "f1"}
        ],
        "lights": [
            {"id": "lamp", "type": "spot", "pos": [0, 3, 0], "dir": [0, -2, 0],
             "color": [1, 1, 1], "intensity": 1, "range": 8, "coneDegrees": 90,
             "castsShadow": true}
        ],
        "entryPoints": [{"id": "e1", "name": "Door", "pos": [1, 0, 1], "risk": "low"}],
        "guards": []
    })");
}

std::string errorFor(const nlohmann::json& json) {
    std::vector<std::string> warnings;
    try {
        (void)parseLevel(json, "test.json", warnings);
    } catch (const ConfigError& e) {
        return e.what();
    }
    return {};
}

} // namespace

TEST_CASE("a level loads its boxes, lights and entry points") {
    std::vector<std::string> warnings;
    const auto level = parseLevel(smallLevel(), "test.json", warnings);

    CHECK(warnings.empty());
    CHECK(level.ambientLight == doctest::Approx(0.1f));
    REQUIRE(level.boxes.size() == 1);
    CHECK(level.boxes[0].material == Material::Carpet);
    CHECK(level.boxes[0].size.x == doctest::Approx(4.0f));
    REQUIRE(level.lights.size() == 1);
    CHECK(level.lights[0].type == LightType::Spot);
    CHECK(level.lights[0].direction.y == doctest::Approx(-1.0f));
    REQUIRE(level.entryPoints.size() == 1);
    CHECK(level.entryPoints[0].facingDegrees == 0.0f);
}

TEST_CASE("bad level data gives an error that names the problem") {
    auto level = smallLevel();
    level["geometry"][0].erase("size");
    CHECK(errorFor(level) == "test.json: geometry[0].size: missing required field");

    level = smallLevel();
    level["geometry"][0]["material"] = "cheese";
    CHECK(errorFor(level) == "test.json: floor: unknown material \"cheese\"");

    level = smallLevel();
    level["geometry"][0]["type"] = "sphere";
    CHECK(errorFor(level) == "test.json: floor: unknown geometry type \"sphere\"");

    level = smallLevel();
    level["lights"][0]["id"] = "floor";
    CHECK(errorFor(level) == "test.json: duplicate id \"floor\"");

    level = smallLevel();
    level["lights"][0]["dir"] = {0, 0, 0};
    CHECK(errorFor(level) == "test.json: lamp: dir must not be zero");

    level = smallLevel();
    level["entryPoints"] = nlohmann::json::array();
    CHECK(errorFor(level) ==
          "test.json: entryPoints: at least one is needed to place the camera");

    level = smallLevel();
    level["geometry"] = 5;
    CHECK(errorFor(level) == "test.json: geometry: expected an array");

    CHECK(errorFor(nlohmann::json::parse("[1, 2]")) == "test.json: (root): expected an object");
}

TEST_CASE("stairs are skipped and sizes are clamped, each with a warning") {
    auto json = smallLevel();
    json["geometry"].push_back({{"id", "steps"}, {"type", "stairs"}});
    json["geometry"][0]["size"] = {4, -1, 4};

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);

    CHECK(level.boxes.size() == 1);
    CHECK(level.boxes[0].size.y == doctest::Approx(0.01f));
    CHECK(warnings.size() == 2);
}

TEST_CASE("the shipped greybox loads without warnings") {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "greybox.json";
    std::vector<std::string> warnings;
    const auto level = parseLevel(ns::core::loadJsonFile(path), "greybox.json", warnings);

    CHECK(warnings.empty());
    CHECK(level.boxes.size() > 20);
    CHECK_FALSE(level.lights.empty());
    CHECK(level.lights.size() <= 16);
}

TEST_CASE("switches and light settings load, and references must resolve") {
    auto json = smallLevel();
    json["switches"] = {{{"id", "sw"}, {"pos", {0, 1, 0}}, {"controls", {"lamp"}}}};
    json["lights"][0]["switch"] = "sw";
    json["lights"][0]["castsShadow"] = false;
    json["lights"][0]["flicker"] = 0.5;

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);
    CHECK(warnings.empty());
    REQUIRE(level.switches.size() == 1);
    CHECK(level.switches[0].lights == std::vector<std::size_t>{0});
    CHECK_FALSE(level.lights[0].castsShadow);
    CHECK(level.lights[0].flicker == doctest::Approx(0.5f));

    auto badControl = json;
    badControl["switches"][0]["controls"] = {"nothing"};
    CHECK(errorFor(badControl) == "test.json: sw: controls unknown light \"nothing\"");

    auto badSwitch = json;
    badSwitch["lights"][0]["switch"] = "gone";
    CHECK(errorFor(badSwitch) == "test.json: a light names unknown switch \"gone\"");
}

TEST_CASE("guards load with their routes") {
    auto json = smallLevel();
    json["guards"] = nlohmann::json::parse(R"([{
        "id": "g1", "type": "patrol", "floor": "f1", "spawn": [1, 0, 2],
        "route": [{"pos": [1, 0, 2], "waitSeconds": 2, "lookDegrees": 90}, {"pos": [3, 0, 2]}],
        "loop": "pingpong"
    }])");

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);
    CHECK(warnings.empty());
    REQUIRE(level.guards.size() == 1);
    CHECK(level.guards[0].loop == ns::world::RouteLoop::PingPong);
    REQUIRE(level.guards[0].route.size() == 2);
    CHECK(level.guards[0].route[0].waitSeconds == 2.0f);
    CHECK(level.guards[0].route[0].lookDegrees == 90.0f);
    CHECK_FALSE(level.guards[0].route[1].lookDegrees.has_value());

    auto empty = json;
    empty["guards"][0]["route"] = nlohmann::json::array();
    CHECK(errorFor(empty) == "test.json: g1: route needs at least one point");

    auto wrong = json;
    wrong["guards"][0]["loop"] = "figure8";
    CHECK(errorFor(wrong) == "test.json: g1: unknown loop \"figure8\"");
}
