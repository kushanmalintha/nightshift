#pragma once

#include "audio/sound.h"

#include <cstdint>
#include <vector>

namespace ns::audio {

// The mono samples of a sound, -1 to 1. The same seed always gives the same samples. The
// loud and quiet of each sound in the game is set by data/audio.json, not here.
std::vector<float> synthesize(Sound sound, int sampleRate, std::uint64_t seed);

} // namespace ns::audio
