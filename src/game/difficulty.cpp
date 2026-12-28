#include "game/difficulty.h"

#include "core/json_reader.h"

#include <format>

namespace ns::game {
namespace {

constexpr std::array<const char*, difficultyCount> ids{"easy", "normal", "hard"};
constexpr std::array<const char*, difficultyCount> names{"EASY", "NORMAL", "HARD"};

} // namespace

const char* difficultyId(Difficulty difficulty) {
    return difficulty < Difficulty::Count ? ids[static_cast<std::size_t>(difficulty)] : "";
}

std::optional<Difficulty> difficultyFromId(std::string_view id) {
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (id == ids[i]) {
            return static_cast<Difficulty>(i);
        }
    }
    return std::nullopt;
}

const char* difficultyName(Difficulty difficulty) {
    return difficulty < Difficulty::Count ? names[static_cast<std::size_t>(difficulty)] : "";
}

DifficultySettings parseDifficultySettings(const nlohmann::json& json, const std::string& fileName,
                                           std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        throw core::ConfigError(
            std::format("{}: version: expected 1, found {}", fileName, version));
    }
    DifficultySettings settings;
    auto modes = root.object("modes");
    for (std::size_t i = 0; i < difficultyCount; ++i) {
        auto mode = modes.object(ids[i]);
        settings.modes[i].detectionSpeed =
            static_cast<float>(mode.number("detectionSpeed", 0.1, 10.0));
        settings.modes[i].summary = mode.string("summary");
        mode.finish();
    }
    modes.finish();
    root.finish();
    return settings;
}

world::Level atDifficulty(const world::Level& level, Difficulty difficulty) {
    world::Level played = level;
    if (difficulty == Difficulty::Easy) {
        std::erase_if(played.guards,
                      [](const world::GuardSpawn& guard) { return guard.notOnEasy; });
        played.checkpoints.insert(played.checkpoints.end(), level.easyCheckpoints.begin(),
                                  level.easyCheckpoints.end());
    } else if (difficulty == Difficulty::Hard) {
        played.guards.insert(played.guards.end(), level.hardGuards.begin(),
                             level.hardGuards.end());
        std::erase_if(played.checkpoints,
                      [](const world::Checkpoint& checkpoint) { return checkpoint.notOnHard; });
    }
    played.hardGuards.clear();
    played.easyCheckpoints.clear();
    return played;
}

void applyDifficulty(const DifficultyMode& mode, ai::GuardSettings& guards) {
    for (auto& [name, type] : guards.types) {
        type.vision.detectSecondsAtFullLight5m /= mode.detectionSpeed;
    }
    if (guards.camera) {
        guards.camera->vision.detectSecondsAtFullLight5m /= mode.detectionSpeed;
    }
}

} // namespace ns::game
