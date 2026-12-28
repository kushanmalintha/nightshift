#pragma once

#include "game/look.h"
#include "render/renderer.h"
#include "world/world.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace ns::game {

// The size of the window and vsync are the player's (game/user_settings.h).
struct WindowConfig {
    std::string title;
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
