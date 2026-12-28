#include "game/progress.h"

#include "core/json_reader.h"
#include "game/difficulty.h"

#include <algorithm>
#include <format>

namespace ns::game {
namespace {

constexpr int mostMoney = 2000000000;

void addOnce(std::vector<std::string>& to, const std::string& value) {
    if (std::find(to.begin(), to.end(), value) == to.end()) {
        to.push_back(value);
    }
}

int checkVersion(core::JsonObject& object, const std::string& fileName, int oldest,
                 int newest) {
    const int version = object.integer("version", 0, 1000000);
    if (version < oldest || version > newest) {
        throw core::ConfigError(
            std::format("{}: version: expected {}, found {}", fileName, newest, version));
    }
    return version;
}

// -1 for none.
int rankOf(const std::string& difficulty) {
    const auto found = difficultyFromId(difficulty);
    return found ? static_cast<int>(*found) : -1;
}

} // namespace

Economy parseEconomy(const nlohmann::json& json, const std::string& fileName,
                     std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    checkVersion(root, fileName, 2, 2);
    Economy economy;
    auto payouts = root.object("missionPayout");
    for (const std::string& id : payouts.keys()) {
        economy.missionPayout[id] = payouts.integer(id, 0, mostMoney);
    }
    payouts.finish();
    economy.upgrades = readUpgrades(root, fileName);
    root.finish();
    return economy;
}

SaveData parseSave(const nlohmann::json& json, const std::string& fileName,
                   std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    // Version 1, from before the shop, is still read.
    const int version = checkVersion(root, fileName, 1, 2);
    SaveData save;
    save.money = root.integer("money", 0, mostMoney);

    save.unlocked.clear();
    for (const std::string& id : root.strings("unlockedGadgets")) {
        if (const auto gadget = gadgetFromId(id)) {
            save.unlocked.push_back(*gadget);
        } else {
            warnings.push_back(std::format("{}: unknown gadget \"{}\"", fileName, id));
        }
    }

    auto missions = root.object("missions");
    for (const std::string& id : missions.keys()) {
        auto mission = missions.object(id);
        MissionRecord record;
        record.completed = mission.boolean("completed");
        record.bestTimeSeconds =
            static_cast<float>(mission.number("bestTimeSeconds", 0.0, 1e9));
        record.medals = mission.strings("medals");
        record.optionalsDone = mission.strings("optionalsDone");
        if (version >= 2) {
            record.bestPay = mission.integer("bestPay", 0, mostMoney);
            record.hardest = mission.string("hardest");
        } else if (record.completed) {
            record.hardest = difficultyId(Difficulty::Normal); // there was no other
        }
        mission.finish();
        save.missions[id] = std::move(record);
    }
    missions.finish();

    auto settings = root.object("settings");
    save.difficulty = settings.string("difficulty");
    if (!difficultyFromId(save.difficulty)) {
        warnings.push_back(
            std::format("{}: unknown difficulty \"{}\"", fileName, save.difficulty));
        save.difficulty = difficultyId(Difficulty::Normal);
    }
    settings.finish();
    if (version >= 2) {
        auto upgrades = root.object("upgrades");
        for (const std::string& id : upgrades.keys()) {
            save.upgrades[id] = upgrades.integer(id, 0, 1000);
        }
        upgrades.finish();
    }
    root.finish();
    return save;
}

nlohmann::json toJson(const SaveData& save) {
    nlohmann::json unlocked = nlohmann::json::array();
    for (const Gadget gadget : save.unlocked) {
        unlocked.push_back(gadgetId(gadget));
    }
    nlohmann::json missions = nlohmann::json::object();
    for (const auto& [id, record] : save.missions) {
        missions[id] = {{"completed", record.completed},
                        {"bestTimeSeconds", record.bestTimeSeconds},
                        {"medals", record.medals},
                        {"optionalsDone", record.optionalsDone},
                        {"bestPay", record.bestPay},
                        {"hardest", record.hardest}};
    }
    nlohmann::json upgrades = nlohmann::json::object();
    for (const auto& [id, level] : save.upgrades) {
        upgrades[id] = level;
    }
    return {{"version", 2},
            {"money", save.money},
            {"unlockedGadgets", std::move(unlocked)},
            {"missions", std::move(missions)},
            {"upgrades", std::move(upgrades)},
            {"settings", {{"difficulty", save.difficulty}}}};
}

Debrief debrief(const world::Level& level, const Mission& mission, float seconds,
                const Economy& economy) {
    Debrief result;
    result.seconds = seconds;
    const auto payout = economy.missionPayout.find(level.id);
    result.pay.push_back(
        {"Mission payout", payout != economy.missionPayout.end() ? payout->second : 0});

    const auto optional = mission.optional();
    for (std::size_t i = 0; i < optional.size(); ++i) {
        const bool done = mission.optionalStates()[i].done;
        result.pay.push_back({optional[i].text, done ? optional[i].bonus : 0});
        if (done) {
            result.optionalsDone.push_back(optional[i].id);
        }
    }
    if (mission.lootValue() > 0) {
        result.pay.push_back({"Loot", mission.lootValue()});
    }
    for (const PayLine& line : result.pay) {
        result.total += line.money;
    }
    result.paid = result.total;

    result.medals = {
        {"unseen", "Unseen", !mission.everDetected()},
        {"noTakedowns", "No takedowns", mission.guardsDown() == 0},
        {"underTime", "Under target time",
         level.targetSeconds > 0.0f && seconds <= level.targetSeconds}};
    return result;
}

int record(SaveData& save, const std::string& missionId, const Debrief& result) {
    MissionRecord& kept = save.missions[missionId];
    const int paid = std::max(0, result.total - kept.bestPay);
    save.money = std::min(mostMoney - paid, save.money) + paid;
    kept.bestPay = std::max(kept.bestPay, result.total);
    if (rankOf(result.difficulty) > rankOf(kept.hardest)) {
        kept.hardest = result.difficulty;
    }
    if (!kept.completed || result.seconds < kept.bestTimeSeconds) {
        kept.bestTimeSeconds = result.seconds;
    }
    kept.completed = true;
    for (const Medal& medal : result.medals) {
        if (medal.earned) {
            addOnce(kept.medals, medal.id);
        }
    }
    for (const std::string& id : result.optionalsDone) {
        addOnce(kept.optionalsDone, id);
    }
    return paid;
}

void backfillBestPay(SaveData& save, std::span<const world::Level> levels,
                     const Economy& economy) {
    for (const world::Level& level : levels) {
        const auto found = save.missions.find(level.id);
        if (found == save.missions.end() || !found->second.completed ||
            found->second.bestPay > 0) {
            continue;
        }
        MissionRecord& record = found->second;
        const auto payout = economy.missionPayout.find(level.id);
        int pay = payout != economy.missionPayout.end() ? payout->second : 0;
        for (const world::Objective& goal : level.optionals) {
            if (std::find(record.optionalsDone.begin(), record.optionalsDone.end(), goal.id) !=
                record.optionalsDone.end()) {
                pay += goal.bonus;
            }
        }
        record.bestPay = pay;
    }
}

} // namespace ns::game
