#pragma once

#include <glm/vec3.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace ns::game {

struct WindowConfig {
    int width = 0;
    int height = 0;
    std::string title;
    bool vsync = true;
};

// The M1 spinning-cube scene. Colours are linear.
struct TestSceneConfig {
    glm::vec3 cameraPosition{};
    glm::vec3 cameraTarget{};
    float fovDegrees = 0.0f;
    glm::vec3 background{};
    float spinDegreesPerSecond = 0.0f;
    glm::vec3 lightPosition{};
    glm::vec3 lightColor{};
    float lightIntensity = 0.0f;
    float ambient = 0.0f;
    float specular = 0.0f;
    float shininess = 0.0f;
    std::uint64_t textureSeed = 0;
};

// Contents of data/app.json.
struct AppConfig {
    WindowConfig window;
    TestSceneConfig testScene;
};

// Throws core::ConfigError for missing or wrongly typed fields. Appends warnings for
// unknown fields and clamped values. fileName is only used in messages.
AppConfig parseAppConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings);

} // namespace ns::game
