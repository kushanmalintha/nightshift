#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ns::game {

// A mission left at a checkpoint, to be taken up again (docs/DATA_FORMATS.md section 8).
struct SuspendedMission {
    std::string level;          // its id
    std::uint32_t checksum = 0; // of its file when it was left
    std::string difficulty = "normal";
    std::size_t entry = 0;            // into the level's entry points
    std::vector<std::string> loadout; // gadget ids, in slot order
    float seconds = 0.0f;             // played so far
    nlohmann::json state;             // Session::writeCheckpoint
};

// Throws core::ConfigError for a file that cannot be used, such as one of another layout.
SuspendedMission parseSuspendedMission(const nlohmann::json& json, const std::string& fileName,
                                       std::vector<std::string>& warnings);
nlohmann::json toJson(const SuspendedMission& mission);

} // namespace ns::game
