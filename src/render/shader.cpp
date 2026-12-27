#include "render/shader.h"

#include "platform/files.h"

#include <format>
#include <utility>

namespace ns::render {
namespace {

bool compile(const std::filesystem::path& path, GLenum type, Shader& shader, std::string& error) {
    const auto source = platform::readTextFile(path);
    if (!source) {
        error = std::format("{}: cannot open file", path.generic_string());
        return false;
    }

    shader = Shader(glCreateShader(type));
    const char* text = source->c_str();
    glShaderSource(shader.get(), 1, &text, nullptr);
    glCompileShader(shader.get());

    GLint ok = GL_FALSE;
    glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader.get(), GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length), '\0');
        glGetShaderInfoLog(shader.get(), length, nullptr, log.data());
        error = std::format("{}: {}", path.generic_string(), log.c_str());
        return false;
    }
    return true;
}

} // namespace

ShaderProgram::ShaderProgram(std::filesystem::path vertexPath, std::filesystem::path fragmentPath)
    : vertexPath_(std::move(vertexPath)), fragmentPath_(std::move(fragmentPath)) {}

bool ShaderProgram::reload(std::string& error) {
    Shader vertex;
    Shader fragment;
    if (!compile(vertexPath_, GL_VERTEX_SHADER, vertex, error) ||
        !compile(fragmentPath_, GL_FRAGMENT_SHADER, fragment, error)) {
        return false;
    }

    Program program(glCreateProgram());
    glAttachShader(program.get(), vertex.get());
    glAttachShader(program.get(), fragment.get());
    glLinkProgram(program.get());
    glDetachShader(program.get(), vertex.get());
    glDetachShader(program.get(), fragment.get());

    GLint ok = GL_FALSE;
    glGetProgramiv(program.get(), GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(program.get(), GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length), '\0');
        glGetProgramInfoLog(program.get(), length, nullptr, log.data());
        error = std::format("link error: {}", log.c_str());
        return false;
    }

    program_ = std::move(program);
    return true;
}

} // namespace ns::render
