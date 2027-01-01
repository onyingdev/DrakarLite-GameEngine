#include "Editor/Panels/InspectorPanel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include "Core/Scene/EntityObjects.h"
#include "Core/Scene/Object.h"
#include "Editor/Editor.h"

// draws one line for every value a component lists
struct FieldDrawer : Fields {
    bool changed = false;

    // big numbers move faster than small ones
    static float dragSpeed(float value) { return std::max(0.01f, std::abs(value) * 0.005f); }

    void add(const std::string& name, float& value) override {
        if (ImGui::DragFloat(name.c_str(), &value, dragSpeed(value))) changed = true;
    }
    void add(const std::string& name, int& value) override {
        if (ImGui::DragInt(name.c_str(), &value, std::max(0.1f, dragSpeed((float)value)))) changed = true;
    }
    void add(const std::string& name, bool& value) override {
        if (ImGui::Checkbox(name.c_str(), &value)) changed = true;
    }
    void add(const std::string& name, std::string& value) override {
        char text[256];
        std::snprintf(text, sizeof(text), "%s", value.c_str());
        if (ImGui::InputText(name.c_str(), text, sizeof(text))) {
            value = text;
            changed = true;
        }
    }
    void add(const std::string& name, glm::vec2& value) override {
        if (ImGui::DragFloat2(name.c_str(), &value.x, 0.05f)) changed = true;
    }
    void add(const std::string& name, glm::vec3& value) override {
        if (ImGui::DragFloat3(name.c_str(), &value.x, 0.05f)) changed = true;
    }
};

void InspectorPanel::drawComponents(Object& object) {
    for (const auto& component : object.components) {
        ImGui::PushID(component.get());   // two components can both have a "speed"
        const char* title = component->typeName.empty() ? "Component" : component->typeName.c_str();
        if (ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen)) {
            FieldDrawer drawer;
            component->fields(drawer);
            if (drawer.changed) component->fieldsChanged();
        }
        ImGui::PopID();
    }
}

void InspectorPanel::draw() {
    Object* object = editor->selected.get();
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

    drawComponents(*object);

    // stopped: the parts from a .gobj file are still in the shared object. While playing they are the object's own
    if (auto* game = dynamic_cast<GameObject*>(object)) {
        for (GameObject* part = game->source.get(); part; part = part->source.get()) {
            ImGui::SeparatorText(("shared: " + part->name).c_str());
            ImGui::TextWrapped("Changes every object made from this file");
            drawComponents(*part);
        }
    }
    ImGui::PopID();
}
