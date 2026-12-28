// The screens between missions, and what is kept of them.
#include "core/json_reader.h"
#include "game/campaign.h"
#include "game/flow.h"
#include "game/progress.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace ns;
using game::Command;
using game::Flow;
using game::FlowEvent;
using game::Gadget;
using game::Screen;

namespace {

const std::vector<Gadget> everything{Gadget::Baton, Gadget::DartPistol, Gadget::Coin,
                                     Gadget::Lockpick, Gadget::Grapple};

std::vector<world::EntryPoint> twoEntries() {
    std::vector<world::EntryPoint> entries{{"roof", "Roof vent"}, {"ledge", "Window ledge"}};
    entries[1].requires_ = {"grapple"};
    return entries;
}

std::size_t find(const Flow& flow, Command command, std::size_t index = 0) {
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].command == command && items[i].index == index) {
            return i;
        }
    }
    FAIL("no such item on this screen");
    return 0;
}

FlowEvent pick(Flow& flow, Command command, std::size_t index = 0) {
    return flow.choose(find(flow, command, index));
}

FlowEvent pick(Flow& flow, Gadget gadget) {
    return pick(flow, Command::ToggleGadget, static_cast<std::size_t>(gadget));
}

} // namespace

TEST_CASE("from the main menu through the briefing and loadout into the mission") {
    Flow flow(twoEntries(), everything, false);
    CHECK(flow.screen() == Screen::MainMenu);
    CHECK(flow.items().front().command == Command::NewGame); // nothing to continue

    CHECK(flow.chooseFocused() == FlowEvent::NewGame);
    CHECK(flow.screen() == Screen::Briefing);
    CHECK(flow.items()[flow.focus()].command == Command::ToLoadout);
    CHECK(flow.chooseFocused() == FlowEvent::None);
    CHECK(flow.screen() == Screen::Loadout);
    CHECK(flow.chooseFocused() == FlowEvent::StartMission);
    CHECK(flow.screen() == Screen::Playing);
    CHECK(flow.loadout() == game::defaultLoadout);
}

TEST_CASE("an entry point that needs the hook cannot be started without it") {
    Flow flow(twoEntries(), everything, true);
    pick(flow, Command::Continue);
    pick(flow, Command::SelectEntry, 1);
    pick(flow, Command::ToLoadout);

    CHECK(flow.missing() == Gadget::Grapple);
    CHECK(pick(flow, Command::Start) == FlowEvent::None);
    CHECK(flow.screen() == Screen::Loadout);

    CHECK_FALSE(flow.items()[find(flow, Command::ToggleGadget, 4)].enabled); // four are taken
    pick(flow, Gadget::Baton);
    pick(flow, Gadget::Grapple);
    CHECK_FALSE(flow.missing());
    CHECK(pick(flow, Command::Start) == FlowEvent::StartMission);
    CHECK(flow.entry() == 1);
    CHECK(flow.loadout() == game::Loadout{Gadget::DartPistol, Gadget::Coin, Gadget::Lockpick,
                                          Gadget::Grapple});
}

TEST_CASE("three gadgets are not enough to start") {
    Flow flow(twoEntries(), everything, true);
    pick(flow, Command::Continue);
    pick(flow, Command::ToLoadout);
    pick(flow, Gadget::Coin);
    CHECK(pick(flow, Command::Start) == FlowEvent::None);
}

TEST_CASE("an entry whose gadget is not owned is closed at the briefing") {
    Flow flow(twoEntries(), {Gadget::Baton, Gadget::Coin}, true);
    pick(flow, Command::Continue);
    CHECK_FALSE(flow.items()[find(flow, Command::SelectEntry, 1)].enabled);
}

TEST_CASE("pausing, failing and finishing lead back where they should") {
    Flow flow(twoEntries(), everything, true);
    flow.startPlaying();

    flow.escape();
    CHECK(flow.screen() == Screen::Paused);
    flow.escape();
    CHECK(flow.screen() == Screen::Playing);
    flow.escape();
    CHECK(pick(flow, Command::RestartCheckpoint) == FlowEvent::RestartCheckpoint);

    flow.missionFailed();
    CHECK(flow.screen() == Screen::Failed);
    CHECK(flow.chooseFocused() == FlowEvent::RestartCheckpoint);
    CHECK(flow.screen() == Screen::Playing);

    flow.missionComplete();
    CHECK(flow.screen() == Screen::Debrief);
    CHECK(flow.chooseFocused() == FlowEvent::LeaveMission);
    CHECK(flow.screen() == Screen::MainMenu);

    flow.missionFailed(); // nothing is being played
    CHECK(flow.screen() == Screen::MainMenu);
}

TEST_CASE("a new game over a save has to be chosen twice") {
    Flow flow(twoEntries(), everything, true);
    CHECK(pick(flow, Command::NewGame) == FlowEvent::None);
    CHECK(flow.confirmingNewGame());
    flow.moveFocus(1);
    CHECK_FALSE(flow.confirmingNewGame()); // looked away

    CHECK(pick(flow, Command::NewGame) == FlowEvent::None);
    CHECK(pick(flow, Command::NewGame) == FlowEvent::NewGame);
}

TEST_CASE("the focus goes round") {
    Flow flow(twoEntries(), everything, true);
    flow.moveFocus(-1);
    CHECK(flow.items()[flow.focus()].command == Command::Quit);
    flow.moveFocus(1);
    CHECK(flow.items()[flow.focus()].command == Command::Continue);
}

TEST_CASE("a save reads back as it was written") {
    game::SaveData save;
    save.money = 8500;
    save.unlocked = {Gadget::Baton, Gadget::Grapple};
    save.missions["mission_01"] = {true, 912.5f, {"unseen"}, {"unseen", "no_harm"}};

    std::vector<std::string> warnings;
    const game::SaveData read = game::parseSave(game::toJson(save), "save", warnings);

    CHECK(warnings.empty());
    CHECK(read.money == 8500);
    CHECK(read.unlocked == save.unlocked);
    CHECK(read.difficulty == "normal");
    REQUIRE(read.missions.count("mission_01") == 1);
    const game::MissionRecord& record = read.missions.at("mission_01");
    CHECK(record.completed);
    CHECK(record.bestTimeSeconds == doctest::Approx(912.5f));
    CHECK(record.medals == std::vector<std::string>{"unseen"});
    CHECK(record.optionalsDone.size() == 2);
}

TEST_CASE("a broken save is refused") {
    std::vector<std::string> warnings;
    CHECK_THROWS_AS(game::parseSave(nlohmann::json::parse(R"({"version": 9})"), "save", warnings),
                    core::ConfigError);
    CHECK_THROWS_AS(game::parseSave(nlohmann::json::parse(R"({"version": 1, "money": "lots"})"),
                                    "save", warnings),
                    core::ConfigError);
}

TEST_CASE("a finished mission is paid, judged and recorded") {
    std::vector<std::string> warnings;
    const game::Economy economy =
        game::parseEconomy(test::shippedJson("economy.json"), "economy.json", warnings);
    CHECK(warnings.empty());

    world::Level level;
    level.id = "mission_01";
    level.targetSeconds = 900.0f;
    level.items = {{"cash", world::ItemType::Loot, "cash", {}, 300, ""}};
    level.optionals = {{"unseen", world::ObjectiveType::NeverDetected, "Unseen", {}, 0, 2000},
                       {"gentle", world::ObjectiveType::NoHarm, "Gentle", {}, 0, 1000}};
    level.zones = {{"exit", {-1, -1, -1}, {1, 1, 1}}};
    level.objectives = {{"out", world::ObjectiveType::Escape, "Leave", {0}}};

    game::Mission mission(level);
    mission.guardDown();
    mission.took(0);
    mission.update({0, 0, 0}, 0.1f);
    REQUIRE(mission.complete());

    const game::Debrief result = game::debrief(level, mission, 1000.0f, economy);
    CHECK(result.total == 5000 + 2000 + 300);
    CHECK(result.optionalsDone == std::vector<std::string>{"unseen"});
    REQUIRE(result.medals.size() == 3);
    CHECK(result.medals[0].earned);       // unseen
    CHECK_FALSE(result.medals[1].earned); // a guard was knocked out
    CHECK_FALSE(result.medals[2].earned); // too slow

    game::SaveData save;
    CHECK(game::record(save, level.id, result) == 7300);
    // The same again is paid nothing: only more than the best run so far is.
    CHECK(game::record(save, level.id, game::debrief(level, mission, 800.0f, economy)) == 0);
    CHECK(save.money == 7300);
    CHECK(save.missions.at("mission_01").bestTimeSeconds == doctest::Approx(800.0f));
    CHECK(save.missions.at("mission_01").medals ==
          std::vector<std::string>{"unseen", "underTime"});
}

namespace {

std::vector<game::FlowMission> twoMissions(bool secondOpen) {
    return {{twoEntries(), true}, {{{"gate", "Dock gate"}}, secondOpen}};
}

} // namespace

TEST_CASE("with more than one mission, one is chosen before its briefing") {
    Flow flow(twoMissions(true), everything, true);
    pick(flow, Command::Continue);
    CHECK(flow.screen() == Screen::Missions);
    CHECK(flow.items()[flow.focus()].index == 1); // the one furthest on
    CHECK(flow.items()[flow.focus()].command == Command::SelectMission);

    CHECK(flow.chooseFocused() == FlowEvent::None);
    CHECK(flow.screen() == Screen::Briefing);
    CHECK(flow.mission() == 1);
    CHECK(flow.entries().size() == 1);
    CHECK(flow.entries().front().id == "gate");

    pick(flow, Command::Back);
    CHECK(flow.screen() == Screen::Missions);
    pick(flow, Command::SelectMission, 0);
    CHECK(flow.entries().size() == 2);
    flow.escape();
    flow.escape();
    CHECK(flow.screen() == Screen::MainMenu);
}

TEST_CASE("a mission is locked until the save opens it, and a new game locks it again") {
    Flow flow(twoMissions(false), everything, true);
    pick(flow, Command::Continue);
    CHECK_FALSE(flow.items()[find(flow, Command::SelectMission, 1)].enabled);
    CHECK(pick(flow, Command::SelectMission, 1) == FlowEvent::None);
    CHECK(flow.screen() == Screen::Missions);

    flow.setProgress({true, true}, everything);
    CHECK(flow.items()[find(flow, Command::SelectMission, 1)].enabled);
    pick(flow, Command::SelectMission, 1);
    flow.escape();
    flow.escape();

    pick(flow, Command::NewGame);
    CHECK(pick(flow, Command::NewGame) == FlowEvent::NewGame);
    CHECK(flow.screen() == Screen::Briefing);
    CHECK(flow.mission() == 0);
    CHECK_FALSE(flow.open(1));
}

TEST_CASE("a gadget that is no longer owned drops out of the loadout") {
    std::vector<Gadget> withSmoke = everything;
    withSmoke.push_back(Gadget::SmokeBomb);
    Flow flow(twoMissions(true), withSmoke, true);
    pick(flow, Command::Continue);
    pick(flow, Command::SelectMission, 0);
    pick(flow, Command::ToLoadout);
    pick(flow, Gadget::Baton);
    pick(flow, Gadget::SmokeBomb);
    CHECK(flow.selected(Gadget::SmokeBomb));

    flow.setProgress({true, false}, everything);
    CHECK_FALSE(flow.selected(Gadget::SmokeBomb));
    CHECK(flow.selectedCount() == game::slotCount - 1);
}

TEST_CASE("the campaign opens a mission when the one before it is done") {
    std::vector<std::string> warnings;
    const game::Campaign campaign =
        game::parseCampaign(test::shippedJson("campaign.json"), "campaign.json", warnings);
    CHECK(warnings.empty());
    REQUIRE(campaign.missions.size() >= 2);
    for (const game::CampaignMission& mission : campaign.missions) {
        CHECK(std::filesystem::exists(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" /
                                      mission.level));
    }

    const std::vector<std::string> ids{"mission_01", "mission_02"};
    game::SaveData save;
    CHECK(game::openMissions(ids, save) == std::vector<bool>{true, false});
    const auto has = [](const std::vector<Gadget>& owned, Gadget gadget) {
        return std::find(owned.begin(), owned.end(), gadget) != owned.end();
    };
    CHECK_FALSE(has(game::ownedGadgets(campaign, game::openMissions(ids, save), save),
                    Gadget::SmokeBomb));

    save.missions["mission_01"].completed = true;
    CHECK(game::openMissions(ids, save) == std::vector<bool>{true, true});
    const auto owned = game::ownedGadgets(campaign, game::openMissions(ids, save), save);
    CHECK(has(owned, Gadget::SmokeBomb));
    CHECK(has(owned, Gadget::Jammer));
    CHECK(has(owned, Gadget::Grapple));
    CHECK(std::count(owned.begin(), owned.end(), Gadget::Baton) == 1);
}

TEST_CASE("a mission left part way is offered first, and gone on with as it was chosen") {
    Flow flow(twoEntries(), everything, true);
    CHECK(flow.items().front().command == Command::Continue);

    flow.setResumable(true);
    CHECK(flow.items().front().command == Command::ResumeMission);
    CHECK(flow.items()[flow.focus()].command == Command::ResumeMission);
    CHECK(pick(flow, Command::ResumeMission) == FlowEvent::ResumeMission);
    CHECK(flow.screen() == Screen::MainMenu); // until the mission is there to be shown

    const game::Loadout taken{Gadget::Baton, Gadget::Coin, Gadget::Lockpick, Gadget::Grapple};
    flow.select(0, 1, taken);
    flow.startPlaying();
    CHECK(flow.screen() == Screen::Playing);
    CHECK(flow.entry() == 1);
    CHECK(flow.loadout() == taken);

    flow.setResumable(false); // it was finished
    flow.missionComplete();
    CHECK(flow.screen() == Screen::Debrief);
}
