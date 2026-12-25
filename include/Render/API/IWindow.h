#pragma once

#include <memory>
#include <vector>
#include "Core/Services/IInputDevice.h"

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
        
        virtual double time() const = 0;

        // the devices this window can read, ready for the InputManager. Call it once
        virtual std::vector<std::unique_ptr<IInputDevice>> createInputDevices() = 0;

        virtual GLLoaderFn glLoader() const { return nullptr; }
};