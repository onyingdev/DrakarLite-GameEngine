#pragma once

#include "Editor/IEditorPanel.h"

// how fast it runs. The worst frame matters too: an average hides short stutters
struct StatsPanel : IEditorPanel {
    float worst      = 0.0f;   // of the last full second, in milliseconds
    float worstSoFar = 0.0f;
    float second     = 0.0f;

    const char* name() const override { return "Stats"; }
    void draw() override;
};
