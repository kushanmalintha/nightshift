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

TEST_CASE("a level loads its laser gates, sensors and grappling anchors") {
    nlohmann::json json = smallLevel();
    json["lasers"] = nlohmann::json::parse(R"([{"id": "gate", "from": [0, 0, 0], "to": [2, 0, 0],
        "heights": [0.4, 1.3], "onSeconds": 2, "offSeconds": 1}])");
    json["sensors"] = nlohmann::json::parse(
        R"([{"id": "eye", "pos": [0, 3, 0], "min": [-1, 0, -1], "max": [1, 3, 1]}])");
    json["anchors"] =
        nlohmann::json::parse(R"([{"id": "ring", "pos": [0, 4, 0], "land": [0, 3, 1]}])");
    json["terminals"] = nlohmann::json::parse(R"([{"id": "panel", "pos": [0, 1.3, 1],
        "action": "disableLaser", "target": "gate", "hackSeconds": 3}])");
    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);

    CHECK(warnings.empty());
    REQUIRE(level.lasers.size() == 1);
    CHECK(level.lasers[0].heights.size() == 2);
    CHECK(level.lasers[0].onSeconds == 2.0f);
    REQUIRE(level.sensors.size() == 1);
    CHECK(level.sensors[0].max.y == 3.0f);
    REQUIRE(level.anchors.size() == 1);
    CHECK(level.anchors[0].land.y == 3.0f);
    CHECK(level.terminals[0].laser == 0);

    json["terminals"][0]["target"] = "nothing";
    CHECK(errorFor(json).find("unknown laser") != std::string::npos);
    json.erase("terminals");
    json["lasers"][0]["heights"] = nlohmann::json::array();
    CHECK(errorFor(json).find("heights") != std::string::npos);
}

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

TEST_CASE("sizes are clamped with a warning, and unknown geometry is refused") {
    auto json = smallLevel();
    json["geometry"][0]["size"] = {4, -1, 4};

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);

    CHECK(level.boxes.size() == 1);
    CHECK(level.boxes[0].size.y == doctest::Approx(0.01f));
    CHECK(warnings.size() == 1);

    json["geometry"].push_back({{"id", "arch"}, {"type", "arch"}});
    CHECK_FALSE(errorFor(json).empty());
}

TEST_CASE("a flight of stairs becomes one box per step") {
    auto json = smallLevel();
    json["geometry"].push_back({{"id", "steps"}, {"type", "stairs"}, {"from", {0, 0, 0}},
                                {"to", {2.8, 2.0, 0}}, {"width", 1.6}, {"steps", 8}, {"material", "concrete"}});

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);

    CHECK(warnings.empty());
    REQUIRE(level.boxes.size() == 9);
    float previous = 0.0f;
    for (std::size_t i = 1; i < level.boxes.size(); ++i) {
        const float top = level.boxes[i].center.y + level.boxes[i].size.y * 0.5f;
        CHECK(top - previous == doctest::Approx(0.25f)); // within a step
        CHECK(level.boxes[i].size.z == doctest::Approx(1.6f));
        previous = top;
    }
    CHECK(previous == doctest::Approx(2.0f));
}

TEST_CASE("a ramp is a flight of very low steps") {
    auto json = smallLevel();
    json["geometry"].push_back({{"id", "slope"}, {"type", "ramp"}, {"from", {0, 0, 0}},
                                {"to", {0, 1.0, -4}}, {"width", 2}, {"material", "concrete"}});

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);

    CHECK(warnings.empty());
    REQUIRE(level.boxes.size() == 21);
    CHECK(level.boxes.back().center.y + level.boxes.back().size.y * 0.5f ==
          doctest::Approx(1.0f));
    CHECK(level.boxes.back().size.x == doctest::Approx(2.0f));
}

TEST_CASE("stairs that cannot be climbed or are not square to the level are refused") {
    const auto with = [](const nlohmann::json& to, int steps) {
        auto json = smallLevel();
        json["geometry"].push_back({{"id", "steps"}, {"type", "stairs"}, {"from", {0, 0, 0}},
                                    {"to", to}, {"width", 1.6}, {"steps", steps}, {"material", "concrete"}});
        std::vector<std::string> warnings;
        parseLevel(json, "test.json", warnings);
    };
    CHECK_THROWS_AS(with({3, 2.0, 0}, 4), ns::core::ConfigError);  // 0.5 m risers
    CHECK_THROWS_AS(with({3, 2.0, 3}, 10), ns::core::ConfigError); // slantwise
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
    json["lights"][0]["fixture"] = false;

    std::vector<std::string> warnings;
    const auto level = parseLevel(json, "test.json", warnings);
    CHECK(warnings.empty());
    REQUIRE(level.switches.size() == 1);
    CHECK(level.switches[0].lights == std::vector<std::size_t>{0});
    CHECK_FALSE(level.switches[0].breaker);
    auto breaker = json;
    breaker["switches"][0]["breaker"] = true;
    std::vector<std::string> quiet;
    CHECK(parseLevel(breaker, "test.json", quiet).switches[0].breaker);
    CHECK_FALSE(level.lights[0].castsShadow);
    CHECK(level.lights[0].flicker == doctest::Approx(0.5f));
    CHECK_FALSE(level.lights[0].fixture);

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

namespace {

nlohmann::json toolLevel() {
    return nlohmann::json::parse(R"({
        "version": 1, "id": "t", "name": "t", "ambientLight": 0.1,
        "geometry": [], "lights": [],
        "doors": [{"id": "d", "pos": [0, 1, 0], "size": [1.4, 2.2, 0.15], "locked": true,
                   "lockTier": 3}],
        "props": [{"id": "l", "type": "locker", "pos": [2, 0, 3], "rotationDegrees": 90},
                  {"id": "desk", "type": "desk", "pos": [0, 0, 0]}],
        "terminals": [{"id": "t1", "pos": [1, 1, 1], "action": "openDoor", "target": "d",
                       "hackSeconds": 6}],
        "entryPoints": [{"id": "e", "name": "e", "pos": [0, 0, 0]}]
    })");
}

} // namespace

TEST_CASE("lockers are solid boxes, terminals name a door and locks have a tier") {
    std::vector<std::string> warnings;
    const auto level = parseLevel(toolLevel(), "t.json", warnings);
    CHECK(level.doors[0].lockTier == 3);
    REQUIRE(level.lockers.size() == 1);
    CHECK(level.lockers[0].canHideBody);
    CHECK(level.lockers[0].size.x < level.lockers[0].size.z); // turned a quarter
    REQUIRE(level.boxes.size() == 1);
    CHECK(level.boxes[0].center.y == doctest::Approx(level.lockers[0].size.y / 2));
    REQUIRE(level.terminals.size() == 1);
    CHECK(level.terminals[0].door == 0);
    CHECK(level.terminals[0].hackSeconds == doctest::Approx(6.0f));
    CHECK(warnings.size() == 1); // the desk
}

TEST_CASE("a terminal with an unknown target or action is an error") {
    std::vector<std::string> warnings;
    auto json = toolLevel();
    json["terminals"][0]["target"] = "nowhere";
    CHECK_THROWS_AS(parseLevel(json, "t.json", warnings), ns::core::ConfigError);
    json = toolLevel();
    json["terminals"][0]["action"] = "dance";
    CHECK_THROWS_AS(parseLevel(json, "t.json", warnings), ns::core::ConfigError);
}
