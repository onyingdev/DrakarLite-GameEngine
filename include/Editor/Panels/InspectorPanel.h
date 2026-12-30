#pragma once

#include "Editor/IEditorPanel.h"

struct Object;

// the selected object's name, transform and components
// it doesn't know any component: each one lists its own values in fields(), so new ones show up by themselves
struct InspectorPanel : IEditorPanel {
    const char* name() const override { return "Inspector"; }
    void draw() override;

    void drawComponents(Object& object);
};
