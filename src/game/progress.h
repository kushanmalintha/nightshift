#pragma once

#include "game/inventory.h"
#include "game/mission.h"
#include "game/upgrades.h"
#include "world/level.h"

#include <nlohmann/json.hpp>

#include <map>
#include <span>
#include <string>
#include <vector>

namespace ns::game {

// Contents of data/economy.json.
struct Economy {
    std::map<std::string, int> missionPayout; // by level id
    std::vector<Upgrade> upgrades;
};

// Throws core::ConfigError for missing or unusable fields.
Economy parseEconomy(const nlohmann::json& json, const std::string& fileName,
                     std::vector<std::string>& warnings);

struct MissionRecord {
    bool completed = false;
    float bestTimeSeconds = 0.0f;
    std::vector<std::string> medals;        // ids, each once
    std::vector<std::string> optionalsDone; // objective ids, each once
    int bestPay = 0;      // the most one run of it has come to: only more than this is paid
    std::string hardest;  // the hardest difficulty it was finished on; empty if never
};

// What is kept between missions (docs/DATA_FORMATS.md section 8).
struct SaveData {
    int money = 0;
    std::vector<Gadget> unlocked{Gadget::Baton, Gadget::DartPistol, Gadget::Coin,
                                 Gadget::Lockpick, Gadget::Grapple};
    std::map<std::string, MissionRecord> missions;
    std::string difficulty = "normal"; // the one last played on
    UpgradeLevels upgrades;
};

// Throws core::ConfigError for a file that cannot be used.
SaveData parseSave(const nlohmann::json& json, const std::string& fileName,
                   std::vector<std::string>& warnings);
nlohmann::json toJson(const SaveData& save);

struct PayLine {
    std::string label;
    int money = 0;
};

struct Medal {
    std::string id;
    std::string name;
    bool earned = false;
};

// How a finished mission is paid and judged (GDD section 11).
struct Debrief {
    std::vector<PayLine> pay; // the payout, then each optional goal, then loot
    int total = 0;
    int paid = 0; // of the total: what beats the best earlier run of the mission
    std::string difficulty = "normal";
    float seconds = 0.0f;
    std::vector<Medal> medals;
    std::vector<std::string> optionalsDone;
};

Debrief debrief(const world::Level& level, const Mission& mission, float seconds,
                const Economy& economy);

// Adds a finished mission to the save and pays for it: a replay pays only what beats the best
// earlier run. Returns what was paid.
int record(SaveData& save, const std::string& missionId, const Debrief& result);

// A save from before a replay's pay was limited does not say what a mission came to. Takes the
// payout and the bonuses of the goals it lists for it.
void backfillBestPay(SaveData& save, std::span<const world::Level> levels,
                     const Economy& economy);

} // namespace ns::game
