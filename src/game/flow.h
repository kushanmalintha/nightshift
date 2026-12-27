#pragma once

#include "game/inventory.h"
#include "world/level.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ns::game {

enum class Screen { MainMenu, Briefing, Loadout, Playing, Paused, Failed, Debrief };

enum class Command {
    Continue,
    NewGame,
    Quit,
    Back,
    SelectEntry,  // index: the entry point
    ToLoadout,
    ToggleGadget, // index: the gadget
    Start,
    Resume,
    RestartCheckpoint,
    Abandon,
    FinishDebrief,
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
};

// The screens of the game and the way between them (GDD section 3). Holds no window, so that
// it can be tested.
class Flow {
public:
    // hasSave: there is progress to continue.
    Flow(std::vector<world::EntryPoint> entries, std::vector<Gadget> unlocked, bool hasSave);

    Screen screen() const { return screen_; }
    std::vector<MenuItem> items() const; // of this screen, in focus order
    std::size_t focus() const { return focus_; }
    void setFocus(std::size_t item);
    void moveFocus(int by); // round and round

    FlowEvent choose(std::size_t item);
    FlowEvent chooseFocused() { return choose(focus_); }
    FlowEvent escape(); // the Esc key

    void missionFailed();
    void missionComplete();
    void startPlaying(); // past the menus, as --level does

    std::size_t entry() const { return entry_; }
    const std::vector<world::EntryPoint>& entries() const { return entries_; }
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

    std::vector<world::EntryPoint> entries_;
    std::vector<Gadget> unlocked_;
    std::vector<bool> chosen_; // per gadget
    Screen screen_ = Screen::MainMenu;
    std::size_t focus_ = 0;
    std::size_t entry_ = 0;
    bool hasSave_ = false;
    bool confirming_ = false; // New Game was chosen once, over a save
};

} // namespace ns::game
