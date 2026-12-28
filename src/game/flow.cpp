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
    case Gadget::Grapple: return "Grapple hook";
    case Gadget::SmokeBomb: return "Smoke bomb";
    case Gadget::Jammer: return "Camera jammer";
    case Gadget::SleepGrenade: return "Sleep grenade";
    case Gadget::Count: break;
    }
    return "";
}

} // namespace

Flow::Flow(std::vector<FlowMission> missions, std::vector<Gadget> unlocked, bool hasSave)
    : missions_(std::move(missions)),
      unlocked_(std::move(unlocked)),
      chosen_(gadgetCount, false),
      hasSave_(hasSave) {
    for (const Gadget gadget : defaultLoadout) {
        chosen_[static_cast<std::size_t>(gadget)] = this->unlocked(gadget);
    }
    show(Screen::MainMenu);
}

void Flow::setProgress(const std::vector<bool>& open, std::vector<Gadget> unlocked) {
    for (std::size_t i = 0; i < missions_.size() && i < open.size(); ++i) {
        missions_[i].open = open[i];
    }
    unlocked_ = std::move(unlocked);
    for (std::size_t i = 0; i < gadgetCount; ++i) {
        chosen_[i] = chosen_[i] && this->unlocked(static_cast<Gadget>(i));
    }
}

void Flow::setResumable(bool resumable) {
    if (resumable_ != resumable) {
        resumable_ = resumable;
        if (screen_ == Screen::MainMenu) {
            show(Screen::MainMenu); // the buttons have moved
        }
    }
}

void Flow::select(std::size_t mission, std::size_t entry, const Loadout& loadout) {
    mission_ = std::min(mission, missions_.size() - 1);
    entry_ = entry;
    chosen_.assign(gadgetCount, false);
    for (const Gadget gadget : loadout) {
        chosen_[static_cast<std::size_t>(gadget)] = true;
    }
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
    if (entry_ >= entries().size()) {
        return std::nullopt;
    }
    for (const std::string& need : entries()[entry_].requires_) {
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
        if (resumable_) {
            items.push_back({Command::ResumeMission, 0, "RESUME MISSION"});
        }
        if (hasSave_) {
            items.push_back({Command::Continue, 0, "CONTINUE"});
        }
        items.push_back(
            {Command::NewGame, 0, confirming_ ? "ERASE SAVE AND START" : "NEW GAME"});
        items.push_back({Command::OpenSettings, 0, "SETTINGS"});
        items.push_back({Command::Quit, 0, "QUIT"});
        break;
    case Screen::Missions:
        for (std::size_t i = 0; i < missions_.size(); ++i) {
            items.push_back({Command::SelectMission, i, "MISSION " + std::to_string(i + 1),
                             missions_[i].open});
        }
        items.push_back({Command::OpenShop, 0, "UPGRADES"});
        items.push_back({Command::Back, 0, "BACK"});
        break;
    case Screen::Briefing:
        for (std::size_t i = 0; i < entries().size(); ++i) {
            // Open only if what it needs is owned.
            const bool open = std::all_of(
                entries()[i].requires_.begin(), entries()[i].requires_.end(),
                [this](const std::string& need) {
                    const auto gadget = gadgetFromId(need);
                    return !gadget || unlocked(*gadget);
                });
            items.push_back({Command::SelectEntry, i, entries()[i].name, open});
        }
        for (std::size_t i = 0; i < difficultyCount; ++i) {
            items.push_back(
                {Command::SelectDifficulty, i, difficultyName(static_cast<Difficulty>(i))});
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
                 {Command::OpenSettings, 0, "SETTINGS"},
                 {Command::Abandon, 0, "ABANDON MISSION"},
                 {Command::Quit, 0, "QUIT GAME"}};
        break;
    case Screen::Failed:
        items = {{Command::RestartCheckpoint, 0, "ENTER: RETRY FROM CHECKPOINT"},
                 {Command::Abandon, 0, "ESC: ABANDON MISSION"}};
        break;
    case Screen::Debrief: items = {{Command::FinishDebrief, 0, "CONTINUE"}}; break;
    case Screen::Shop:
        for (std::size_t i = 0; i < offers_.size(); ++i) {
            items.push_back({Command::Buy, i, offers_[i].name, offers_[i].canBuy});
        }
        items.push_back({Command::Back, 0, "BACK"});
        break;
    case Screen::Playing:
    case Screen::Settings: break;
    }
    return items;
}

void Flow::setFocus(std::size_t item) {
    if (item < items().size()) {
        if (item != focus_) {
            confirmingPurchase_.reset(); // looked away
        }
        focus_ = item;
    }
}

void Flow::moveFocus(int by) {
    const int count = static_cast<int>(items().size());
    if (count > 0) {
        focus_ = static_cast<std::size_t>(((static_cast<int>(focus_) + by) % count + count) %
                                          count);
        confirming_ = false;
        confirmingPurchase_.reset();
    }
}

void Flow::show(Screen screen) {
    screen_ = screen;
    confirming_ = false;
    confirmingPurchase_.reset();
    focus_ = 0;
    const auto all = items();
    // Start on the way onward.
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Command command = all[i].command;
        // On the missions, the one furthest on.
        if (command == Command::ToLoadout || (command == Command::Start && all[i].enabled) ||
            (command == Command::SelectMission && all[i].enabled)) {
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
    case Command::Continue:
        show(missions_.size() > 1 ? Screen::Missions : Screen::Briefing);
        break;
    case Command::NewGame:
        if (hasSave_ && !confirming_) {
            confirming_ = true; // once more, to be sure
            break;
        }
        hasSave_ = true;
        for (std::size_t i = 1; i < missions_.size(); ++i) {
            missions_[i].open = false;
        }
        mission_ = 0;
        entry_ = 0;
        show(Screen::Briefing);
        return FlowEvent::NewGame;
    case Command::Quit: return FlowEvent::Quit;
    case Command::ResumeMission: return FlowEvent::ResumeMission;
    case Command::SelectMission:
        if (mission_ != chosen.index) {
            mission_ = chosen.index;
            entry_ = 0;
        }
        show(Screen::Briefing);
        break;
    case Command::SelectEntry: entry_ = chosen.index; break;
    case Command::ToLoadout: show(Screen::Loadout); break;
    case Command::ToggleGadget:
        chosen_[chosen.index] = !chosen_[chosen.index];
        break;
    case Command::SelectDifficulty:
        difficulty_ = static_cast<Difficulty>(chosen.index);
        break;
    case Command::OpenShop: show(Screen::Shop); break;
    case Command::Buy:
        if (confirmingPurchase_ != chosen.index) {
            confirmingPurchase_ = chosen.index; // once more, to be sure
            break;
        }
        confirmingPurchase_.reset();
        purchase_ = chosen.index;
        return FlowEvent::Buy;
    case Command::Back:
        if (screen_ == Screen::Loadout) {
            show(Screen::Briefing);
        } else if (screen_ == Screen::Briefing && missions_.size() > 1) {
            show(Screen::Missions);
        } else if (screen_ == Screen::Shop) {
            leaveShop();
        } else {
            show(Screen::MainMenu);
        }
        break;
    case Command::Start: show(Screen::Playing); return FlowEvent::StartMission;
    case Command::Resume: show(Screen::Playing); break;
    case Command::RestartCheckpoint:
        show(Screen::Playing);
        return FlowEvent::RestartCheckpoint;
    case Command::Abandon:
    case Command::FinishDebrief: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    case Command::OpenSettings:
        before_ = screen_;
        show(Screen::Settings);
        break;
    }
    return FlowEvent::None;
}

FlowEvent Flow::escape() {
    switch (screen_) {
    case Screen::Playing: show(Screen::Paused); break;
    case Screen::Paused: show(Screen::Playing); break;
    case Screen::Missions: show(Screen::MainMenu); break;
    case Screen::Briefing:
        show(missions_.size() > 1 ? Screen::Missions : Screen::MainMenu);
        break;
    case Screen::Loadout: show(Screen::Briefing); break;
    case Screen::Failed: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    case Screen::Debrief: show(Screen::MainMenu); return FlowEvent::LeaveMission;
    case Screen::MainMenu: confirming_ = false; break;
    case Screen::Settings: closeSettings(); break;
    case Screen::Shop: leaveShop(); break;
    }
    return FlowEvent::None;
}

// Back to the jobs, with the shop's button in focus.
void Flow::leaveShop() {
    show(Screen::Missions);
    const auto all = items();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].command == Command::OpenShop) {
            focus_ = i;
        }
    }
}

void Flow::closeSettings() {
    if (screen_ != Screen::Settings) {
        return;
    }
    show(before_);
    const auto all = items();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].command == Command::OpenSettings) {
            focus_ = i;
        }
    }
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
