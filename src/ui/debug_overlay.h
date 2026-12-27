#pragma once

#include <string>
#include <vector>

struct GLFWwindow;

namespace ns::ui {

struct FrameStats {
    double fps = 0.0;
    double frameMs = 0.0;
    double updateMs = 0.0;
    int drawCalls = 0;
    int lightCount = 0;
    int shadowedLights = 0;
    int shadowMapsDrawn = 0; // this frame
    std::string shadowView;  // which shadow map is on screen
    float position[3] = {};
    float yawDegrees = 0.0f;
    float pitchDegrees = 0.0f;
    const char* mode = "";   // standing, crouched, in the air, free camera
    float health = 0.0f;
    std::string prompt;      // what E would do
    std::vector<std::string> visibility; // F2: the value and what makes it
    std::vector<std::string> guards;     // F3: what each guard is doing
    std::vector<std::string> noise;      // F4: each sound and who hears it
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

    // True while the mouse is over the panel, so a click there should not capture it.
    bool wantsMouse() const;
};

} // namespace ns::ui
