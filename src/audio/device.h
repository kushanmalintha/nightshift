#pragma once

#include "audio/mixer.h"
#include "core/log.h"

#include <memory>

namespace ns::audio {

// The sound card, playing what the mixer renders. Without one the game goes on in silence.
class Device {
public:
    // mixer must outlive this object. Logs a warning if no sound can be played.
    Device(Mixer& mixer, core::Logger& log);
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    bool playing() const { return impl_ != nullptr; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace ns::audio
