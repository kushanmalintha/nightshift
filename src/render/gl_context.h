#pragma once

#include "core/log.h"

#include <string>

namespace ns::render {

using GlProcLoader = void* (*)(const char* name);

// Loads the OpenGL functions for the current context.
// Throws std::runtime_error if OpenGL 4.5 is not available.
void loadGl(GlProcLoader loader);

// Vendor, device and version of the current context.
std::string describeGl();

// Logs OpenGL errors and warnings and counts the errors. Used in debug builds.
// The logger must outlive this object, and the context must still be current when it is destroyed.
class GlDebug {
public:
    explicit GlDebug(core::Logger& log);
    ~GlDebug();

    GlDebug(const GlDebug&) = delete;
    GlDebug& operator=(const GlDebug&) = delete;

    // Reports anything left in glGetError. Call once per frame.
    void checkFrame();

    int errorCount() const { return errorCount_; }

    // type is a GL_DEBUG_TYPE_ value.
    void report(unsigned type, const char* message);

private:
    core::Logger& log_;
    int errorCount_ = 0;
};

} // namespace ns::render
