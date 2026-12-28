#include "core/json_reader.h"
#include "ui/hud.h"
#include "ui/hud_config.h"

#include <doctest/doctest.h>

#include <cmath>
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

        // With nothing going on there is the meter, the gadget row and the dot in the middle,
        // and each stays in its own place.
        const float scale = static_cast<float>(height) / 900.0f;
        const float w = static_cast<float>(width);
        const float h = static_cast<float>(height);
        int meter = 0;
        for (const auto& vertex : canvas.vertices()) {
            const glm::vec2 at = vertex.position;
            const bool inMeter = at.x >= 31.0f * scale && at.x <= 453.0f * scale &&
                                 at.y >= h - 217.0f * scale && at.y <= h - 31.0f * scale;
            const bool inSlots = at.x >= w - 520.0f * scale && at.x <= w - 31.0f * scale &&
                                 at.y >= h - 132.0f * scale && at.y <= h - 31.0f * scale;
            const bool inMiddle = std::abs(at.x - w / 2.0f) <= 9.0f * scale &&
                                  std::abs(at.y - h / 2.0f) <= 9.0f * scale;
            const bool placed = inMeter || inSlots || inMiddle;
            CHECK(placed);
            meter += inMeter ? 1 : 0;
        }
        CHECK(meter > 0);
    }
}

TEST_CASE("every gadget and action has its words") {
    for (int i = 0; i < static_cast<int>(ns::game::gadgetCount); ++i) {
        CHECK_FALSE(gadgetHint(static_cast<ns::game::Gadget>(i)).empty());
    }
    for (int i = 1; i <= static_cast<int>(ns::game::Action::LeaveLocker); ++i) {
        CHECK_FALSE(actionName(static_cast<ns::game::Action>(i)).empty());
    }
}

TEST_CASE("the interaction prompt sits below the crosshair, with a bar while working") {
    const HudConfig config = shippedHud();
    ns::game::HudState state;
    ns::render::Canvas idle;
    drawHud(idle, state, config, 1600, 900);
    state.prompt = ns::game::Action::HackTerminal;
    ns::render::Canvas prompted;
    drawHud(prompted, state, config, 1600, 900);
    state.progress = 0.5f;
    ns::render::Canvas working;
    drawHud(working, state, config, 1600, 900);
    CHECK(prompted.vertices().size() > idle.vertices().size());
    CHECK(working.vertices().size() > prompted.vertices().size());
}

TEST_CASE("the banner names each state, and failure says why") {
    using ns::game::SecurityStatus;
    CHECK(statusName(SecurityStatus::Undetected) == "UNDETECTED");
    CHECK(statusName(SecurityStatus::Suspected) == "SUSPECTED");
    CHECK(statusName(SecurityStatus::Hunted) == "HUNTED");
    CHECK(statusName(SecurityStatus::Spotted) == "SPOTTED");
    CHECK(statusName(SecurityStatus::Lockdown) == "LOCKDOWN");
    CHECK_FALSE(failureReason(ns::game::Failure::Health).empty());
    CHECK_FALSE(failureReason(ns::game::Failure::Seen).empty());
}

TEST_CASE("the status banner is at the top centre, and only where there are guards") {
    const HudConfig config = shippedHud();
    for (const auto& [width, height] : {std::pair{1280, 720}, {3440, 1440}}) {
        ns::game::HudState state;
        ns::render::Canvas without;
        drawHud(without, state, config, width, height);

        state.guardCount = 6;
        state.status = ns::game::SecurityStatus::Spotted;
        state.lockdownSeconds = 42.0f;
        ns::render::Canvas with;
        drawHud(with, state, config, width, height);
        REQUIRE(with.vertices().size() > without.vertices().size());

        const float scale = static_cast<float>(height) / 900.0f;
        const float middle = static_cast<float>(width) / 2.0f;
        for (std::size_t i = without.vertices().size(); i < with.vertices().size(); ++i) {
            const glm::vec2 at = with.vertices()[i].position;
            CHECK(std::abs(at.x - middle) <= 200.0f * scale);
            CHECK(at.y >= 27.0f * scale);
            CHECK(at.y <= 133.0f * scale);
        }
    }
}

TEST_CASE("a failed mission covers the whole screen") {
    ns::game::HudState state;
    state.failure = ns::game::Failure::Seen;
    ns::render::Canvas canvas;
    drawHud(canvas, state, shippedHud(), 1280, 720);
    bool covered = false;
    for (const auto& vertex : canvas.vertices()) {
        covered = covered || (vertex.position.x == 1280.0f && vertex.position.y == 0.0f);
    }
    CHECK(covered);
}

TEST_CASE("a guard's ring is never behind the status banner") {
    const HudConfig config = shippedHud();
    for (const auto& [width, height] : {std::pair{1280, 720}, {1920, 1080}}) {
        ns::game::HudState state;
        state.guardCount = 6;
        ns::render::Canvas without;
        drawHud(without, state, config, width, height);

        // A guard whose head is at the very top of the picture.
        state.guards.push_back({{0.5f, 0.05f}, 0.5f});
        ns::render::Canvas with;
        drawHud(with, state, config, width, height);
        REQUIRE(with.vertices().size() > without.vertices().size());

        const float scale = static_cast<float>(height) / 900.0f;
        float highest = static_cast<float>(height);
        // The ring is drawn after the same things in both, so what differs is the ring.
        std::size_t first = 0;
        while (first < without.vertices().size() &&
               with.vertices()[first].position == without.vertices()[first].position) {
            ++first;
        }
        const std::size_t added = with.vertices().size() - without.vertices().size();
        for (std::size_t i = first; i < first + added; ++i) {
            highest = std::min(highest, with.vertices()[i].position.y);
        }
        CHECK(highest >= 108.0f * scale);
    }
}
