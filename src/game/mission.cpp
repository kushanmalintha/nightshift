#include "game/mission.h"

#include <algorithm>

namespace ns::game {

using world::ObjectiveType;

Mission::Mission(const world::Level& level)
    : primary_(level.objectives),
      optional_(level.optionals),
      zones_(level.zones),
      items_(level.items),
      primaryStates_(level.objectives.size()),
      optionalStates_(level.optionals.size()) {}

bool Mission::inside(const world::Objective& objective, const glm::vec3& feet) const {
    return std::any_of(objective.zones.begin(), objective.zones.end(), [&](std::size_t index) {
        const world::Zone& zone = zones_[index];
        return feet.x >= zone.min.x && feet.x <= zone.max.x && feet.y >= zone.min.y &&
               feet.y <= zone.max.y && feet.z >= zone.min.z && feet.z <= zone.max.z;
    });
}

void Mission::update(const glm::vec3& feet, float stepSeconds) {
    if (complete()) {
        return;
    }
    // Escaping counts only once everything else is done, so it is looked at last.
    bool rest = true;
    for (std::size_t i = 0; i < primary_.size(); ++i) {
        ObjectiveState& state = primaryStates_[i];
        if (primary_[i].type == ObjectiveType::ReachArea && !state.done) {
            state.done = inside(primary_[i], feet);
        }
        if (primary_[i].type != ObjectiveType::Escape) {
            rest = rest && state.done;
        }
    }
    for (std::size_t i = 0; i < primary_.size(); ++i) {
        ObjectiveState& state = primaryStates_[i];
        if (primary_[i].type == ObjectiveType::Escape && rest && !state.done) {
            state.done = inside(primary_[i], feet);
        }
        state.sinceDone = state.done ? state.sinceDone + stepSeconds : 0.0f;
    }
    if (const auto now = current()) {
        primaryStates_[*now].sinceTurn += stepSeconds;
    }
    if (complete()) {
        for (ObjectiveState& state : optionalStates_) {
            state.done = !state.failed;
        }
    }
}

void Mission::fail(ObjectiveType type) {
    for (std::size_t i = 0; i < optional_.size(); ++i) {
        if (optional_[i].type == type && !optionalStates_[i].done) {
            optionalStates_[i].failed = true;
        }
    }
}

void Mission::detected() {
    detected_ = true;
    fail(ObjectiveType::NeverDetected);
}

void Mission::guardDown() {
    ++guardsDown_;
    fail(ObjectiveType::NoHarm);
}

void Mission::took(std::size_t item) {
    if (items_[item].type == world::ItemType::Loot) {
        loot_ += items_[item].value;
        fail(ObjectiveType::CollectOnly);
    }
    for (std::size_t i = 0; i < primary_.size(); ++i) {
        if (primary_[i].type == ObjectiveType::Collect && primary_[i].item == item) {
            primaryStates_[i].done = true;
        }
    }
}

bool Mission::complete() const {
    return !primaryStates_.empty() &&
           std::all_of(primaryStates_.begin(), primaryStates_.end(),
                       [](const ObjectiveState& state) { return state.done; });
}

std::optional<std::size_t> Mission::current() const {
    for (std::size_t i = 0; i < primaryStates_.size(); ++i) {
        if (!primaryStates_[i].done) {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace ns::game
