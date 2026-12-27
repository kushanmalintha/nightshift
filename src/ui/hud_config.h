#pragma once

#include "game/hud_state.h"

#include <nlohmann/json.hpp>

#include <glm/vec4.hpp>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace ns::ui {

// Contents of data/hud.json.
struct HudConfig {
    game::HudTimings timings;
    float dimFrom = 34.0f; // visibility at which the band becomes DIM
    float litFrom = 67.0f; // and LIT
    std::array<float, 4> noiseBarMetres{}; // bar 2 lights above the first, and so on
    game::MarkerSettings markers;          // the rings over the guards
    float ringRadius = 20.0f;              // at the 900 pixel reference height
    float ringWidth = 5.0f;
    float pulseSeconds = 1.2f;    // one beat of the status banner while hunted
    float damageOpacity = 0.55f;  // of the red edges at their strongest
    float damageEdgeShare = 0.2f; // how far in from each edge they reach, of the height
    game::MapSettings map;        // what the minimap knows
    float edgeRangeMetres = 20.0f;  // aware guards this near and out of view get a marker
    float objectiveDimSeconds = 3.0f;   // a done objective stays bright this long
    float objectiveFlashSeconds = 2.0f; // a new one flashes this long
    // The palette, so that a colour-blind mode can swap it.
    glm::vec4 accent{1.0f};
    glm::vec4 warning{1.0f};
    glm::vec4 danger{1.0f};
};

// Throws core::ConfigError for missing or unusable fields.
HudConfig parseHudConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings);

enum class Band { InShadow, Dim, Lit };

// The band of a visibility value, judged on the whole number the meter shows.
Band bandFor(float visibility, const HudConfig& config);
std::string_view bandName(Band band);

// How many of the five noise bars are lit: 1 (all but silent) to 5.
int noiseBars(float metres, const HudConfig& config);
std::string_view noiseName(int bars);

std::string_view stanceName(game::Stance stance);

// The word on the status banner, and why the mission failed.
std::string_view statusName(game::SecurityStatus status);
std::string_view failureReason(game::Failure failure);

// The label of the interaction prompt, and the line above the gadget slots.
std::string_view actionName(game::Action action);
std::string_view gadgetHint(game::Gadget gadget);

} // namespace ns::ui
