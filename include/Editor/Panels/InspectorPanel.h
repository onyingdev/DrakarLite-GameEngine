#pragma once

#include "Editor/IEditorPanel.h"

// the selected item's values. Only name and transform: components can't list their values yet
struct InspectorPanel : IEditorPanel {
    const char* name() const override { return "Inspector"; }
    void draw() override;
};
