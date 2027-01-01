#include "Editor/Panels/SceneTreePanel.h"

#include <imgui.h>
#include "Core/engine.h"
#include "Editor/Editor.h"

void SceneTreePanel::draw() { drawScene(Engine::instance().world().active()); }

template<typename T>
void SceneTreePanel::drawObject(T& object) {
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (editor->selected.get() == &object)          flags |= ImGuiTreeNodeFlags_Selected;
    if (object.children.empty() && !object.scene)   flags |= ImGuiTreeNodeFlags_Leaf;   // no arrow

    const bool unfolded = ImGui::TreeNodeEx(&object, flags, "%s", object.name.c_str());
    if (ImGui::IsItemClicked()) editor->selected = &object;
    if (!unfolded) return;

    for (const auto& child : object.children) drawObject(*child);
    if (object.scene) drawScene(*object.scene);
    ImGui::TreePop();
}

void SceneTreePanel::drawScene(const Scene& scene) {
    for (const auto& object : scene.gameObjects)   drawObject(*object);
    for (const auto& object : scene.canvasObjects) drawObject(*object);

    // one line each: thousands of entities would fill the panel
    for (const auto& object : scene.entityObjects) {
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (editor->selected.get() == object.get()) flags |= ImGuiTreeNodeFlags_Selected;
        const bool unfolded = ImGui::TreeNodeEx(object.get(), flags, "%s (%d)", object->name.c_str(), (int)object->entities.count());
        if (ImGui::IsItemClicked()) editor->selected = object.get();
        if (unfolded) ImGui::TreePop();
    }
}
