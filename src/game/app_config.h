#pragma once

#include "game/look.h"
#include "render/renderer.h"
#include "world/world.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace ns::game {

struct WindowConfig {
    int width = 0;
    int height = 0;
    std::string title;
    bool vsync = true;
};

// Contents of data/app.json.
struct AppConfig {
    WindowConfig window;
    std::string campaign; // path inside data/
    CameraSettings camera;
    render::RenderSettings render;
    world::FlickerSettings flicker;
    world::LightingSettings lighting;
};

// Throws core::ConfigError for missing or wrongly typed fields. Appends warnings for
// unknown fields and clamped values. fileName is only used in messages.
AppConfig parseAppConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings);

} // namespace ns::game
