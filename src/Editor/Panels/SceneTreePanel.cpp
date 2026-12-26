#include "Editor/Panels/SceneTreePanel.h"

#include <imgui.h>
#include "Core/engine.h"
#include "Editor/Editor.h"

void SceneTreePanel::draw() { drawScene(Engine::instance().world().active()); }

template<typename T>
void SceneTreePanel::drawItem(T& item) {
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (editor->selected == &item)              flags |= ImGuiTreeNodeFlags_Selected;
    if (item.children.empty() && !item.scene)   flags |= ImGuiTreeNodeFlags_Leaf;   // no arrow

    const bool unfolded = ImGui::TreeNodeEx(&item, flags, "%s", item.name.c_str());
    if (ImGui::IsItemClicked()) editor->selected = &item;
    if (!unfolded) return;

    for (const auto& child : item.children) drawItem(*child);
    if (item.scene) drawScene(*item.scene);
    ImGui::TreePop();
}

void SceneTreePanel::drawScene(const Scene& scene) {
    for (const auto& item : scene.gameItems)   drawItem(*item);
    for (const auto& item : scene.canvasItems) drawItem(*item);
}
