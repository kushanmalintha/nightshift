#include "game/gadget_config.h"
#include "game/inventory.h"
#include "scene.h"

#include <doctest/doctest.h>

using namespace ns;
using namespace ns::test;
using game::Gadget;

TEST_CASE("the shipped carry limits are those of the design") {
    const game::CarryLimits limits = shippedPlayer().carryLimits;
    CHECK(limits.coins == 10);
    CHECK(limits.lockpicks == 3);
    CHECK(limits.darts == 6);
}

TEST_CASE("an inventory starts full and keeps within its limits") {
    game::Inventory inventory({10, 3, 6});
    CHECK(inventory.count(Gadget::Coin) == 10);
    CHECK(inventory.add(Gadget::Coin, 5) == 0);

    CHECK(inventory.take(Gadget::Coin));
    CHECK(inventory.take(Gadget::Coin));
    CHECK(inventory.add(Gadget::Coin, 5) == 2);
    CHECK(inventory.count(Gadget::Coin) == 10);

    for (int i = 0; i < 6; ++i) {
        CHECK(inventory.take(Gadget::DartPistol));
    }
    CHECK_FALSE(inventory.take(Gadget::DartPistol));
    CHECK_FALSE(inventory.has(Gadget::DartPistol));
    CHECK(inventory.count(Gadget::DartPistol) == 0);
}

TEST_CASE("the baton is never used up") {
    game::Inventory inventory({0, 0, 0});
    CHECK_FALSE(game::Inventory::counted(Gadget::Baton));
    CHECK(inventory.has(Gadget::Baton));
    CHECK(inventory.take(Gadget::Baton));
}

TEST_CASE("the shipped gadgets load, with the times of the design") {
    const game::GadgetSettings settings = shippedGadgets();
    CHECK(settings.baton.takedownSeconds == doctest::Approx(1.5f));
    CHECK(settings.dart.sleepSeconds == doctest::Approx(1.0f));
    CHECK(settings.dart.range == doctest::Approx(20.0f));
    CHECK(game::pickSeconds(settings.lockpick, 1, false) == doctest::Approx(3.0f));
    CHECK(game::pickSeconds(settings.lockpick, 3, false) == doctest::Approx(8.0f));
    CHECK(game::pickSeconds(settings.lockpick, 3, true) == doctest::Approx(16.0f));
}

TEST_CASE("gadget settings reject an unknown version and no lock times") {
    std::vector<std::string> warnings;
    auto json = shippedJson("gadgets.json");
    json["version"] = 2;
    CHECK_THROWS_AS(game::parseGadgetSettings(json, "gadgets.json", warnings), core::ConfigError);
    json = shippedJson("gadgets.json");
    json["gadgets"]["lockpick"]["pickSecondsByTier"] = nlohmann::json::array();
    CHECK_THROWS_AS(game::parseGadgetSettings(json, "gadgets.json", warnings), core::ConfigError);
}
