#pragma once

#include <memory>
#include <vector>
#include "Core/Scene/Ref.h"
#include "Editor/IEditorPanel.h"

struct Scene;

// holds the panels and what they share. What a panel shows belongs in the panel, not here
struct Editor {
    std::vector<std::unique_ptr<IEditorPanel>> panels;
    Ref<Object> selected;             // the tree sets it, the inspector shows it

    const Scene* shown = nullptr;   // the scene of the last frame

    template<typename T>
    T* addPanel() {
        auto panel = std::make_unique<T>();
        panel->editor = this;
        T* result = panel.get();
        panels.push_back(std::move(panel));
        return result;
    }

    // every open panel. Call it between ImGui::NewFrame and ImGui::Render
    void draw();
};
