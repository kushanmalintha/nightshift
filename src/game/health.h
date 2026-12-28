#pragma once

namespace ns::game {

struct HealthSettings {
    float max = 100.0f;
    float step = 25.0f; // healing stops at the next multiple of this
    float regenPerSecond = 0.0f;
};

// The player's health (GDD section 5).
class Health {
public:
    explicit Health(const HealthSettings& settings) : settings_(settings), value_(settings.max) {}

    float value() const { return value_; }
    bool dead() const { return value_ <= 0.0f; }

    void damage(float amount);
    // Heals towards the next step up. The dead stay dead.
    void update(float stepSeconds);

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(value_);
    }

private:
    HealthSettings settings_;
    float value_;
};

// What a fall of this many metres does: nothing up to startsAt, then more the further, up to
// maxHealth at lethalAt.
float fallDamage(float metres, float startsAt, float lethalAt, float maxHealth);

} // namespace ns::game
