#pragma once

#include <cstdint>
#include <memory>
#include "Core/Config/EngineSettings.h"
#include "Core/FileManager.h"
#include "Core/InputManager.h"
#include "Core/Scene/SceneFiles.h"
#include "Core/Scene/World.h"
#include "Editor/Editor.h"

class IRenderer;
class IShader;
struct GamePanel;

enum class PlayState {
    Stopped,   ///< Sim frozen, scene in its on-disk state. Editable.
    Playing,   ///< The game is running. The editor UI can still be accessed.
    Paused     ///< Frozen. No editing allowed.
};

// from the camera through the mouse, into the world. See Engine::mouseRay
struct MouseRay {
    bool      valid = false;        // false = the mouse isn't over the game's picture, or there is no camera
    glm::vec3 from{0.0f};
    glm::vec3 direction{0.0f};      // length 1
};

class Engine {
public:
    Engine();
    ~Engine();

    //simply create and engine through main and pass the reference
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // the hub: anything can reach a manager from here, for example Engine::instance().input()
    // only valid while the engine exists, and window and renderer only after init
    static Engine& instance();

    FileManager&  files()    { return m_files; }
    InputManager& input()    { return m_input; }
    SceneFiles&   scenes()   { return m_scenes; }
    World&        world()    { return m_world; }
    Editor&       editor()   { return m_editor; }
    IWindow&      window()   { return *m_window; }
    IRenderer&    renderer() { return *m_renderer; }

    const EngineSettings& settings() const { return m_settings; }

    // changes the window mode or vsync right away, and saves it for the next start
    //   WindowSettings window = engine.settings().window;
    //   window.mode = WindowMode::Borderless;
    //   engine.setWindow(window);
    void setWindow(const WindowSettings& window);

    // what the mouse points at, for example to use with raycast. Works with both kinds of camera
    //   const MouseRay ray = Engine::instance().mouseRay();
    //   if (ray.valid) hit = raycast(*world().live, ray.from, ray.direction);
    MouseRay mouseRay() const;

// ----------------- functions

    void init();   // each function throws its own error

    void run();

    /**
    Stops Engine and consequently shutdowns
    */
    void requestQuit() { m_running = false; }

    bool isRunning() const;

    void frame();

    void shutdown();

private:
// ----------------- variables
    EngineSettings m_settings;

    int m_viewWidth  = 0;
    int m_viewHeight = 0;

    std::uint64_t m_frameNo = 0;
    float m_deltaTime      = 0.0f;
    float m_lastFrame      = 0.0f;
    bool  m_running        = true;
    bool  m_cursorFree     = true;

    FileManager                     m_files;
    std::unique_ptr<IWindow>         m_window;
    std::unique_ptr<IRenderer>      m_renderer;
    InputManager                    m_input;

    IShader* m_shader = nullptr;

    SceneFiles m_scenes{m_files};
    World m_world;
    Editor m_editor;
    GamePanel* m_gamePanel = nullptr;

// ------------- factory creator functions

    std::unique_ptr<IRenderer> createRenderer(const RendererCreateInfo& info);

    std::unique_ptr<IWindow> createWindow(const WindowSettings& settings);

};
