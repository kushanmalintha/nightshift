#include "core/json_reader.h"

#include "temp_dir.h"

#include <doctest/doctest.h>

#include <fstream>
#include <string>
#include <vector>

using ns::core::ConfigError;
using ns::core::JsonObject;

namespace {

std::string errorOf(auto&& action) {
    try {
        action();
    } catch (const ConfigError& e) {
        return e.what();
    }
    return {};
}

bool contains(const std::string& text, const char* part) {
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("json object reads typed fields") {
    const auto json = nlohmann::json::parse(
        R"({"n": 2.5, "i": 3, "b": true, "s": "x", "v": [1, 2, 3], "o": {"n": 1}})");
    std::vector<std::string> warnings;
    JsonObject root(json, "test.json", "", warnings);

    CHECK(root.number("n", 0, 10) == 2.5);
    CHECK(root.integer("i", 0, 10) == 3);
    CHECK(root.boolean("b"));
    CHECK(root.string("s") == "x");
    CHECK(root.vec3("v", 0, 10)[2] == 3.0f);
    CHECK(root.object("o").number("n", 0, 10) == 1.0);
    root.finish();
    CHECK(warnings.empty());
}

TEST_CASE("json errors name the file and the field path") {
    const auto json = nlohmann::json::parse(R"({"o": {"n": "text", "v": [1, 2]}})");
    std::vector<std::string> warnings;
    JsonObject root(json, "test.json", "", warnings);
    JsonObject object = root.object("o");

    CHECK(errorOf([&] { object.number("n", 0, 1); }) == "test.json: o.n: expected a number");
    CHECK(errorOf([&] { object.number("gone", 0, 1); }) ==
          "test.json: o.gone: missing required field");
    CHECK(contains(errorOf([&] { object.vec3("v", 0, 1); }), "o.v: expected an array"));
    CHECK(contains(errorOf([&] { root.object("o").object("n"); }), "o.n: expected an object"));
}

TEST_CASE("json clamps out of range numbers and reports unknown fields") {
    const auto json = nlohmann::json::parse(R"({"n": 500, "extra": 1})");
    std::vector<std::string> warnings;
    JsonObject root(json, "test.json", "", warnings);

    CHECK(root.number("n", 0, 360) == 360.0);
    root.finish();

    REQUIRE(warnings.size() == 2);
    CHECK(contains(warnings[0], "n: 500 is out of range, using 360"));
    CHECK(contains(warnings[1], "extra: unknown field ignored"));
}

TEST_CASE("loading a missing or broken json file throws with the file name") {
    const TempDir dir("nightshift_test_json");
    std::filesystem::create_directories(dir.path());

    CHECK(contains(errorOf([&] { (void)ns::core::loadJsonFile(dir.path() / "none.json"); }),
                   "none.json: cannot open file"));

    std::ofstream(dir.path() / "bad.json") << "{ \"a\": ";
    CHECK(contains(errorOf([&] { (void)ns::core::loadJsonFile(dir.path() / "bad.json"); }),
                   "bad.json: "));
}

TEST_CASE("json reads arrays of objects and names the element in errors") {
    const auto json = nlohmann::json::parse(R"({"list": [{"n": 1}, {"n": "x"}], "later": []})");
    std::vector<std::string> warnings;
    JsonObject root(json, "test.json", "", warnings);

    auto list = root.objects("list");
    REQUIRE(list.size() == 2);
    CHECK(list[0].number("n", 0, 10) == 1.0);
    CHECK(errorOf([&] { list[1].number("n", 0, 10); }) ==
          "test.json: list[1].n: expected a number");

    CHECK(root.has("later"));
    CHECK_FALSE(root.has("gone"));
    root.ignore({"later"});
    root.finish();
    CHECK(warnings.empty());
}
