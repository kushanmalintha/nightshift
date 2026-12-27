#pragma once

#include "render/gl_handle.h"

#include <filesystem>
#include <string>

namespace ns::render {

// A vertex and fragment shader program loaded from files.
class ShaderProgram {
public:
    ShaderProgram(std::filesystem::path vertexPath, std::filesystem::path fragmentPath);

    // Reads, compiles and links the files again. On failure returns false, fills error
    // and keeps the previous program.
    [[nodiscard]] bool reload(std::string& error);

    GLuint id() const { return program_.get(); }

private:
    std::filesystem::path vertexPath_;
    std::filesystem::path fragmentPath_;
    Program program_;
};

} // namespace ns::render
