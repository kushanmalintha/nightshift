#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>

struct GLFWwindow;

namespace ns::platform {

enum class Key {
    Escape, F1, F2, F9, R, LeftControl, RightControl,
    W, A, S, D, C, Space, LeftShift, E, F5, F6, F3, F8, F4, Enter,
    F, Num1, Num2, Num3, Num4,
    Up, Down, Left, Right,
    Count
};

struct WindowDesc {
    int width = 0;
    int height = 0;
    std::string title;
    bool vsync = true;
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

    // True if the key went down during the last pollEvents or waitEvents.
    bool wasPressed(Key key) const { return pressed_[static_cast<std::size_t>(key)]; }
    bool isDown(Key key) const { return down_[static_cast<std::size_t>(key)]; }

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
    static constexpr std::size_t keyCount = static_cast<std::size_t>(Key::Count);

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

    Library library_; // declared first so it is destroyed after the window
    std::unique_ptr<GLFWwindow, WindowDeleter> window_;
    std::array<bool, keyCount> pressed_{};
    std::array<bool, keyCount> down_{};
    MouseDelta mouseDelta_{};
    double lastMouseX_ = 0.0;
    double lastMouseY_ = 0.0;
    bool hasLastMouse_ = false;
    bool captured_ = false;
    bool clicked_ = false;
};

} // namespace ns::platform
