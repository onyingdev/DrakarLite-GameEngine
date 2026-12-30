#pragma once

#include <memory>
#include <vector>
#include "Core/Services/IInputDevice.h"

struct WindowSettings;

using GLLoaderFn = void* (*)(const char* name);

//this is an architectural change. previous version (original engine) used an 
//opengl wrapper window for vulkan and other APIs, this time we are using a new window class
//using the factory pattern the same way for the GL backend
//change window to another layout like platform?

class IWindow {
    public:
        virtual ~IWindow() = default;

        virtual void pollEvents() = 0;
        virtual void swapBuffers() = 0;
        virtual bool shouldClose() const = 0;

        virtual void requestQuit() = 0;

        virtual int width() const = 0;
        virtual int height() const = 0;
        
        // window mode and vsync, also while running. The size is only used in Fullscreen
        virtual void apply(const WindowSettings& settings) = 0;

        // true hides the mouse and keeps it in the window. It still reports how far it moves, without stopping at the edge
        virtual void lockCursor(bool lock) = 0;

        virtual double time() const = 0;

        // the devices this window can read, ready for the InputManager. Call it once
        virtual std::vector<std::unique_ptr<IInputDevice>> createInputDevices() = 0;

        // the window's half of ImGui: mouse, keyboard and panels dragged out. The renderer has the other half
        virtual void initUI() = 0;
        virtual void beginUI() = 0;          // every frame, before ImGui::NewFrame
        virtual void drawDetachedUI() = 0;   // every frame, after the renderer's drawUI
        virtual void shutdownUI() = 0;

        virtual GLLoaderFn glLoader() const { return nullptr; }
};