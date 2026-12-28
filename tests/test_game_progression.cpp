// Money, upgrades, replays and difficulty (GDD sections 11 and 12).
#include "core/json_reader.h"
#include "game/difficulty.h"
#include "game/flow.h"
#include "game/progress.h"
#include "game/upgrades.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace ns;
using game::Command;
using game::Difficulty;
using game::Flow;
using game::FlowEvent;
using game::Gadget;
using game::OfferState;
using game::Screen;

namespace {

const std::vector<Gadget> starting{Gadget::Baton, Gadget::DartPistol, Gadget::Coin,
                                   Gadget::Lockpick, Gadget::Grapple};

game::Economy shippedEconomy() {
    std::vector<std::string> warnings;
    game::Economy economy =
        game::parseEconomy(test::shippedJson("economy.json"), "economy.json", warnings);
    CHECK(warnings.empty());
    return economy;
}

const game::Upgrade& upgradeNamed(const game::Economy& economy, const std::string& id) {
    const auto found =
        std::find_if(economy.upgrades.begin(), economy.upgrades.end(),
                     [&id](const game::Upgrade& upgrade) { return upgrade.id == id; });
    REQUIRE(found != economy.upgrades.end());
    return *found;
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

game::Debrief paying(int total, Difficulty difficulty = Difficulty::Normal) {
    game::Debrief result;
    result.total = total;
    result.paid = total;
    result.seconds = 100.0f;
    result.difficulty = game::difficultyId(difficulty);
    return result;
}

} // namespace

TEST_CASE("a replay pays only what beats the best run so far") {
    game::SaveData save;
    CHECK(game::record(save, "mission_01", paying(6000)) == 6000);
    CHECK(game::record(save, "mission_01", paying(5000)) == 0); // a worse run takes nothing
    CHECK(game::record(save, "mission_01", paying(8500)) == 2500);
    CHECK(save.money == 8500);
    CHECK(save.missions.at("mission_01").bestPay == 8500);

    CHECK(game::record(save, "mission_02", paying(7500)) == 7500); // each job by itself
    CHECK(save.money == 16000);
}

TEST_CASE("the hardest difficulty a job was finished on is kept") {
    game::SaveData save;
    game::record(save, "m", paying(1, Difficulty::Easy));
    CHECK(save.missions.at("m").hardest == "easy");
    game::record(save, "m", paying(1, Difficulty::Hard));
    CHECK(save.missions.at("m").hardest == "hard");
    game::record(save, "m", paying(1, Difficulty::Normal));
    CHECK(save.missions.at("m").hardest == "hard");
}

TEST_CASE("upgrades and the best pay are written and read back") {
    game::SaveData save;
    save.money = 100;
    save.difficulty = "hard";
    save.upgrades = {{"darts", 2}, {"soles", 1}};
    save.missions["mission_01"] = {true, 90.0f, {"unseen"}, {}, 7000, "hard"};

    std::vector<std::string> warnings;
    const game::SaveData read = game::parseSave(game::toJson(save), "save", warnings);

    CHECK(warnings.empty());
    CHECK(read.upgrades == save.upgrades);
    CHECK(read.difficulty == "hard");
    CHECK(read.missions.at("mission_01").bestPay == 7000);
    CHECK(read.missions.at("mission_01").hardest == "hard");
}

TEST_CASE("a save from before the shop is read, and its jobs are not paid for twice") {
    const auto old = nlohmann::json::parse(R"({
        "version": 1, "money": 9000, "unlockedGadgets": ["coin"],
        "missions": {"mission_01": {"completed": true, "bestTimeSeconds": 500,
                                    "medals": [], "optionalsDone": ["unseen"]}},
        "settings": {"difficulty": "normal"}
    })");
    std::vector<std::string> warnings;
    game::SaveData save = game::parseSave(old, "save", warnings);
    CHECK(warnings.empty());
    CHECK(save.money == 9000);
    CHECK(save.upgrades.empty());
    CHECK(save.missions.at("mission_01").hardest == "normal");

    world::Level level;
    level.id = "mission_01";
    level.optionals = {{"unseen", world::ObjectiveType::NeverDetected, "Unseen", {}, 0, 2000},
                       {"gentle", world::ObjectiveType::NoHarm, "Gentle", {}, 0, 1000}};
    game::backfillBestPay(save, std::vector<world::Level>{level}, shippedEconomy());
    CHECK(save.missions.at("mission_01").bestPay == 5000 + 2000);
    CHECK(game::record(save, "mission_01", paying(7000)) == 0);
}

TEST_CASE("an upgrade is bought level by level while there is the money") {
    const game::Economy economy = shippedEconomy();
    const game::Upgrade& darts = upgradeNamed(economy, "darts");
    REQUIRE(darts.levels.size() == 2);
    game::UpgradeLevels bought;
    int money = darts.levels[0].price;

    CHECK(game::offerState(darts, bought, money, starting) == OfferState::Buyable);
    CHECK(game::buy(darts, bought, money, starting));
    CHECK(money == 0);
    CHECK(game::levelOf(darts, bought) == 1);

    CHECK(game::offerState(darts, bought, money, starting) == OfferState::TooDear);
    CHECK_FALSE(game::buy(darts, bought, money, starting));

    money = darts.levels[1].price + 5;
    CHECK(game::buy(darts, bought, money, starting));
    CHECK(money == 5);
    money = 1000000;
    CHECK(game::offerState(darts, bought, money, starting) == OfferState::Complete);
    CHECK_FALSE(game::buy(darts, bought, money, starting));
}

TEST_CASE("nothing is sold for a gadget that is not the player's yet") {
    const game::Economy economy = shippedEconomy();
    const game::Upgrade& gas = upgradeNamed(economy, "gas");
    game::UpgradeLevels bought;
    int money = 1000000;
    CHECK(game::offerState(gas, bought, money, starting) == OfferState::NotOwned);
    CHECK_FALSE(game::buy(gas, bought, money, starting));
    CHECK(bought.empty());
}

TEST_CASE("what is bought changes what is carried, picking and footsteps") {
    const game::Economy economy = shippedEconomy();
    const game::CarryLimits plain = test::shippedPlayer().carryLimits;
    const game::LockpickSettings picks = test::shippedGadgets().lockpick;
    const game::NoiseSettings steps = test::shippedNoise();

    game::CarryLimits carry = plain;
    game::LockpickSettings lockpick = picks;
    game::NoiseSettings noise = steps;
    game::applyUpgrades(economy.upgrades, {}, carry, lockpick, noise);
    CHECK(carry.darts == plain.darts);
    CHECK(noise.walk == steps.walk);

    game::applyUpgrades(economy.upgrades, {{"darts", 2}, {"picks", 1}, {"soles", 2}}, carry,
                        lockpick, noise);
    CHECK(carry.darts == plain.darts + 4); // the level's own figure, not the levels added up
    CHECK(carry.coins == plain.coins);
    CHECK(lockpick.pickSecondsByTier[0] == doctest::Approx(picks.pickSecondsByTier[0] * 0.75f));
    CHECK(noise.walk == doctest::Approx(steps.walk * 0.7f));
    CHECK(noise.run == doctest::Approx(steps.run * 0.7f));
    CHECK(noise.land == doctest::Approx(steps.land * 0.7f));
    CHECK(noise.coin == steps.coin); // only footsteps
}

TEST_CASE("difficulty changes how fast guards and cameras become sure") {
    std::vector<std::string> warnings;
    const game::DifficultySettings settings = game::parseDifficultySettings(
        test::shippedJson("difficulty.json"), "difficulty.json", warnings);
    CHECK(warnings.empty());
    CHECK(settings.of(Difficulty::Easy).detectionSpeed == doctest::Approx(0.7f));
    CHECK(settings.of(Difficulty::Normal).detectionSpeed == doctest::Approx(1.0f));
    CHECK(settings.of(Difficulty::Hard).detectionSpeed == doctest::Approx(1.4f));

    const ai::GuardSettings plain = test::shippedGuards();
    ai::GuardSettings hard = plain;
    game::applyDifficulty(settings.of(Difficulty::Hard), hard);
    CHECK(hard.types.at("patrol").vision.detectSecondsAtFullLight5m ==
          doctest::Approx(plain.types.at("patrol").vision.detectSecondsAtFullLight5m / 1.4f));
    REQUIRE(hard.camera);
    CHECK(hard.camera->vision.detectSecondsAtFullLight5m ==
          doctest::Approx(plain.camera->vision.detectSecondsAtFullLight5m / 1.4f));
}

TEST_CASE("easy and hard change who is there and where the checkpoints are") {
    world::Level level;
    level.guards = {{"a", "patrol"}, {"b", "patrol"}};
    level.guards[1].notOnEasy = true;
    level.hardGuards = {{"c", "patrol"}};
    level.checkpoints = {{"x"}, {"y"}};
    level.checkpoints[1].notOnHard = true;
    level.easyCheckpoints = {{"z"}};

    const world::Level easy = game::atDifficulty(level, Difficulty::Easy);
    CHECK(easy.guards.size() == 1);
    CHECK(easy.checkpoints.size() == 3);
    const world::Level normal = game::atDifficulty(level, Difficulty::Normal);
    CHECK(normal.guards.size() == 2);
    CHECK(normal.checkpoints.size() == 2);
    const world::Level hard = game::atDifficulty(level, Difficulty::Hard);
    CHECK(hard.guards.size() == 3);
    REQUIRE(hard.checkpoints.size() == 1);
    CHECK(hard.checkpoints[0].id == "x");
}

TEST_CASE("the difficulty is chosen at the briefing and stays chosen") {
    Flow flow(std::vector<world::EntryPoint>{{"roof", "Roof vent"}}, starting, true);
    CHECK(flow.difficulty() == Difficulty::Normal);
    pick(flow, Command::Continue);
    CHECK(flow.items()[flow.focus()].command == Command::ToLoadout); // still the way onward
    pick(flow, Command::SelectDifficulty, static_cast<std::size_t>(Difficulty::Hard));
    CHECK(flow.difficulty() == Difficulty::Hard);
    CHECK(flow.screen() == Screen::Briefing);
    pick(flow, Command::Back);
    pick(flow, Command::Continue);
    CHECK(flow.difficulty() == Difficulty::Hard);
}

TEST_CASE("the shop is reached from the jobs, and a purchase is chosen twice") {
    Flow flow(std::vector<game::FlowMission>{{{{"a", "A"}}}, {{{"b", "B"}}}}, starting, true);
    flow.setShop({{"Dart pouch", true}, {"Coin purse", true}, {"Gas satchel", false}});
    pick(flow, Command::Continue);
    pick(flow, Command::OpenShop);
    CHECK(flow.screen() == Screen::Shop);

    CHECK(pick(flow, Command::Buy, 0) == FlowEvent::None);
    CHECK(flow.confirmingPurchase() == std::size_t{0});
    flow.moveFocus(1); // looked away
    CHECK_FALSE(flow.confirmingPurchase());

    CHECK(pick(flow, Command::Buy, 0) == FlowEvent::None);
    CHECK(pick(flow, Command::Buy, 1) == FlowEvent::None); // another: asked afresh
    CHECK(pick(flow, Command::Buy, 1) == FlowEvent::Buy);
    CHECK(flow.purchase() == 1);
    CHECK_FALSE(flow.confirmingPurchase());

    CHECK(pick(flow, Command::Buy, 2) == FlowEvent::None); // cannot be bought
    CHECK_FALSE(flow.confirmingPurchase());

    flow.escape();
    CHECK(flow.screen() == Screen::Missions);
    CHECK(flow.items()[flow.focus()].command == Command::OpenShop);
}
