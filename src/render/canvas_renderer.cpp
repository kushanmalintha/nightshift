#include "render/canvas_renderer.h"

#include <cstddef>
#include <format>
#include <stdexcept>

namespace ns::render {

CanvasRenderer::CanvasRenderer(const std::filesystem::path& shaderDirectory)
    : shader_(shaderDirectory / "hud.vert", shaderDirectory / "hud.frag") {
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
    glVertexArrayVertexBuffer(vertexArray, 0, buffer, 0, sizeof(CanvasVertex));
    glEnableVertexArrayAttrib(vertexArray, 0);
    glVertexArrayAttribFormat(vertexArray, 0, 2, GL_FLOAT, GL_FALSE,
                              offsetof(CanvasVertex, position));
    glVertexArrayAttribBinding(vertexArray, 0, 0);
    glEnableVertexArrayAttrib(vertexArray, 1);
    glVertexArrayAttribFormat(vertexArray, 1, 4, GL_FLOAT, GL_FALSE,
                              offsetof(CanvasVertex, color));
    glVertexArrayAttribBinding(vertexArray, 1, 0);
}

void CanvasRenderer::draw(const Canvas& canvas, int width, int height) {
    const auto vertices = canvas.vertices();
    if (vertices.empty()) {
        return;
    }
    glNamedBufferData(vertices_.get(), static_cast<GLsizeiptr>(vertices.size_bytes()),
                      vertices.data(), GL_STREAM_DRAW);

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const GLuint program = shader_.id();
    glProgramUniform2f(program, glGetUniformLocation(program, "uScreen"),
                       static_cast<float>(width), static_cast<float>(height));
    glUseProgram(program);
    glBindVertexArray(vertexArray_.get());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));

    glDisable(GL_BLEND);
}

} // namespace ns::render
