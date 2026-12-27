#include "render/debug_lines.h"

#include <glm/gtc/type_ptr.hpp>

#include <cstddef>
#include <format>
#include <stdexcept>

namespace ns::render {

DebugLines::DebugLines(const std::filesystem::path& shaderDirectory)
    : shader_(shaderDirectory / "debug_line.vert", shaderDirectory / "debug_line.frag") {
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
    glVertexArrayVertexBuffer(vertexArray, 0, buffer, 0, sizeof(LineVertex));
    const std::size_t offsets[2] = {offsetof(LineVertex, position), offsetof(LineVertex, color)};
    for (GLuint index = 0; index < 2; ++index) {
        glEnableVertexArrayAttrib(vertexArray, index);
        glVertexArrayAttribFormat(vertexArray, index, 3, GL_FLOAT, GL_FALSE,
                                  static_cast<GLuint>(offsets[index]));
        glVertexArrayAttribBinding(vertexArray, index, 0);
    }
}

void DebugLines::draw(const glm::mat4& viewProjection, std::span<const LineVertex> vertices,
                      bool depthTest) {
    if (vertices.empty()) {
        return;
    }
    glNamedBufferData(vertices_.get(), static_cast<GLsizeiptr>(vertices.size_bytes()),
                      vertices.data(), GL_STREAM_DRAW);
    if (depthTest) {
        glEnable(GL_DEPTH_TEST);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    glUseProgram(shader_.id());
    glUniformMatrix4fv(glGetUniformLocation(shader_.id(), "uViewProjection"), 1, GL_FALSE,
                       glm::value_ptr(viewProjection));
    glBindVertexArray(vertexArray_.get());
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices.size()));
}

} // namespace ns::render
