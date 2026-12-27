#include "game/campaign.h"

#include "core/json_reader.h"

#include <algorithm>
#include <format>

namespace ns::game {

Campaign parseCampaign(const nlohmann::json& json, const std::string& fileName,
                       std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        throw core::ConfigError(
            std::format("{}: version: expected 1, found {}", fileName, version));
    }
    Campaign campaign;
    for (core::JsonObject& item : root.objects("missions")) {
        CampaignMission mission;
        mission.level = item.string("level");
        for (const std::string& id : item.strings("gadgets")) {
            const auto gadget = gadgetFromId(id);
            if (!gadget) {
                throw core::ConfigError(std::format("{}: unknown gadget \"{}\"", fileName, id));
            }
            mission.gadgets.push_back(*gadget);
        }
        item.finish();
        campaign.missions.push_back(std::move(mission));
    }
    if (campaign.missions.empty()) {
        throw core::ConfigError(std::format("{}: missions: needs at least one", fileName));
    }
    root.finish();
    return campaign;
}

std::vector<bool> openMissions(std::span<const std::string> levelIds, const SaveData& save) {
    std::vector<bool> open(levelIds.size(), false);
    for (std::size_t i = 0; i < levelIds.size(); ++i) {
        if (i == 0) {
            open[i] = true;
            continue;
        }
        const auto before = save.missions.find(levelIds[i - 1]);
        open[i] = before != save.missions.end() && before->second.completed;
    }
    return open;
}

std::vector<Gadget> ownedGadgets(const Campaign& campaign, const std::vector<bool>& open,
                                 const SaveData& save) {
    std::vector<Gadget> owned = save.unlocked;
    for (std::size_t i = 0; i < campaign.missions.size() && i < open.size(); ++i) {
        if (!open[i]) {
            continue;
        }
        for (const Gadget gadget : campaign.missions[i].gadgets) {
            if (std::find(owned.begin(), owned.end(), gadget) == owned.end()) {
                owned.push_back(gadget);
            }
        }
    }
    return owned;
}

} // namespace ns::game
