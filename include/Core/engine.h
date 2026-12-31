#pragma once
//engine file, initializes the manager, creates window
//Changes: about service locator, that class is no longer on v2, its a redundant layer,
//engine already provides all services and managers, now instead of calling service locator, call engine 

// initialize window

#include <cstdint>
#include <memory>
#include "Core/Config/EngineSettings.h"
#include "Core/FileManager.h"
#include "Core/InputManager.h"
#include "Core/Scene/SceneFiles.h"
#include "Core/Scene/World.h"
#include "Editor/Editor.h"

// only named here, engine.cpp includes them. So a script can include this file without OpenGL or GLFW
class IRenderer;
class IShader;
struct GamePanel;

//the original engine feature different engine modes depending of release or development

enum class PlayState { //for later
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

    //PlayState playState() const { return m_playState; }
    //void play() {}

    //engine initialiser
    void init();   // each function throws its own error

    //create renderer
    //register manager modules, we have to take another look at how the modules and plugins are added
    //runtime gameobject modules, again we have to take another look
    //window icon
    //mest import options
    //texture options
    //cursor capture

    /**
    Engine run command.
    */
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

    //window resolution
    int m_viewWidth  = 0;
    int m_viewHeight = 0;

    std::uint64_t m_frameNo = 0;    //used for debugging
    float m_deltaTime      = 0.0f;
    float m_lastFrame      = 0.0f;
    bool  m_running        = true;
    bool  m_cursorFree     = true;    // the user took the mouse back while playing. True at first: the game starts by itself, a click on it locks the mouse

    //managers
    FileManager                     m_files;   // first, the others load their files through it
    std::unique_ptr<IWindow>         m_window;
    std::unique_ptr<IRenderer>      m_renderer;
    InputManager                    m_input;   // after the window, its devices read from it

    //testing shader
    std::unique_ptr<IShader>      m_shader;

    SceneFiles m_scenes{m_files};   // loaded objects, scenes and models
    World m_world;                  // after the scenes: its components point to their models
    Editor m_editor;
    GamePanel* m_gamePanel = nullptr;   // the editor owns it. Closed, the picture goes straight on the window

// ------------- factory creator functions

    std::unique_ptr<IRenderer> createRenderer(const RendererCreateInfo& info);

    std::unique_ptr<IWindow> createWindow(const WindowSettings& settings);

};
