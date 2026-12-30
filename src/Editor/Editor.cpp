#include "Editor/Editor.h"

#include <imgui.h>
#include "Core/engine.h"

void Editor::draw() {
    // play and stop swap every object for another one, so the selected one is gone
    const Scene* now = &Engine::instance().world().active();
    if (now != shown) selected = nullptr;
    shown = now;

    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Panels")) {
            for (const auto& panel : panels) ImGui::MenuItem(panel->name(), nullptr, &panel->open);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            WindowSettings window = Engine::instance().settings().window;
            bool changed = false;

            if (ImGui::MenuItem("Windowed", nullptr, window.mode == WindowMode::Windowed)) {
                window.mode = WindowMode::Windowed;
                changed = true;
            }
            if (ImGui::MenuItem("Borderless", nullptr, window.mode == WindowMode::Borderless)) {
                window.mode = WindowMode::Borderless;
                changed = true;
            }
            if (ImGui::MenuItem("Fullscreen", nullptr, window.mode == WindowMode::Fullscreen)) {
                window.mode = WindowMode::Fullscreen;
                changed = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("VSync", nullptr, &window.vsync)) changed = true;

            if (changed) Engine::instance().setWindow(window);
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    // lets panels stick to the sides. The middle stays empty, so the game shows through
    ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

    for (const auto& panel : panels) {
        if (!panel->open) continue;
        if (ImGui::Begin(panel->name(), &panel->open)) panel->draw();
        ImGui::End();   // always, also when Begin says it's folded
    }
}
