#include "Editor/Panels/InspectorPanel.h"

#include <cstdio>
#include <imgui.h>
#include "Core/Scene/EntityObjects.h"
#include "Core/Scene/Object.h"
#include "Editor/Editor.h"

void InspectorPanel::draw() {
    Object* object = editor->selected;
    if (!object) {
        ImGui::TextUnformatted("Nothing selected");
        return;
    }

    ImGui::PushID(object);   // so text being typed for one object never ends up in the next one

    char text[128];
    std::snprintf(text, sizeof(text), "%s", object->name.c_str());
    if (ImGui::InputText("Name", text, sizeof(text))) object->name = text;

    Transform3D* place = nullptr;
    if (auto* game = dynamic_cast<GameObject*>(object)) place = &game->transform;
    if (auto* pool = dynamic_cast<EntityObjects*>(object)) {
        place = &pool->transform;
        ImGui::Text("Entities: %d, room for %d", (int)pool->entities.count(), pool->reserve);
    }
    if (place) {
        ImGui::DragFloat3("Position", &place->position.x, 0.05f);
        ImGui::DragFloat3("Rotation", &place->rotation.x, 0.5f);
        ImGui::DragFloat3("Scale",    &place->scale.x,    0.01f);
    }
    if (auto* canvas = dynamic_cast<CanvasObject*>(object)) {
        ImGui::DragFloat2("Position", &canvas->transform.position.x, 0.005f);
        ImGui::DragFloat2("Size",     &canvas->transform.size.x, 1.0f, 1.0f, 4000.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    }

    ImGui::Text("Components: %d", (int)object->components.size());
    ImGui::PopID();
}
