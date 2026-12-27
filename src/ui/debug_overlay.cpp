#include "ui/debug_overlay.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <stdexcept>

namespace ns::ui {

DebugOverlay::DebugOverlay(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // do not write imgui.ini
    ImGui::StyleColorsDark();

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
        ImGui::DestroyContext();
        throw std::runtime_error("Could not start the ImGui window backend");
    }
    if (!ImGui_ImplOpenGL3_Init("#version 450 core")) {
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("Could not start the ImGui OpenGL backend");
    }
}

DebugOverlay::~DebugOverlay() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void DebugOverlay::draw(const FrameStats& stats) {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Debug (F1)", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("FPS         %.1f", stats.fps);
        ImGui::Text("Frame time  %.2f ms", stats.frameMs);
        ImGui::Text("Update time %.3f ms", stats.updateMs);
        ImGui::Text("Draw calls  %d", stats.drawCalls);
        ImGui::Text("Lights      %d", stats.lightCount);
        ImGui::Text("Position    %.2f %.2f %.2f", stats.position[0], stats.position[1],
                    stats.position[2]);
        ImGui::Text("Yaw, pitch  %.0f, %.0f", stats.yawDegrees, stats.pitchDegrees);
        ImGui::Separator();
        ImGui::TextUnformatted("WASD move, Shift faster\nSpace up, C down\nClick to look around\n"
                               "Ctrl+R reload shaders\nF9 screenshot\nEsc free mouse, then quit");
    }
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool DebugOverlay::wantsMouse() const {
    return ImGui::GetIO().WantCaptureMouse;
}

} // namespace ns::ui
