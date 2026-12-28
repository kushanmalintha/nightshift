#pragma once

#include "ai/guard_config.h"
#include "world/level.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ns::game {

// GDD section 12. Chosen at each briefing.
enum class Difficulty { Easy, Normal, Hard, Count };

inline constexpr std::size_t difficultyCount = static_cast<std::size_t>(Difficulty::Count);

// The name in data and save files, such as "normal".
const char* difficultyId(Difficulty difficulty);
std::optional<Difficulty> difficultyFromId(std::string_view id);
// As shown on screen, such as "NORMAL".
const char* difficultyName(Difficulty difficulty);

struct DifficultyMode {
    float detectionSpeed = 1.0f; // how fast guards and cameras become sure of what they see
    std::string summary;         // a line for the briefing
};

// Contents of data/difficulty.json. Who stands where, and where the checkpoints are, is in the
// mission files.
struct DifficultySettings {
    std::array<DifficultyMode, difficultyCount> modes{};

    const DifficultyMode& of(Difficulty difficulty) const {
        return modes[static_cast<std::size_t>(difficulty)];
    }
};

// Throws core::ConfigError for missing or unusable fields.
DifficultySettings parseDifficultySettings(const nlohmann::json& json, const std::string& fileName,
                                           std::vector<std::string>& warnings);

// The level as it is played: on easy without the guards marked notOnEasy and with the easy
// checkpoints, on hard with the hard guards and without the checkpoints marked notOnHard.
world::Level atDifficulty(const world::Level& level, Difficulty difficulty);

// Makes guards and cameras as quick to notice as the mode says.
void applyDifficulty(const DifficultyMode& mode, ai::GuardSettings& guards);

} // namespace ns::game
