#pragma once

#include "platform/keys.h"

#include <array>
#include <cstddef>
#include <memory>
#include <string>

struct GLFWwindow;

namespace ns::platform {

struct WindowDesc {
    int width = 0;
    int height = 0;
    std::string title;
    bool vsync = true;
    bool fullscreen = false; // over the whole of the main screen, at the desktop's resolution
    bool debugContext = false;
};

struct MouseDelta {
    float x = 0.0f; // to the right
    float y = 0.0f; // downwards
};

struct Size {
    int width = 0;
    int height = 0;
};

struct CursorPosition {
    float x = 0.0f;
    float y = 0.0f;
};

// A GLFW window with a current OpenGL 4.5 core context. Only one may exist at a time.
class Window {
public:
    // Throws std::runtime_error if the window or context cannot be created.
    explicit Window(const WindowDesc& desc);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const;
    void requestClose();

    // Both forget the previous key presses before handling new events.
    void pollEvents();
    void waitEvents();

    void swapBuffers();

    // True if the key or mouse button went down during the last pollEvents or waitEvents.
    bool wasPressed(Key key) const { return pressed_[static_cast<std::size_t>(key)]; }
    bool isDown(Key key) const { return down_[static_cast<std::size_t>(key)]; }
    // The first key or button that went down then, or None.
    Key firstPressed() const { return first_; }

    // Changes what is shown while running. The size is that of the window when not fullscreen.
    void setDisplay(bool fullscreen, int width, int height);
    void setVsync(bool vsync);
    // Of the main screen's desktop, or nothing known: {0, 0}.
    Size desktopSize() const;

    // Hides the cursor and keeps it in the window, for mouse look.
    void setCursorCaptured(bool captured);
    bool cursorCaptured() const { return captured_; }

    // Mouse movement during the last pollEvents while the cursor was captured.
    MouseDelta mouseDelta() const { return mouseDelta_; }

    // True if the left button went down during the last pollEvents or waitEvents.
    bool wasClicked() const { return clicked_; }

    // Where the free cursor is, in framebuffer pixels from the top left.
    CursorPosition cursorPosition() const;

    Size framebufferSize() const;
    double time() const;
    GLFWwindow* handle() const { return window_.get(); }

    // OpenGL function loader for the current context.
    static void* getGlProcAddress(const char* name);

private:
    struct Library {
        Library();
        ~Library();
        Library(const Library&) = delete;
        Library& operator=(const Library&) = delete;
    };
    struct WindowDeleter {
        void operator()(GLFWwindow* window) const;
    };

    static void onKey(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void onMouseMove(GLFWwindow* window, double x, double y);
    static void onMouseButton(GLFWwindow* window, int button, int action, int mods);

    void clearFrameInput();
    void press(Key key, int action);

    Library library_; // declared first so it is destroyed after the window
    std::unique_ptr<GLFWwindow, WindowDeleter> window_;
    std::array<bool, keyCount> pressed_{};
    std::array<bool, keyCount> down_{};
    Key first_ = Key::None;
    bool fullscreen_ = false;
    Size windowed_{}; // what to go back to from fullscreen
    MouseDelta mouseDelta_{};
    double lastMouseX_ = 0.0;
    double lastMouseY_ = 0.0;
    bool hasLastMouse_ = false;
    bool captured_ = false;
    bool clicked_ = false;
};

} // namespace ns::platform
