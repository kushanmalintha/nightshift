#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"
#include "world/collision.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace ns::render {

// One cloud of smoke as it is this frame.
struct SmokePuffs {
    glm::vec3 center{};
    float radius = 0.0f;  // of the whole cloud
    float density = 0.0f; // 0 to 1, lower while it spreads and as it clears
    float age = 0.0f;     // for its slow turning
    bool gas = false;     // sleeping gas, of another colour
    std::span<const world::Aabb> solids{}; // what it does not get through
};

// Where the puffs of a cloud are this frame. None is beyond a wall.
std::vector<glm::vec3> puffCentres(const SmokePuffs& cloud);

// Draws smoke over the finished scene, hidden by what stands in front of it.
class SmokeRenderer {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    explicit SmokeRenderer(const std::filesystem::path& shaderDirectory);

    void draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& eye,
              std::span<const SmokePuffs> clouds);

    [[nodiscard]] bool reloadShaders(std::string& error) { return shader_.reload(error); }

private:
    struct Vertex {
        glm::vec3 centre;
        glm::vec2 corner;
        glm::vec2 sizeAndDensity;
    };

    ShaderProgram shader_;
    VertexArray vertexArray_;
    Buffer vertices_;
    std::vector<Vertex> scratch_;
};

} // namespace ns::render
