#include "game/flow.h"

#include <algorithm>

namespace ns::game {
namespace {

const char* gadgetName(Gadget gadget) {
    switch (gadget) {
    case Gadget::Baton: return "Stun baton";
    case Gadget::DartPistol: return "Dart pistol";
    case Gadget::Coin: return "Coins";
    case Gadget::Lockpick: return "Lockpick";
    case Gadget::Grapple: return "Grappling hook";
    case Gadget::SmokeBomb: return "Smoke bomb";
    case Gadget::Jammer: return "Camera jammer";
    case Gadget::Count: break;
    }
    return "";
}

} // namespace

Flow::Flow(std::vector<world::EntryPoint> entries, std::vector<Gadget> unlocked, bool hasSave)
    : entries_(std::move(entries)),
      unlocked_(std::move(unlocked)),
      chosen_(gadgetCount, false),
      hasSave_(hasSave) {
    for (const Gadget gadget : defaultLoadout) {
        chosen_[static_cast<std::size_t>(gadget)] = this->unlocked(gadget);
    }
    show(Screen::MainMenu);
}

bool Flow::unlocked(Gadget gadget) const {
    return std::find(unlocked_.begin(), unlocked_.end(), gadget) != unlocked_.end();
}

bool Flow::selected(Gadget gadget) const {
    return chosen_[static_cast<std::size_t>(gadget)];
}

std::size_t Flow::selectedCount() const {
    return static_cast<std::size_t>(std::count(chosen_.begin(), chosen_.end(), true));
}

Loadout Flow::loadout() const {
    Loadout slots = defaultLoadout;
    std::size_t filled = 0;
    for (std::size_t i = 0; i < gadgetCount && filled < slotCount; ++i) {
        if (chosen_[i]) {
            slots[filled++] = static_cast<Gadget>(i);
        }
    }
    return slots;
}

std::optional<Gadget> Flow::missing() const {
    if (entry_ >= entries_.size()) {
        return std::nullopt;
    }
    for (const std::string& need : entries_[entry_].requires_) {
        const auto gadget = gadgetFromId(need);
        if (gadget && !selected(*gadget)) {
            return gadget;
        }
    }
    return std::nullopt;
}

std::vector<MenuItem> Flow::items() const {
    std::vector<MenuItem> items;
    switch (screen_) {
    case Screen::MainMenu:
        if (hasSave_) {
            items.push_back({Command::Continue, 0, "CONTINUE"});
        }
        items.push_back(
            {Command::NewGame, 0, confirming_ ? "ERASE SAVE AND START" : "NEW GAME"});
        items.push_back({Command::Quit, 0, "QUIT"});
        break;
    case Screen::Briefing:
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            // Open only if what it needs is owned.
            const bool open = std::all_of(
                entries_[i].requires_.begin(), entries_[i].requires_.end(),
                [this](const std::string& need) {
                    const auto gadget = gadgetFromId(need);
                    return !gadget || unlocked(*gadget);
                });
            items.push_back({Command::SelectEntry, i, entries_[i].name, open});
        }
        items.push_back({Command::Back, 0, "BACK"});
        items.push_back({Command::ToLoadout, 0, "CONTINUE TO LOADOUT"});
        break;
    case Screen::Loadout:
        for (std::size_t i = 0; i < gadgetCount; ++i) {
            const auto gadget = static_cast<Gadget>(i);
            const bool can =
                unlocked(gadget) && (selected(gadget) || selectedCount() < slotCount);
            items.push_back({Command::ToggleGadget, i, gadgetName(gadget), can});
        }
        items.push_back({Command::Back, 0, "BACK"});
        items.push_back({Command::Start, 0, "START MISSION",
                         selectedCount() == slotCount && !missing()});
        break;
    case Screen::Paused:
        items = {{Command::Resume, 0, "RESUME"},
                 {Command::RestartCheckpoint, 0, "RESTART FROM CHECKPOINT"},
                 {Command::Abandon, 0, "ABANDON MISSION"},
                 {Command::Quit, 0, "QUIT GAME"}};
        break;
    case Screen::Failed:
        items = {{Command::RestartCheckpoint, 0, "ENTER: RETRY FROM CHECKPOINT"},
                 {Command::Abandon, 0, "ESC: ABANDON MISSION"}};
        break;
    case Screen::Debrief: items = {{Command::FinishDebrief, 0, "CONTINUE"}}; break;
    case Screen::Playing: break;
    }
    return items;
}

void Flow::setFocus(std::size_t item) {
    if (item < items().size()) {
        focus_ = item;
    }
}

void Flow::moveFocus(int by) {
    const int count = static_cast<int>(items().size());
    if (count > 0) {
        focus_ = static_cast<std::size_t>(((static_cast<int>(focus_) + by) % count + count) %
                                          count);
        confirming_ = false;
    }
}

void Flow::show(Screen screen) {
    screen_ = screen;
    confirming_ = false;
    focus_ = 0;
    const auto all = items();
    // Start on the way onward.
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Command command = all[i].command;
        if (command == Command::ToLoadout || (command == Command::Start && all[i].enabled)) {
            focus_ = i;
        }
    }
}

FlowEvent Flow::choose(std::size_t item) {
    const auto all = items();
    if (item >= all.size() || !all[item].enabled) {
        return FlowEvent::None;
    }
    focus_ = item;
    const MenuItem& chosen = all[item];
    switch (chosen.command) {
    case Command::Continue: show(Screen::Briefing); break;
    case Command::NewGame:
        if (hasSave_ && !confirming_) {
            confirming_ = true; // once more, to be sure
            break;
        }
        hasSave_ = true;
        show(Screen::Briefing);
        return FlowEvent::NewGame;
    case Command::Quit: return FlowEvent::Quit;
    case Command::SelectEntry: entry_ = chosen.index; break;
    case Command::ToLoadout: show(Screen::Loadout); break;
    case Command::ToggleGadget:
        chosen_[chosen.index] = !chosen_[chosen.index];
        break;
    case Command::Back:
        show(screen_ == Screen::Loadout ? Screen::Briefing : Screen::MainMenu);
        break;
    case Command::Start: show(Screen::Playing); return FlowEvent::StartMission;
    case Command::Resume: show(Screen::Playing); break;
    case Command::RestartCheckpoint:
        show(Screen::Playing);
        return FlowEvent::RestartCheckpoint;
    case Command::Abandon:
    case Command::FinishDebrief: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    }
    return FlowEvent::None;
}

FlowEvent Flow::escape() {
    switch (screen_) {
    case Screen::Playing: show(Screen::Paused); break;
    case Screen::Paused: show(Screen::Playing); break;
    case Screen::Briefing: show(Screen::MainMenu); break;
    case Screen::Loadout: show(Screen::Briefing); break;
    case Screen::Failed: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    case Screen::Debrief: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    case Screen::MainMenu: confirming_ = false; break;
    }
    return FlowEvent::None;
}

void Flow::missionFailed() {
    if (screen_ == Screen::Playing) {
        show(Screen::Failed);
    }
}

void Flow::missionComplete() {
    if (screen_ == Screen::Playing) {
        show(Screen::Debrief);
    }
}

void Flow::startPlaying() {
    show(Screen::Playing);
}

} // namespace ns::game
