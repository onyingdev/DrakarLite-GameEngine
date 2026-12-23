#pragma once
#include "Render/API/IWindow.h"
#include "Render/API/RenderSettings.h"

//This file contains info to create the renderer, taken from EngineSettings plus other live objects.
//The reason of this change is to keep a consistent backend integration across multiple APIs
//both openGL and vulkan (or other) would be integrated on a similar way, you just need to edit/create the needed files
//we also separete the logic to read data and create data for later improvements on the VFS

enum class RenderBackend { OpenGL };   // later add vulkan, dx11, dx12 etc

struct RendererCreateInfo {
    RenderBackend backend = RenderBackend::OpenGL;
    IWindow*      window  = nullptr;   // borrowed: must outlive the renderer
    RenderSettings render;
};