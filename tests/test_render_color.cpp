#include "core/json_reader.h"
#include "game/app_config.h"
#include "render/color.h"
#include "world/level.h"

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

using ns::world::ColorGrade;

namespace {

const std::filesystem::path dataDirectory =
    std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data";

// The default grade and every mission's own.
std::vector<ColorGrade> shippedGrades() {
    std::vector<std::string> warnings;
    const auto config = ns::game::parseAppConfig(
        ns::core::loadJsonFile(dataDirectory / "app.json"), "data/app.json", warnings);
    std::vector<ColorGrade> grades{config.render.grade};
    for (const auto& entry : std::filesystem::directory_iterator(dataDirectory / "missions")) {
        const auto level = ns::world::parseLevel(ns::core::loadJsonFile(entry.path()),
                                                 entry.path().filename().string(), warnings);
        if (level.grade) {
            grades.push_back(*level.grade);
        }
    }
    CHECK(warnings.empty());
    return grades;
}

} // namespace

TEST_CASE("the tone curve leaves dark and middle light alone and stays below white") {
    constexpr float knee = 0.8f;
    for (float value = 0.0f; value <= knee; value += 0.05f) {
        CHECK(ns::render::rollOff(value, knee) == doctest::Approx(value));
    }
    float previous = knee;
    for (float value = knee + 0.05f; value < 8.0f; value += 0.05f) {
        const float rolled = ns::render::rollOff(value, knee);
        CHECK(rolled >= previous);
        CHECK(rolled <= 1.0f);
        previous = rolled;
    }
}

TEST_CASE("the tone curve keeps the hue of a bright colour") {
    const glm::vec3 mapped = ns::render::toneMap({4.0f, 2.0f, 1.0f}, 0.8f);
    CHECK(mapped.r <= 1.0f);
    CHECK(mapped.g == doctest::Approx(mapped.r * 0.5f));
    CHECK(mapped.b == doctest::Approx(mapped.r * 0.25f));
}

TEST_CASE("a neutral grade changes nothing") {
    const glm::vec3 color(0.2f, 0.5f, 0.9f);
    const glm::vec3 graded = ns::render::applyGrade(color, ColorGrade{});
    CHECK(graded.r == doctest::Approx(color.r));
    CHECK(graded.g == doctest::Approx(color.g));
    CHECK(graded.b == doctest::Approx(color.b));
}

TEST_CASE("every shipped grade keeps black black and shadows about as dark") {
    const std::vector<ColorGrade> grades = shippedGrades();
    REQUIRE(grades.size() > 1);
    // Greys, and the cool blue-grey of unlit walls.
    const std::vector<glm::vec3> hues{{1.0f, 1.0f, 1.0f}, {0.75f, 0.9f, 1.25f}};
    for (const ColorGrade& grade : grades) {
        const glm::vec3 black = ns::render::applyGrade(glm::vec3(0.0f), grade);
        CHECK(ns::render::luminance(black) == doctest::Approx(0.0f));
        for (const glm::vec3& hue : hues) {
            for (float dark = 0.02f; dark <= 0.2f; dark += 0.02f) {
                const glm::vec3 color = hue * dark;
                const float change =
                    ns::render::luminance(ns::render::applyGrade(color, grade)) -
                    ns::render::luminance(color);
                CHECK(std::abs(change) < 0.015f); // under 4 of 255
            }
        }
    }
}

TEST_CASE("the bloom chain halves down and stops before it vanishes") {
    const auto sizes = ns::render::bloomSizes(1920, 1080, 6);
    REQUIRE(sizes.size() == 6);
    CHECK(sizes.front() == glm::ivec2(960, 540));
    CHECK(sizes.back() == glm::ivec2(30, 16));
    CHECK(ns::render::bloomSizes(64, 16, 8).size() == 3); // 32x8, 16x4, 8x2
    CHECK(ns::render::bloomSizes(1, 1, 6).empty());
}

TEST_CASE("shipped glows are bright enough to bloom and lit walls are not") {
    std::vector<std::string> warnings;
    const auto config = ns::game::parseAppConfig(
        ns::core::loadJsonFile(dataDirectory / "app.json"), "data/app.json", warnings);
    CHECK(config.render.emissiveStrength > config.render.bloom.threshold);
    CHECK(config.render.bloom.threshold > 1.0f); // above a white surface at full light
}

TEST_CASE("a level may carry its own grade, within limits") {
    std::vector<std::string> warnings;
    auto json = ns::core::loadJsonFile(dataDirectory / "missions" / "greybox.json");
    CHECK_FALSE(ns::world::parseLevel(json, "greybox.json", warnings).grade.has_value());

    json["grade"] = {{"saturation", 0.9},
                     {"contrast", 3.0},
                     {"shadowTint", {1.0, 1.0, 1.1}},
                     {"highlightTint", {1.0, 1.0, 1.0}}};
    const auto level = ns::world::parseLevel(json, "greybox.json", warnings);
    REQUIRE(level.grade.has_value());
    CHECK(level.grade->saturation == doctest::Approx(0.9f));
    CHECK(level.grade->contrast == doctest::Approx(1.2f)); // clamped
    CHECK(level.grade->shadowTint.b == doctest::Approx(1.1f));
    CHECK(warnings.size() == 1);
}
