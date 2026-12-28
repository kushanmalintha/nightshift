#include "game/suspended.h"

#include "core/json_reader.h"

#include <format>

namespace ns::game {
namespace {

// Raise this when what a checkpoint keeps changes: any field added to a serialize list, taken
// from one or moved in it. An older file is then set aside instead of being misread.
constexpr int layout = 1;

} // namespace

SuspendedMission parseSuspendedMission(const nlohmann::json& json, const std::string& fileName,
                                       std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != layout) {
        throw core::ConfigError(
            std::format("{}: version: expected {}, found {}", fileName, layout, version));
    }
    SuspendedMission mission;
    mission.level = root.string("level");
    mission.checksum = static_cast<std::uint32_t>(root.number("checksum", 0.0, 4294967295.0));
    mission.difficulty = root.string("difficulty");
    mission.entry = static_cast<std::size_t>(root.integer("entry", 0, 1000));
    mission.loadout = root.strings("loadout");
    mission.seconds = static_cast<float>(root.number("seconds", 0.0, 1.0e7));
    if (!json.contains("state") || !json.at("state").is_array()) {
        throw core::ConfigError(std::format("{}: state: expected a list", fileName));
    }
    mission.state = json.at("state");
    root.ignore({"state"});
    root.finish();
    return mission;
}

nlohmann::json toJson(const SuspendedMission& mission) {
    return {{"version", layout},
            {"level", mission.level},
            {"checksum", mission.checksum},
            {"difficulty", mission.difficulty},
            {"entry", mission.entry},
            {"loadout", mission.loadout},
            {"seconds", mission.seconds},
            {"state", mission.state}};
}

} // namespace ns::game
