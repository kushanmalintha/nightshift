#include "render/gl_context.h"

#include <glad/glad.h>

#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

void APIENTRY onGlMessage(GLenum /*source*/, GLenum type, GLuint /*id*/, GLenum severity,
                          GLsizei /*length*/, const GLchar* message, const void* user) {
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }
    auto* debug = static_cast<GlDebug*>(const_cast<void*>(user));
    debug->report(type, message);
}

const char* glText(GLenum name) {
    const auto* text = glGetString(name);
    return text != nullptr ? reinterpret_cast<const char*>(text) : "unknown";
}

} // namespace

void loadGl(GlProcLoader loader) {
    if (gladLoadGLLoader(loader) == 0 || GLAD_GL_VERSION_4_5 == 0) {
        throw std::runtime_error("OpenGL 4.5 is not available. Update the graphics driver.");
    }
}

std::string describeGl() {
    return std::format("{} / {} / OpenGL {}", glText(GL_VENDOR), glText(GL_RENDERER),
                       glText(GL_VERSION));
}

GlDebug::GlDebug(core::Logger& log) : log_(log) {
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(&onGlMessage, this);
}

GlDebug::~GlDebug() {
    glDebugMessageCallback(nullptr, nullptr);
}

void GlDebug::checkFrame() {
    for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError()) {
        report(GL_DEBUG_TYPE_ERROR,
               std::format("glGetError returned 0x{:04X}", error).c_str());
    }
}

void GlDebug::report(unsigned type, const char* message) {
    if (type == GL_DEBUG_TYPE_ERROR) {
        ++errorCount_;
        log_.error("OpenGL: {}", message);
    } else if (type == GL_DEBUG_TYPE_PERFORMANCE) {
        log_.debug("OpenGL: {}", message); // driver hints, hidden by default
    } else {
        log_.warn("OpenGL: {}", message);
    }
}

} // namespace ns::render
