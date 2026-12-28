#include "render/smoke.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

constexpr int puffs = 48;
constexpr float puffShare = 0.45f;   // of the cloud's radius: half the width of one puff
constexpr float puffDensity = 0.42f; // of one puff at its middle
constexpr float turnSpeed = 0.15f;   // radians per second
const glm::vec3 colour(0.36f, 0.39f, 0.43f);
const glm::vec3 gasColour(0.34f, 0.52f, 0.30f);

// Puffs spread through a ball, the same every time: a turn of the golden angle for each,
// and further out as the number goes up.
glm::vec3 spread(int i) {
    const float share = (static_cast<float>(i) + 0.5f) / puffs;
    const float height = 1.0f - 2.0f * std::fmod(static_cast<float>(i) * 0.618034f, 1.0f);
    const float turn = static_cast<float>(i) * 2.399963f;
    const float flat = std::sqrt(1.0f - height * height);
    return glm::vec3(std::cos(turn) * flat, height * 0.55f, std::sin(turn) * flat) *
           std::cbrt(share);
}

} // namespace

std::vector<glm::vec3> puffCentres(const SmokePuffs& cloud) {
    // Only what stands inside the cloud can stop it.
    std::vector<world::Aabb> near;
    for (const world::Aabb& box : cloud.solids) {
        if (glm::distance(glm::clamp(cloud.center, box.min, box.max), cloud.center) <
            cloud.radius) {
            near.push_back(box);
        }
    }
    const float margin = cloud.radius * puffShare * 0.5f; // a puff has a width of its own
    const float turn = cloud.age * turnSpeed;
    const float cosine = std::cos(turn);
    const float sine = std::sin(turn);

    std::vector<glm::vec3> centres;
    centres.reserve(puffs);
    for (int i = 0; i < puffs; ++i) {
        const glm::vec3 at = spread(i) * cloud.radius * (1.0f - puffShare * 0.5f);
        glm::vec3 offset(at.x * cosine - at.z * sine, at.y, at.x * sine + at.z * cosine);
        const float reach = glm::length(offset);
        // Looked for a margin past the puff, so that it stops short of the wall.
        if (reach > 0.0f) {
            const glm::vec3 direction = offset / reach;
            if (const auto wall = world::cloudStop(near, cloud.center,
                                                   cloud.center + direction * (reach + margin))) {
                offset = direction * std::max(0.0f, std::min(reach, *wall - margin));
            }
        }
        centres.push_back(cloud.center + offset);
    }
    return centres;
}

SmokeRenderer::SmokeRenderer(const std::filesystem::path& shaderDirectory)
    : shader_(shaderDirectory / "smoke.vert", shaderDirectory / "smoke.frag") {
    std::string error;
    if (!shader_.reload(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }

    GLuint buffer = 0;
    glCreateBuffers(1, &buffer);
    vertices_ = Buffer(buffer);

    GLuint vertexArray = 0;
    glCreateVertexArrays(1, &vertexArray);
    vertexArray_ = VertexArray(vertexArray);
    glVertexArrayVertexBuffer(vertexArray, 0, buffer, 0, sizeof(Vertex));
    const auto attribute = [vertexArray](GLuint index, GLint count, std::size_t offset) {
        glEnableVertexArrayAttrib(vertexArray, index);
        glVertexArrayAttribFormat(vertexArray, index, count, GL_FLOAT, GL_FALSE,
                                  static_cast<GLuint>(offset));
        glVertexArrayAttribBinding(vertexArray, index, 0);
    };
    attribute(0, 3, offsetof(Vertex, centre));
    attribute(1, 2, offsetof(Vertex, corner));
    attribute(2, 2, offsetof(Vertex, sizeAndDensity));
}

void SmokeRenderer::draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& eye,
                         std::span<const SmokePuffs> clouds) {
    scratch_.clear();
    constexpr glm::vec2 corners[6] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    // Smoke first, then gas, each in its own colour.
    std::size_t smokeVertices = 0;
    for (const bool gas : {false, true}) {
        for (const SmokePuffs& cloud : clouds) {
            if (cloud.gas != gas) {
                continue;
            }
            for (const glm::vec3& centre : puffCentres(cloud)) {
                for (const glm::vec2& corner : corners) {
                    scratch_.push_back(
                        {centre, corner, {cloud.radius * puffShare, puffDensity * cloud.density}});
                }
            }
        }
        if (!gas) {
            smokeVertices = scratch_.size();
        }
    }
    if (scratch_.empty()) {
        return;
    }
    glNamedBufferData(vertices_.get(),
                      static_cast<GLsizeiptr>(scratch_.size() * sizeof(Vertex)), scratch_.data(),
                      GL_STREAM_DRAW);

    const GLuint program = shader_.id();
    const auto location = [program](const char* name) {
        return glGetUniformLocation(program, name);
    };
    glUseProgram(program);
    const glm::mat4 viewProjection = projection * view;
    glUniformMatrix4fv(location("uViewProjection"), 1, GL_FALSE, glm::value_ptr(viewProjection));
    // The rows of the view's turning are the camera's own axes.
    glUniform3f(location("uRight"), view[0][0], view[1][0], view[2][0]);
    glUniform3f(location("uUp"), view[0][1], view[1][1], view[2][1]);
    glUniform3fv(location("uCameraPosition"), 1, glm::value_ptr(eye));

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindVertexArray(vertexArray_.get());
    glUniform3fv(location("uColor"), 1, glm::value_ptr(colour));
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(smokeVertices));
    glUniform3fv(location("uColor"), 1, glm::value_ptr(gasColour));
    glDrawArrays(GL_TRIANGLES, static_cast<GLint>(smokeVertices),
                 static_cast<GLsizei>(scratch_.size() - smokeVertices));
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

} // namespace ns::render
