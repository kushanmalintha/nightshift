#include "audio/device.h"

// Only playback is used.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#pragma warning(push, 0)
#include <miniaudio.h>
#pragma warning(pop)

namespace ns::audio {
namespace {

void fill(ma_device* device, void* output, const void* /*input*/, ma_uint32 frames) {
    auto* mixer = static_cast<Mixer*>(device->pUserData);
    mixer->render({static_cast<float*>(output), static_cast<std::size_t>(frames) * 2});
}

} // namespace

struct Device::Impl {
    ma_device device{};
    bool open = false;

    ~Impl() {
        if (open) {
            ma_device_uninit(&device); // stops the callback first
        }
    }
};

Device::Device(Mixer& mixer, core::Logger& log) : impl_(std::make_unique<Impl>()) {
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = static_cast<ma_uint32>(mixer.sampleRate());
    config.dataCallback = &fill;
    config.pUserData = &mixer;

    ma_result result = ma_device_init(nullptr, &config, &impl_->device);
    impl_->open = result == MA_SUCCESS;
    if (impl_->open) {
        result = ma_device_start(&impl_->device);
    }
    if (result != MA_SUCCESS) {
        log.warn("No sound: {}", ma_result_description(result));
        impl_.reset();
        return;
    }
    log.info("Audio: {}", impl_->device.playback.name);
}

Device::~Device() = default;

} // namespace ns::audio
