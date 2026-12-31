#pragma once

#include <glm/glm.hpp>
#include "Editor/IEditorPanel.h"

// the picture of the game: its own camera while playing, the editor's while stopped
// closed, the engine draws the picture straight on the window, behind the panels
struct GamePanel : IEditorPanel {
    bool dragging = false;   // a mouse button went down on the picture and is still held
    bool hovered  = false;   // the mouse is over the picture
    glm::vec2 mouse{0.0f};   // where on the picture: -1 = left or bottom edge, 1 = right or top edge

    GamePanel() { startsInMiddle = true; }

    const char* name() const override { return "Game"; }
    void draw() override;
};
