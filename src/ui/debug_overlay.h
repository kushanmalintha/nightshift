#pragma once

struct GLFWwindow;

namespace ns::ui {

struct FrameStats {
    double fps = 0.0;
    double frameMs = 0.0;
    double updateMs = 0.0;
    int drawCalls = 0;
    int lightCount = 0;
};

// The Dear ImGui debug panel. The window and its OpenGL context must outlive this object.
class DebugOverlay {
public:
    // Throws std::runtime_error if ImGui cannot start.
    explicit DebugOverlay(GLFWwindow* window);
    ~DebugOverlay();

    DebugOverlay(const DebugOverlay&) = delete;
    DebugOverlay& operator=(const DebugOverlay&) = delete;

    void draw(const FrameStats& stats);
};

} // namespace ns::ui
