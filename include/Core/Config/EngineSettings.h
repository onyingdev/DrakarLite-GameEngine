#pragma once
#include <algorithm>
#include <string>
#include <iostream>
#include <cctype>
//#include <nlohmann/json.hpp>
#include "Render/API/RendererCreateInfo.h"   // RenderBackend
#include "Render/API/RenderSettings.h"

struct FileManager;

/// Graphics backend. Drives both the renderer factory and the window creation pat
//already defined n RendererCreateInfo
//enum class RenderBackend { OpenGL, Vulkan };

/// How the window is presented.
enum class WindowMode {
    Windowed,    
    Fullscreen, 
    Borderless    
};

/**
 * How the window responds to manual resizing. The internal game size never changes with it.
 */
enum class ResizeMode {
    Free,        ///< any size (desktop default)
    Locked,      ///< not resizable; typical game behaviour, pairs with fullscreen
    KeepAspect   ///< resizable, but GLFW holds the configured aspect so the image is never stretched
};

// Note: comes from old engine
/// Frame-profiler toggles, consumed by Profiler at startup. Off by default; flip them in the settings file
/// to print per-stage timings without a rebuild.
struct ProfilerSettings {
    bool cpu         = false;   ///< chrono per-stage CPU/submission timing
    bool gpu         = false;   ///< GL_TIMESTAMP GPU timing
    bool detail      = false;   ///< also record the finer renderer subsections
    int  reportEvery = 60;      ///< frames per averaged print

    /// Physics step self-profiling, grouped under "profiler.physics". Defaults match the in-code defaults, so
    /// behaviour is unchanged when the block is absent.
    bool physTimings = false;   ///< detect/solve/total line
    bool physSolver  = false;   ///< island + detection breakdown
    bool physPrint   = false;   ///< per-body awake-state dump

    /// 1.8.0: print each view's draw calls and state changes per pass every reportEvery frames ("[prof-draws]",
    /// Render/API/RenderStats.h). The counting itself always runs; this only prints it. Appended last.
    bool renderStats = false;

    /// Print a frame far longer than the usual, with its longest sections ("[prof-spike]"); and what makes voxel GI
    /// light its voxels again ("[VoxelGI] light cache"). Both also switch live in Edit > Settings > Debug.
    bool spikes        = false;
    bool voxelLightLog = false;
};

/// Platform/window configuration
struct WindowSettings {
    int         width  = 1920;   // of the normal window, and the resolution in Fullscreen. Borderless doesn't use it
    int         height = 1080;
    std::string title  = "DrakarEngine OpenGL";
    WindowMode  mode   = WindowMode::Windowed;
    ResizeMode  resize = ResizeMode::Free;

    bool        vsync  = false;
    int         glMajor = 4, glMinor = 6;

    int         maxFps             = 0;
    bool        reduceInBackground = true;
    int         backgroundFps      = 30;

    bool        limiterLowLatency  = false;

    //release build, doesnt output error or executes terminal
    bool        glNoError          = false;
};

/**
 * Every engine and graphics default in one place, loaded at startup from the path
 * EngineConfig::paths.engineSettings names. The shipped file is the authoritative example of the schema.
 */
struct EngineSettings {
    RenderBackend    backend = RenderBackend::OpenGL;
    WindowSettings   window;
    std::string      scene = "assets/scenes/root.scn";   ///< the one the engine starts with
    RenderSettings   render;    ///< internal resolution + AA, consumed by IRenderer

    // for now only the scene and the window's title, mode, size, resize and vsync are in the file
    // load: false when it can't be read. Mistakes in it are printed, and that value keeps its default
    //   settings.load(files, "config/settings.yaml");
    bool load(FileManager& files, const std::string& path);
    bool save(FileManager& files, const std::string& path) const;

    // the same for render, in its own file: the backend, the size the game is drawn at, the background color and the texture filter
    //   settings.loadRender(files, "render/render.yaml");
    bool loadRender(FileManager& files, const std::string& path);
    bool saveRender(FileManager& files, const std::string& path) const;
};
