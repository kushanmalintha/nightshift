#include "render/renderer.h"

#include "render/mesh.h"
#include "render/procedural_texture.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

constexpr int textureSize = 256;

Texture uploadTexture(const Image& image) {
    GLuint id = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    Texture texture(id);

    const auto levels = static_cast<GLsizei>(std::bit_width(static_cast<unsigned>(image.width)));
    glTextureStorage2D(id, levels, GL_SRGB8_ALPHA8, image.width, image.height);
    glTextureSubImage2D(id, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                        image.rgba.data());
    glGenerateTextureMipmap(id);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

GLint uniform(const ShaderProgram& shader, const char* name) {
    return glGetUniformLocation(shader.id(), name);
}

void setAttribute(GLuint vertexArray, GLuint index, GLint components, std::size_t offset) {
    glEnableVertexArrayAttrib(vertexArray, index);
    glVertexArrayAttribFormat(vertexArray, index, components, GL_FLOAT, GL_FALSE,
                              static_cast<GLuint>(offset));
    glVertexArrayAttribBinding(vertexArray, index, 0);
}

} // namespace

Renderer::Renderer(const std::filesystem::path& shaderDirectory, std::uint64_t textureSeed)
    : litShader_(shaderDirectory / "lit.vert", shaderDirectory / "lit.frag") {
    std::string error;
    if (!litShader_.reload(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }

    const MeshData cube = makeCube(1.0f);
    cubeIndexCount_ = static_cast<GLsizei>(cube.indices.size());

    GLuint buffers[2] = {};
    glCreateBuffers(2, buffers);
    cubeVertices_ = Buffer(buffers[0]);
    cubeIndices_ = Buffer(buffers[1]);
    glNamedBufferStorage(buffers[0],
                         static_cast<GLsizeiptr>(cube.vertices.size() * sizeof(Vertex)),
                         cube.vertices.data(), 0);
    glNamedBufferStorage(buffers[1],
                         static_cast<GLsizeiptr>(cube.indices.size() * sizeof(std::uint32_t)),
                         cube.indices.data(), 0);

    GLuint vertexArray = 0;
    glCreateVertexArrays(1, &vertexArray);
    cubeVertexArray_ = VertexArray(vertexArray);
    glVertexArrayVertexBuffer(vertexArray, 0, buffers[0], 0, sizeof(Vertex));
    glVertexArrayElementBuffer(vertexArray, buffers[1]);
    setAttribute(vertexArray, 0, 3, offsetof(Vertex, position));
    setAttribute(vertexArray, 1, 3, offsetof(Vertex, normal));
    setAttribute(vertexArray, 2, 2, offsetof(Vertex, uv));

    panelTexture_ = uploadTexture(makePanelTexture(textureSize, textureSeed));
}

int Renderer::draw(const SceneView& scene, int width, int height) {
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glClearColor(scene.background.r, scene.background.g, scene.background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const GLuint program = litShader_.id();
    const glm::mat4 viewProjection = scene.projection * scene.view;
    const glm::mat3 normalMatrix = glm::inverseTranspose(glm::mat3(scene.cubeModel));

    glProgramUniformMatrix4fv(program, uniform(litShader_, "uViewProjection"), 1, GL_FALSE,
                              glm::value_ptr(viewProjection));
    glProgramUniformMatrix4fv(program, uniform(litShader_, "uModel"), 1, GL_FALSE,
                              glm::value_ptr(scene.cubeModel));
    glProgramUniformMatrix3fv(program, uniform(litShader_, "uNormalMatrix"), 1, GL_FALSE,
                              glm::value_ptr(normalMatrix));
    glProgramUniform3fv(program, uniform(litShader_, "uCameraPosition"), 1,
                        glm::value_ptr(scene.cameraPosition));
    glProgramUniform3fv(program, uniform(litShader_, "uLightPosition"), 1,
                        glm::value_ptr(scene.light.position));
    const glm::vec3 lightColor = scene.light.color * scene.light.intensity;
    glProgramUniform3fv(program, uniform(litShader_, "uLightColor"), 1, glm::value_ptr(lightColor));
    glProgramUniform1f(program, uniform(litShader_, "uAmbient"), scene.ambient);
    glProgramUniform1f(program, uniform(litShader_, "uSpecular"), scene.specular);
    glProgramUniform1f(program, uniform(litShader_, "uShininess"), scene.shininess);

    glUseProgram(program);
    glBindTextureUnit(0, panelTexture_.get());
    glBindVertexArray(cubeVertexArray_.get());
    glDrawElements(GL_TRIANGLES, cubeIndexCount_, GL_UNSIGNED_INT, nullptr);
    return 1;
}

bool Renderer::reloadShaders(std::string& error) {
    return litShader_.reload(error);
}

std::vector<std::uint8_t> Renderer::readPixelsRgb(int width, int height) {
    const auto stride = static_cast<std::size_t>(width) * 3;
    std::vector<std::uint8_t> pixels(stride * static_cast<std::size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // OpenGL returns the bottom row first.
    for (int top = 0, bottom = height - 1; top < bottom; ++top, --bottom) {
        std::swap_ranges(pixels.begin() + static_cast<std::ptrdiff_t>(stride * top),
                         pixels.begin() + static_cast<std::ptrdiff_t>(stride * (top + 1)),
                         pixels.begin() + static_cast<std::ptrdiff_t>(stride * bottom));
    }
    return pixels;
}

} // namespace ns::render
