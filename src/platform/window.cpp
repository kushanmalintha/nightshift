#include "platform/window.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>

namespace ns::platform {
namespace {

// The GLFW codes of each Key, for the keyboard. None and the mouse buttons have none.
int glfwKey(Key key) {
    if (key >= Key::A && key <= Key::Z) {
        return GLFW_KEY_A + (static_cast<int>(key) - static_cast<int>(Key::A));
    }
    if (key >= Key::Num0 && key <= Key::Num9) {
        return GLFW_KEY_0 + (static_cast<int>(key) - static_cast<int>(Key::Num0));
    }
    if (key >= Key::F1 && key <= Key::F12) {
        return GLFW_KEY_F1 + (static_cast<int>(key) - static_cast<int>(Key::F1));
    }
    if (key >= Key::Keypad0 && key <= Key::Keypad9) {
        return GLFW_KEY_KP_0 + (static_cast<int>(key) - static_cast<int>(Key::Keypad0));
    }
    switch (key) {
    case Key::Escape: return GLFW_KEY_ESCAPE;
    case Key::Enter: return GLFW_KEY_ENTER;
    case Key::Space: return GLFW_KEY_SPACE;
    case Key::Tab: return GLFW_KEY_TAB;
    case Key::Backspace: return GLFW_KEY_BACKSPACE;
    case Key::Insert: return GLFW_KEY_INSERT;
    case Key::Delete: return GLFW_KEY_DELETE;
    case Key::Home: return GLFW_KEY_HOME;
    case Key::End: return GLFW_KEY_END;
    case Key::PageUp: return GLFW_KEY_PAGE_UP;
    case Key::PageDown: return GLFW_KEY_PAGE_DOWN;
    case Key::CapsLock: return GLFW_KEY_CAPS_LOCK;
    case Key::LeftShift: return GLFW_KEY_LEFT_SHIFT;
    case Key::RightShift: return GLFW_KEY_RIGHT_SHIFT;
    case Key::LeftControl: return GLFW_KEY_LEFT_CONTROL;
    case Key::RightControl: return GLFW_KEY_RIGHT_CONTROL;
    case Key::LeftAlt: return GLFW_KEY_LEFT_ALT;
    case Key::RightAlt: return GLFW_KEY_RIGHT_ALT;
    case Key::Up: return GLFW_KEY_UP;
    case Key::Down: return GLFW_KEY_DOWN;
    case Key::Left: return GLFW_KEY_LEFT;
    case Key::Right: return GLFW_KEY_RIGHT;
    case Key::Minus: return GLFW_KEY_MINUS;
    case Key::Equals: return GLFW_KEY_EQUAL;
    case Key::LeftBracket: return GLFW_KEY_LEFT_BRACKET;
    case Key::RightBracket: return GLFW_KEY_RIGHT_BRACKET;
    case Key::Backslash: return GLFW_KEY_BACKSLASH;
    case Key::Semicolon: return GLFW_KEY_SEMICOLON;
    case Key::Apostrophe: return GLFW_KEY_APOSTROPHE;
    case Key::Grave: return GLFW_KEY_GRAVE_ACCENT;
    case Key::Comma: return GLFW_KEY_COMMA;
    case Key::Period: return GLFW_KEY_PERIOD;
    case Key::Slash: return GLFW_KEY_SLASH;
    default: return GLFW_KEY_UNKNOWN;
    }
}

std::string lastGlfwError() {
    const char* description = nullptr;
    glfwGetError(&description);
    return description != nullptr ? description : "unknown GLFW error";
}

} // namespace

Window::Library::Library() {
    if (glfwInit() != GLFW_TRUE) {
        throw std::runtime_error(std::format("Could not start GLFW: {}", lastGlfwError()));
    }
}

Window::Library::~Library() {
    glfwTerminate();
}

void Window::WindowDeleter::operator()(GLFWwindow* window) const {
    glfwDestroyWindow(window);
}

Window::Window(const WindowDesc& desc) {
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, desc.debugContext ? GLFW_TRUE : GLFW_FALSE);

    windowed_ = {desc.width, desc.height};
    window_.reset(
        glfwCreateWindow(desc.width, desc.height, desc.title.c_str(), nullptr, nullptr));
    if (!window_) {
        throw std::runtime_error(
            std::format("Could not create an OpenGL 4.5 window: {}", lastGlfwError()));
    }

    glfwMakeContextCurrent(window_.get());
    glfwSetWindowUserPointer(window_.get(), this);
    glfwSetKeyCallback(window_.get(), &Window::onKey);
    glfwSetCursorPosCallback(window_.get(), &Window::onMouseMove);
    glfwSetMouseButtonCallback(window_.get(), &Window::onMouseButton);
    if (desc.fullscreen) {
        setDisplay(true, desc.width, desc.height);
    }
    setVsync(desc.vsync);
}

void Window::setDisplay(bool fullscreen, int width, int height) {
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
    const bool resized = width != windowed_.width || height != windowed_.height;
    windowed_ = {width, height};
    if (mode == nullptr) {
        if (!fullscreen) {
            glfwSetWindowSize(window_.get(), width, height);
        }
        return;
    }
    if (fullscreen == fullscreen_ && (fullscreen || !resized)) {
        return;
    }
    fullscreen_ = fullscreen;
    int left = 0;
    int top = 0;
    glfwGetMonitorPos(monitor, &left, &top);
    if (fullscreen) {
        // At the desktop's own mode, so that the screen does not change resolution.
        glfwSetWindowMonitor(window_.get(), monitor, 0, 0, mode->width, mode->height,
                             mode->refreshRate);
    } else {
        // In the middle of the screen, with its title bar kept on it.
        constexpr int titleBar = 32;
        const int x = left + std::max(0, (mode->width - width) / 2);
        const int y = top + std::max(titleBar, (mode->height - height) / 2);
        glfwSetWindowMonitor(window_.get(), nullptr, x, y, width, height, GLFW_DONT_CARE);
    }
    hasLastMouse_ = false;
}

void Window::setVsync(bool vsync) {
    glfwSwapInterval(vsync ? 1 : 0);
}

Size Window::desktopSize() const {
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
    return mode != nullptr ? Size{mode->width, mode->height} : Size{};
}

Window::~Window() = default;

bool Window::shouldClose() const {
    return glfwWindowShouldClose(window_.get()) == GLFW_TRUE;
}

void Window::requestClose() {
    glfwSetWindowShouldClose(window_.get(), GLFW_TRUE);
}

void Window::pollEvents() {
    clearFrameInput();
    glfwPollEvents();
}

void Window::waitEvents() {
    clearFrameInput();
    glfwWaitEvents();
}

void Window::clearFrameInput() {
    pressed_.fill(false);
    mouseDelta_ = {};
    clicked_ = false;
    first_ = Key::None;
}

void Window::setCursorCaptured(bool captured) {
    captured_ = captured;
    hasLastMouse_ = false; // the cursor position jumps when the mode changes
    glfwSetInputMode(window_.get(), GLFW_CURSOR,
                     captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported() == GLFW_TRUE) {
        glfwSetInputMode(window_.get(), GLFW_RAW_MOUSE_MOTION, captured ? GLFW_TRUE : GLFW_FALSE);
    }
}

void Window::swapBuffers() {
    glfwSwapBuffers(window_.get());
}

Size Window::framebufferSize() const {
    Size size;
    glfwGetFramebufferSize(window_.get(), &size.width, &size.height);
    return size;
}

CursorPosition Window::cursorPosition() const {
    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(window_.get(), &x, &y);
    // The cursor is in screen units, which need not be pixels.
    Size window;
    glfwGetWindowSize(window_.get(), &window.width, &window.height);
    const Size pixels = framebufferSize();
    if (window.width <= 0 || window.height <= 0) {
        return {};
    }
    return {static_cast<float>(x * pixels.width / window.width),
            static_cast<float>(y * pixels.height / window.height)};
}

double Window::time() const {
    return glfwGetTime();
}

void* Window::getGlProcAddress(const char* name) {
    return reinterpret_cast<void*>(glfwGetProcAddress(name));
}

void Window::press(Key key, int action) {
    const auto index = static_cast<std::size_t>(key);
    if (action == GLFW_PRESS) {
        pressed_[index] = true;
        down_[index] = true;
        if (first_ == Key::None) {
            first_ = key;
        }
    } else if (action == GLFW_RELEASE) {
        down_[index] = false;
    }
}

void Window::onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (key == GLFW_KEY_UNKNOWN) {
        return;
    }
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    for (std::size_t i = 1; i < keyCount; ++i) {
        const auto candidate = static_cast<Key>(i);
        if (glfwKey(candidate) == key) {
            self->press(candidate, action);
            return;
        }
    }
}

void Window::onMouseMove(GLFWwindow* window, double x, double y) {
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (self->captured_ && self->hasLastMouse_) {
        self->mouseDelta_.x += static_cast<float>(x - self->lastMouseX_);
        self->mouseDelta_.y += static_cast<float>(y - self->lastMouseY_);
    }
    self->lastMouseX_ = x;
    self->lastMouseY_ = y;
    self->hasLastMouse_ = true;
}

void Window::onMouseButton(GLFWwindow* window, int button, int action, int /*mods*/) {
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    constexpr Key buttons[] = {Key::MouseLeft, Key::MouseRight, Key::MouseMiddle, Key::Mouse4,
                               Key::Mouse5}; // in GLFW's order
    if (button < 0 || button >= static_cast<int>(std::size(buttons))) {
        return;
    }
    self->press(buttons[button], action);
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        self->clicked_ = true;
    }
}

} // namespace ns::platform
