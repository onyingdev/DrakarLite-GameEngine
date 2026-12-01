#pragma once
//engine file, initializes the manager, creates window

// initialize window

#include <iostream>
#include <memory>
#include <string>
#include <cstdint>
#include <stdexcept>

#include "Render/API/IRenderer.h"
#include "Render/GL/OpenGLRenderer.h"
#include "Render/API/IWindow.h"
#include "Render/GL/GLFWWindow.h"
#include "Core/Config/EngineSettings.h"

//the original engine feature different engine modes depending of release or development

enum class PlayState { //for later
    Stopped,   ///< Sim frozen, scene in its on-disk state. Editable.
    Playing,   ///< The game is running. The editor UI can still be accessed.
    Paused     ///< Frozen. No editing allowed.
};

class Engine {
public:
    Engine()  { 
        s_instance = this; 
        //Services::provide(this); 
    }
    ~Engine() { shutdown(); if (s_instance == this) s_instance = nullptr; }

    //this disables copies of engine, based on Game Programming Patterns we dont use singletons
    //simply create and engine through main and pass the reference
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    static Engine& instance() { return *s_instance; }

// ----------------- functions

    //PlayState playState() const { return m_playState; }
    //void play() {}

    //engine initialiser
    void init() { //another change, each function now throws their own error
        //here goes vfs mounting
        //load config core
        //provide services
        std::cout << "[Engine starting]" << std::endl;
        //read engine settings and other debug settings

        //build window
        
        m_window   = createWindow(m_settings.window);
        m_renderer = createRenderer({ .backend = m_settings.backend, .window = m_window.get() });
        //Services::provide(m_window.get()); afterwards we will build the service locator
    }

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
    void run() {
        while (isRunning()) frame();
        shutdown();
    }

    /**
    Stops Engine and consequently shutdowns
    */
    void requestQuit() { m_running = false; }

    bool isRunning() const { return m_running && m_window && !m_window->shouldClose(); }

    void frame() {
        const float now = static_cast<float>(m_window->time());
        m_deltaTime = now - m_lastFrame;
        m_lastFrame = now;

        m_renderer->beginScene();    // clear to the teal colour
        m_window->swapBuffers();     // show it
        m_window->pollEvents();      // answer the OS, handle X and resize
    }

    void shutdown() {
        //clears and resets everthing, shaders, scenes, objects, camera and shutsdown jobs
        //unload scenes from memory, for now simply turn it off
        if (!m_window) return;
    }

private:
// ----------------- variables
    inline static Engine* s_instance = nullptr; //engine instance
    EngineSettings m_settings;

    std::uint64_t m_frameNo = 0;    //used for debugging
    float m_deltaTime      = 0.0f;
    float m_lastFrame      = 0.0f;
    bool  m_running        = true;
    bool  m_cursorCaptured = true;

    //services
    std::unique_ptr<IWindow>         m_window;
    std::unique_ptr<IRenderer>      m_renderer;

// ------------- factory creator functions

    std::unique_ptr<IRenderer> createRenderer(const RendererCreateInfo& info) {
        std::unique_ptr<IRenderer> renderer;
        switch (info.backend) {
            case RenderBackend::OpenGL: renderer = std::make_unique<OpenGLRenderer>(); break;
            default: throw std::runtime_error("[Renderer] unsupported backend");
        }
        renderer->init(info);   // throws with the reason if anything is wrong
        return renderer;
    }

    std::unique_ptr<IWindow> createWindow(const WindowSettings& settings) {
        // only GLFW for now; another platform becomes another case here
        return std::make_unique<GLFWWindow>(settings.width, settings.height, settings.title.c_str());
    }

};