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
}

Window::~Window() = default;

bool Window::shouldClose() const {
    return glfwWindowShouldClose(window_.get()) == GLFW_TRUE;
}

void Window::requestClose() {
    glfwSetWindowShouldClose(window_.get(), GLFW_TRUE);
}

void Window::pollEvents() {
    pressed_.fill(false);
    glfwPollEvents();
}

void Window::waitEvents() {
    pressed_.fill(false);
    glfwWaitEvents();
}

void Window::swapBuffers() {
    glfwSwapBuffers(window_.get());
}

Size Window::framebufferSize() const {
    Size size;
    glfwGetFramebufferSize(window_.get(), &size.width, &size.height);
    return size;
}

double Window::time() const {
    return glfwGetTime();
}

void* Window::getGlProcAddress(const char* name) {
    return reinterpret_cast<void*>(glfwGetProcAddress(name));
}

void Window::onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    static constexpr std::array<int, keyCount> glfwKeys{
        GLFW_KEY_ESCAPE, GLFW_KEY_F1,           GLFW_KEY_F9,
        GLFW_KEY_R,      GLFW_KEY_LEFT_CONTROL, GLFW_KEY_RIGHT_CONTROL};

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

} // namespace ns::platform
