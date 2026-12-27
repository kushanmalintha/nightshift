#pragma once

#include "game/inventory.h"
#include "game/progress.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace ns::game {

// One job of the campaign.
struct CampaignMission {
    std::string level;           // its file, inside data/
    std::vector<Gadget> gadgets; // that become the player's once it can be played
};

// Contents of data/campaign.json: the missions, in the order they are played.
struct Campaign {
    std::vector<CampaignMission> missions;
};

// Throws core::ConfigError for missing or unusable fields.
Campaign parseCampaign(const nlohmann::json& json, const std::string& fileName,
                       std::vector<std::string>& warnings);

// Which missions can be played: the first, and each one whose predecessor has been
// completed. levelIds are the ids of their levels, in campaign order.
std::vector<bool> openMissions(std::span<const std::string> levelIds, const SaveData& save);

// The gadgets the player has: those of the save and those the open missions bring.
std::vector<Gadget> ownedGadgets(const Campaign& campaign, const std::vector<bool>& open,
                                 const SaveData& save);

} // namespace ns::game
