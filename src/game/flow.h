#pragma once

#include "game/difficulty.h"
#include "game/inventory.h"
#include "world/level.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ns::game {

enum class Screen {
    MainMenu, Missions, Briefing, Loadout, Playing, Paused, Failed, Debrief, Settings, Shop
};

enum class Command {
    Continue,
    NewGame,
    Quit,
    Back,
    SelectMission, // index: the mission
    SelectEntry,  // index: the entry point
    ToLoadout,
    ToggleGadget, // index: the gadget
    Start,
    Resume,
    RestartCheckpoint,
    Abandon,
    FinishDebrief,
    OpenSettings, // from the main menu or the pause menu
    SelectDifficulty, // index: the difficulty
    OpenShop,         // from the jobs
    Buy,              // index: the upgrade
    ResumeMission,    // the one left part way
};

// Something on a screen that can be chosen.
struct MenuItem {
    Command command = Command::Back;
    std::size_t index = 0;
    std::string label;
    bool enabled = true;
};

// What choosing something asks of whoever runs the game.
enum class FlowEvent {
    None,
    Quit,
    NewGame,      // start the save afresh
    StartMission, // with entry() and loadout()
    RestartCheckpoint,
    LeaveMission, // the mission being played is over
    Buy,          // purchase()
    ResumeMission, // then select() and startPlaying()
};

// A mission as the menus need to know it.
struct FlowMission {
    std::vector<world::EntryPoint> entries;
    bool open = true; // it can be played
};

// An upgrade as the shop's menu needs to know it.
struct FlowOffer {
    std::string name;
    bool canBuy = false;
};

// The screens of the game and the way between them (GDD section 3). Holds no window, so that
// it can be tested.
class Flow {
public:
    // hasSave: there is progress to continue. With only one mission there is no screen to
    // choose it on.
    Flow(std::vector<FlowMission> missions, std::vector<Gadget> unlocked, bool hasSave);
    Flow(std::vector<world::EntryPoint> entries, std::vector<Gadget> unlocked, bool hasSave)
        : Flow(std::vector<FlowMission>{{std::move(entries)}}, std::move(unlocked), hasSave) {}

    // What the save has got to: which missions can be played and the gadgets owned.
    void setProgress(const std::vector<bool>& open, std::vector<Gadget> unlocked);
    // Whether there is a mission left part way, to offer on the main menu.
    void setResumable(bool resumable);
    // Makes these the chosen mission, way in and gadgets, as for one that is gone on with.
    void select(std::size_t mission, std::size_t entry, const Loadout& loadout);
    // What the shop sells, and which of it can be bought now.
    void setShop(std::vector<FlowOffer> offers) { offers_ = std::move(offers); }
    // The upgrade to be bought, after FlowEvent::Buy.
    std::size_t purchase() const { return purchase_; }
    // The one chosen once, waiting to be chosen again.
    std::optional<std::size_t> confirmingPurchase() const { return confirmingPurchase_; }
    // Chosen at the briefing, and kept from one to the next.
    Difficulty difficulty() const { return difficulty_; }
    void setDifficulty(Difficulty difficulty) { difficulty_ = difficulty; }
    std::size_t mission() const { return mission_; } // the one chosen
    std::size_t missionCount() const { return missions_.size(); }
    bool open(std::size_t mission) const { return missions_[mission].open; }

    Screen screen() const { return screen_; }
    std::vector<MenuItem> items() const; // of this screen, in focus order
    std::size_t focus() const { return focus_; }
    void setFocus(std::size_t item);
    void moveFocus(int by); // round and round

    FlowEvent choose(std::size_t item);
    FlowEvent chooseFocused() { return choose(focus_); }
    FlowEvent escape(); // the Esc key
    // Back from the settings to the screen they were opened from, with its button in focus.
    // What is on the settings screen is not the flow's (game::SettingsPage).
    void closeSettings();

    void missionFailed();
    void missionComplete();
    void startPlaying(); // past the menus, as --level does

    std::size_t entry() const { return entry_; }
    const std::vector<world::EntryPoint>& entries() const { return missions_[mission_].entries; }
    bool selected(Gadget gadget) const;
    std::size_t selectedCount() const;
    bool unlocked(Gadget gadget) const;
    // In slot order. Only of use when selectedCount() == slotCount.
    Loadout loadout() const;
    // The gadget the chosen entry point needs and the loadout does not hold.
    std::optional<Gadget> missing() const;
    bool confirmingNewGame() const { return confirming_; }

private:
    void show(Screen screen);
    void leaveShop();

    std::vector<FlowMission> missions_;
    std::size_t mission_ = 0;
    std::vector<Gadget> unlocked_;
    std::vector<bool> chosen_; // per gadget
    Screen screen_ = Screen::MainMenu;
    Screen before_ = Screen::MainMenu; // the one the settings were opened from
    std::size_t focus_ = 0;
    std::size_t entry_ = 0;
    bool hasSave_ = false;
    bool resumable_ = false;
    bool confirming_ = false; // New Game was chosen once, over a save
    std::vector<FlowOffer> offers_;
    std::optional<std::size_t> confirmingPurchase_;
    std::size_t purchase_ = 0;
    Difficulty difficulty_ = Difficulty::Normal;
};

} // namespace ns::game
