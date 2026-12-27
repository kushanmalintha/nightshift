#include "game/progress.h"

#include "core/json_reader.h"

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

void checkVersion(core::JsonObject& object, const std::string& fileName) {
    if (const int version = object.integer("version", 0, 1000000); version != 1) {
        throw core::ConfigError(
            std::format("{}: version: expected 1, found {}", fileName, version));
    }
}

} // namespace

Economy parseEconomy(const nlohmann::json& json, const std::string& fileName,
                     std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    checkVersion(root, fileName);
    Economy economy;
    auto payouts = root.object("missionPayout");
    for (const std::string& id : payouts.keys()) {
        economy.missionPayout[id] = payouts.integer(id, 0, mostMoney);
    }
    payouts.finish();
    root.finish();
    return economy;
}

SaveData parseSave(const nlohmann::json& json, const std::string& fileName,
                   std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    checkVersion(root, fileName);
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
        mission.finish();
        save.missions[id] = std::move(record);
    }
    missions.finish();

    auto settings = root.object("settings");
    save.difficulty = settings.string("difficulty");
    settings.finish();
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
                        {"optionalsDone", record.optionalsDone}};
    }
    return {{"version", 1},
            {"money", save.money},
            {"unlockedGadgets", std::move(unlocked)},
            {"missions", std::move(missions)},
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

    result.medals = {
        {"unseen", "Unseen", !mission.everDetected()},
        {"noTakedowns", "No takedowns", mission.guardsDown() == 0},
        {"underTime", "Under target time",
         level.targetSeconds > 0.0f && seconds <= level.targetSeconds}};
    return result;
}

void record(SaveData& save, const std::string& missionId, const Debrief& result) {
    save.money = std::min(mostMoney - result.total, save.money) + result.total;
    MissionRecord& kept = save.missions[missionId];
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
}

} // namespace ns::game
