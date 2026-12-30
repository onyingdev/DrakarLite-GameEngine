#pragma once

#include "Editor/IEditorPanel.h"

// the picture of the game: its own camera while playing, the editor's while stopped
// closed, the engine draws the picture straight on the window, behind the panels
struct GamePanel : IEditorPanel {
    bool dragging = false;   // a mouse button went down on the picture and is still held

    GamePanel() { startsInMiddle = true; }

    const char* name() const override { return "Game"; }
    void draw() override;
};
