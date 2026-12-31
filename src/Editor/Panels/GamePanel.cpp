#include "Editor/Panels/GamePanel.h"

#include <algorithm>
#include <imgui.h>
#include "Core/engine.h"
#include "Render/API/IRenderer.h"

void GamePanel::draw() {
    Engine& engine = Engine::instance();

    // biggest size that fits the panel without stretching the picture, in the middle
    const RenderSettings& render = engine.settings().render;
    const ImVec2 room  = ImGui::GetContentRegionAvail();
    const float  scale = std::min(room.x / render.renderWidth, room.y / render.renderHeight);
    if (scale <= 0.0f) return;   // no room at all

    const ImVec2 size(render.renderWidth * scale, render.renderHeight * scale);
    const ImVec2 corner = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(corner.x + (room.x - size.x) * 0.5f, corner.y + (room.y - size.y) * 0.5f));

    // upside down: OpenGL starts at the bottom row, ImGui at the top
    ImGui::Image((ImTextureID)engine.renderer().pictureTexture(), size, ImVec2(0, 1), ImVec2(1, 0));

    const ImVec2 start   = ImGui::GetItemRectMin();
    const ImVec2 pointer = ImGui::GetMousePos();
    mouse.x = (pointer.x - start.x) / size.x * 2.0f - 1.0f;
    mouse.y = 1.0f - (pointer.y - start.y) / size.y * 2.0f;   // ImGui counts y downwards

    // ImGui keeps the mouse for itself over any panel. Over the picture it belongs to the game
    // also when a drag that started here leaves the panel, so looking around doesn't stop at the edge
    hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    if (hovered && clicked) dragging = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseDown(ImGuiMouseButton_Right)) dragging = false;

    if (hovered || dragging) ImGui::SetNextFrameWantCaptureMouse(false);
    // holding a button on a panel also takes the keys. But never while typing in a text box
    if (dragging && !ImGui::GetIO().WantTextInput) ImGui::SetNextFrameWantCaptureKeyboard(false);
}
