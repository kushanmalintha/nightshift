#pragma once

#include <cstdint>

namespace ns::core {

// Seeded PCG32 generator. All game randomness goes through this so runs can be replayed.
class Rng {
public:
    explicit Rng(std::uint64_t seed, std::uint64_t sequence = 54u)
        : increment_((sequence << 1u) | 1u) {
        next();
        state_ += seed;
        next();
    }

    std::uint32_t next() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + increment_;
        const auto xorShifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rotation = static_cast<std::uint32_t>(old >> 59u);
        return (xorShifted >> rotation) | (xorShifted << ((32u - rotation) & 31u));
    }

    // Uniform in [0, 1).
    float nextFloat() { return static_cast<float>(next() >> 8u) * (1.0f / 16777216.0f); }

    // Where it has got to, so that a saved game goes on with the same numbers.
    template <typename Archive>
    void serialize(Archive& archive) {
        archive(state_, increment_);
    }

private:
    std::uint64_t state_ = 0;
    std::uint64_t increment_;
};

} // namespace ns::core
