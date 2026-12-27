#include "platform/window.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <format>
#include <stdexcept>

namespace ns::platform {
namespace {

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

    window_.reset(
        glfwCreateWindow(desc.width, desc.height, desc.title.c_str(), nullptr, nullptr));
    if (!window_) {
        throw std::runtime_error(
            std::format("Could not create an OpenGL 4.5 window: {}", lastGlfwError()));
    }

    glfwMakeContextCurrent(window_.get());
    glfwSwapInterval(desc.vsync ? 1 : 0);
    glfwSetWindowUserPointer(window_.get(), this);
    glfwSetKeyCallback(window_.get(), &Window::onKey);
    glfwSetCursorPosCallback(window_.get(), &Window::onMouseMove);
    glfwSetMouseButtonCallback(window_.get(), &Window::onMouseButton);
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

void Window::onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    static constexpr std::array<int, keyCount> glfwKeys{
        GLFW_KEY_ESCAPE,       GLFW_KEY_F1,            GLFW_KEY_F2,    GLFW_KEY_F9,    GLFW_KEY_R,
        GLFW_KEY_LEFT_CONTROL, GLFW_KEY_RIGHT_CONTROL, GLFW_KEY_W,     GLFW_KEY_A,
        GLFW_KEY_S,            GLFW_KEY_D,             GLFW_KEY_C,     GLFW_KEY_SPACE,
        GLFW_KEY_LEFT_SHIFT,   GLFW_KEY_E,             GLFW_KEY_F5,            GLFW_KEY_F6,
        GLFW_KEY_F3,           GLFW_KEY_F8,            GLFW_KEY_F4,    GLFW_KEY_ENTER,
        GLFW_KEY_F,            GLFW_KEY_1,             GLFW_KEY_2,     GLFW_KEY_3,
        GLFW_KEY_4,            GLFW_KEY_UP,            GLFW_KEY_DOWN,  GLFW_KEY_LEFT,
        GLFW_KEY_RIGHT};

    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    for (std::size_t i = 0; i < keyCount; ++i) {
        if (glfwKeys[i] != key) {
            continue;
        }
        if (action == GLFW_PRESS) {
            self->pressed_[i] = true;
            self->down_[i] = true;
        } else if (action == GLFW_RELEASE) {
            self->down_[i] = false;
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
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        static_cast<Window*>(glfwGetWindowUserPointer(window))->clicked_ = true;
    }
}

} // namespace ns::platform
