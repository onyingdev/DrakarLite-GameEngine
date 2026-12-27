#pragma once

#include "Editor/IEditorPanel.h"

struct Scene;

// every object in the scene, nested scenes included. Click one to select it
struct SceneTreePanel : IEditorPanel {
    const char* name() const override { return "Scene"; }
    void draw() override;

    void drawScene(const Scene& scene);

    // T is GameObject or CanvasObject: both have children, each of its own type
    template<typename T>
    void drawObject(T& object);
};
