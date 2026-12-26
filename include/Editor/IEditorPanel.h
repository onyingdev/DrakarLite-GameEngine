#pragma once

struct Editor;

// one window of the editor. Each type has its own file in Editor/Panels
struct IEditorPanel {
    bool    open   = true;
    Editor* editor = nullptr;   // the editor that holds this panel, for the selection

    virtual ~IEditorPanel() = default;
    virtual const char* name() const = 0;   // the window's title, different for every panel
    virtual void draw() = 0;                // only what goes inside the window
};
