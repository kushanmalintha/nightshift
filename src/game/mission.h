#pragma once

#include "world/level.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace ns::game {

struct ObjectiveState {
    bool done = false;
    bool failed = false;     // an optional one that can no longer be had
    float sinceDone = 0.0f;  // seconds
    float sinceTurn = 0.0f;  // seconds since it became the one to do now

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(done, failed, sinceDone, sinceTurn);
    }
};

// How the objectives of a mission stand (GDD section 10). Part of what a checkpoint keeps.
class Mission {
public:
    explicit Mission(const world::Level& level);

    // One fixed tick with the player's feet here. Reaching and leaving are decided by this.
    void update(const glm::vec3& feet, float stepSeconds);

    // A guard or a camera is sure it has seen the player.
    void detected();
    // A guard was knocked out, by hand or by dart.
    void guardDown();
    // The player picked up this item.
    void took(std::size_t item);

    // Every primary objective is done. A level without any is never complete.
    bool complete() const;

    std::span<const world::Objective> primary() const { return primary_; }
    std::span<const world::Objective> optional() const { return optional_; }
    const std::vector<ObjectiveState>& primaryStates() const { return primaryStates_; }
    const std::vector<ObjectiveState>& optionalStates() const { return optionalStates_; }
    // The primary objective to do now.
    std::optional<std::size_t> current() const;

    bool everDetected() const { return detected_; }
    int guardsDown() const { return guardsDown_; }
    int lootValue() const { return loot_; }

    // How the objectives stand, for a saved game.
    template <typename Archive>
    void serialize(Archive& archive) {
        archive.each(primaryStates_);
        archive.each(optionalStates_);
        archive(detected_, guardsDown_, loot_);
    }

private:
    bool inside(const world::Objective& objective, const glm::vec3& feet) const;
    void fail(world::ObjectiveType type);

    std::vector<world::Objective> primary_;
    std::vector<world::Objective> optional_;
    std::vector<world::Zone> zones_;
    std::vector<world::Item> items_;
    std::vector<ObjectiveState> primaryStates_;
    std::vector<ObjectiveState> optionalStates_;
    bool detected_ = false;
    int guardsDown_ = 0;
    int loot_ = 0;
};

} // namespace ns::game
