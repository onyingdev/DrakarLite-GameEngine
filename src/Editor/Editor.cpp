#include "Editor/Editor.h"

#include <iostream>
#include <string>
#include <imgui.h>
#include <imgui_internal.h>   // BeginViewportSideBar, for the toolbar
#include "Components/CameraComponent.h"
#include "Core/engine.h"

void Editor::draw() {
    Engine& engine = Engine::instance();
    World&  world  = engine.world();

    // OverActive: also while typing in a text box
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_RouteOverActive))
        engine.scenes().save();

    // ----------------- menu bar
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::BeginMenu("Open Scene")) {
                if (ImGui::IsWindowAppearing()) engine.files().scan();   // also finds scenes made since the start

                std::string chosen;
                for (const auto& [path, record] : engine.files().records) {
                    // tools.scn is the engine's own, it's always open
                    if (record.missing || !path.starts_with("assets/") || !path.ends_with(".scn") || path == "assets/scenes/tools.scn") continue;
                    const auto loaded = engine.scenes().scenes.find(path);
                    const bool current = loaded != engine.scenes().scenes.end() && loaded->second == world.root;
                    if (ImGui::MenuItem(path.c_str(), nullptr, current)) chosen = path;
                }

                // the old one stays loaded, so its unsaved changes aren't lost and Save still writes them
                if (!chosen.empty()) {
                    const std::shared_ptr<Scene> scene = engine.scenes().loadScene(chosen);   // it already says why it can't
                    if (scene && !findCamera(*scene).camera)
                        std::cerr << "[Editor] " << chosen << " has no camera, its 3D objects won't be drawn while playing\n";
                    world.open(scene);
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Save", "Ctrl+S")) engine.scenes().save();
            ImGui::Separator();
            if (ImGui::MenuItem("Quit")) engine.requestQuit();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Panels")) {
            for (const auto& panel : panels) ImGui::MenuItem(panel->name(), nullptr, &panel->open);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            WindowSettings window = engine.settings().window;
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

            if (changed) engine.setWindow(window);
            ImGui::EndMenu();
        }

        // in the far right corner: borderless and fullscreen have no X to close the window
        const float exitWidth = ImGui::CalcTextSize("X").x + ImGui::GetStyle().ItemSpacing.x * 2.0f;
        ImGui::SameLine(ImGui::GetWindowWidth() - exitWidth);
        if (ImGui::MenuItem("X")) engine.requestQuit();
        ImGui::SetItemTooltip("Exit");
        ImGui::EndMainMenuBar();
    }

    // ----------------- toolbar, a strip under the menu bar. The panels dock below it
    const float toolbarHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2.0f;
    const ImGuiWindowFlags toolbarFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::BeginViewportSideBar("Toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, toolbarHeight, toolbarFlags)) {
        const bool  playing = world.live != nullptr;   // how it was before the buttons change it
        const bool  paused  = world.paused;
        const float height  = ImGui::GetFrameHeight();
        const float half    = ImGui::GetFontSize() * 0.4f;   // of a symbol
        const ImVec2 buttonSize(height * 1.5f, height);

        // the font has no play, stop and pause symbols, so they are drawn on top of empty buttons
        ImDrawList* shapes = ImGui::GetWindowDrawList();

        // play: triangle, stop: square
        if (ImGui::Button("##play", buttonSize)) {
            if (playing) world.stop();
            else         world.play();
        }
        ImGui::SetItemTooltip(playing ? "Stop" : "Play");
        float x = ImGui::GetItemRectMin().x + buttonSize.x * 0.5f;   // the middle of the button
        float y = ImGui::GetItemRectMin().y + buttonSize.y * 0.5f;
        ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
        if (playing) shapes->AddRectFilled(ImVec2(x - half, y - half), ImVec2(x + half, y + half), color);
        else         shapes->AddTriangleFilled(ImVec2(x - half, y - half), ImVec2(x + half, y), ImVec2(x - half, y + half), color);

        // pause: two bars, resume: triangle
        ImGui::SameLine();
        ImGui::BeginDisabled(!playing);
        if (ImGui::Button("##pause", buttonSize)) world.paused = !paused;
        ImGui::SetItemTooltip(paused ? "Resume" : "Pause");
        x = ImGui::GetItemRectMin().x + buttonSize.x * 0.5f;
        color = ImGui::GetColorU32(ImGuiCol_Text);   // again: it's greyed out while disabled
        if (paused) {
            shapes->AddTriangleFilled(ImVec2(x - half, y - half), ImVec2(x + half, y), ImVec2(x - half, y + half), color);
        } else {
            shapes->AddRectFilled(ImVec2(x - half, y - half), ImVec2(x - half * 0.3f, y + half), color);
            shapes->AddRectFilled(ImVec2(x + half * 0.3f, y - half), ImVec2(x + half, y + half), color);
        }
        ImGui::EndDisabled();
    }
    ImGui::End();   // always, same as the panels

    // play and stop swap every object for another one, so the selected one is gone
    // after the toolbar and before the panels: its buttons can do that in this same frame
    const Scene* now = &world.active();
    if (now != shown) selected = nullptr;
    shown = now;

    // ----------------- panels

    // lets panels stick to the sides. Without a panel in the middle, the window shows through there
    const ImGuiID dockspace = ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

    for (const auto& panel : panels) {
        if (!panel->open) continue;
        if (panel->startsInMiddle) ImGui::SetNextWindowDockID(dockspace, ImGuiCond_FirstUseEver);
        if (ImGui::Begin(panel->name(), &panel->open)) panel->draw();
        ImGui::End();   // always, also when Begin says it's folded
    }
}
