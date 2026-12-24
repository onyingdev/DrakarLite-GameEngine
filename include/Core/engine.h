#pragma once
//engine file, initializes the manager, creates window

// initialize window

#include <iostream>
#include <memory>
#include <string>
#include <cstdint>
#include <stdexcept>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

//rendering and settings
#include "Render/API/IRenderer.h"
#include "Render/API/RenderSettings.h"
#include "Render/GL/OpenGLRenderer.h"
#include "Render/API/IWindow.h"
#include "Render/GL/GLFWWindow.h"
#include "Core/Config/EngineSettings.h"

//input
#include "Core/InputManager.h"

//model loading
#include "Render/API/IModel.h"
#include "Render/Assets/ModelData.h"
#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLmodel.h"

// shaders
#include "Render/API/IShader.h"
#include "Render/GL/GLShader.h"

//world, scenes, items and components
#include "Core/Scene/World.h"
#include "Components/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"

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

    //simply create and engine through main and pass the reference
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    static Engine& instance() { return *s_instance; }

    //to test model loading on engine.h
        //ModelData data = gltf::Load("assets/models/Cube/Cube.gltf");
        //auto model = std::make_unique<GLModel>(data);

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
        m_renderer = createRenderer({ .backend = m_settings.backend, .window = m_window.get(), .render = m_settings.render });

        // the window knows which devices it can read, the engine doesn't need to
        m_input.devices = m_window->createInputDevices();

        //test bindings, remove once they load from input.yaml
        m_input.bind("System",   "Quit", { { "Escape" } });
        m_input.bind("System",   "Play", { { "P" } });
        m_input.bind("Gameplay", "Move", { { "W" }, {  0.0f,  1.0f } });
        m_input.bind("Gameplay", "Move", { { "S" }, {  0.0f, -1.0f } });
        m_input.bind("Gameplay", "Move", { { "A" }, { -1.0f,  0.0f } });
        m_input.bind("Gameplay", "Move", { { "D" }, {  1.0f,  0.0f } });
        m_input.bind("Gameplay", "Grow", { { "MouseWheel" } });

        //TODO: decouple for a custom shader loader interface and models too
        m_shader = std::make_unique<GLShader>("assets/shaders/basic.vs", "assets/shaders/basic.fs");
        ModelData data = gltf::Load("assets/models/911/porsche.gltf");
        model = std::make_unique<GLModel>(data);
        //Services::provide(m_window.get()); afterwards we will build the service locator

        //test scene, remove once scenes load from files: one car scene, placed twice
        auto car = std::make_shared<Scene>();
        car->name = "car";

        auto body = std::make_unique<GameItem>();
        body->name = "body";
        body->addComponent<MeshComponent>()->model = model.get();
        body->addComponent<SpinComponent>();
        car->gameItems.push_back(std::move(body));

        m_world.root = std::make_shared<Scene>();
        m_world.root->name = "root";

        // the camera is an item like any other: move or turn the item to move the view
        auto camera = std::make_unique<GameItem>();
        camera->name = "camera";
        camera->transform.position = glm::vec3(0.0f, 1.0f, 10.0f);
        camera->transform.rotation.x = -5.7f;   // slightly down, towards the middle
        camera->addComponent<CameraComponent>()->main = true;
        m_world.root->gameItems.push_back(std::move(camera));

        auto carA = std::make_unique<GameItem>();
        carA->name = "carA";
        carA->transform.position.x = -2.0f;
        carA->scene = car;
        m_world.root->gameItems.push_back(std::move(carA));

        auto carB = std::make_unique<GameItem>();
        carB->name = "carB";
        carB->transform.position.x = 2.0f;
        carB->scene = car;
        m_world.root->gameItems.push_back(std::move(carB));

        // the same car in a box on the window
        auto carBox = std::make_unique<CanvasItem>();
        carBox->name = "carBox";
        carBox->transform.position = glm::vec2(0.8f, 0.03f);   // top-right corner
        carBox->transform.size = glm::vec2(200.0f);
        carBox->scene = car;
        m_world.root->canvasItems.push_back(std::move(carBox));

        // a canvas item with a 3D component directly on it, no scene needed
        auto meshBox = std::make_unique<CanvasItem>();
        meshBox->name = "meshBox";
        meshBox->transform.position = glm::vec2(0.02f, 0.03f);   // top-left corner
        meshBox->transform.size = glm::vec2(150.0f);
        meshBox->addComponent<MeshComponent>()->model = model.get();
        m_world.root->canvasItems.push_back(std::move(meshBox));

        m_world.play();   // no editor yet, so the game starts right away

        if (!findCamera(m_world.active()).camera)
            std::cerr << "[Engine] the scene has no camera, its 3D items won't be drawn" << std::endl;

        m_lastFrame = static_cast<float>(m_window->time());   // so loading time doesn't count as the first frame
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

        if (m_window->width() != m_viewWidth || m_window->height() != m_viewHeight) {
            m_viewWidth  = m_window->width();
            m_viewHeight = m_window->height();
            m_renderer->onResize(m_viewWidth, m_viewHeight);
        }

        m_input.update(m_window->time());
        if (m_input.pressed("Quit")) requestQuit();

        if (m_input.pressed("Play")) {
            if (m_world.live) m_world.stop();
            else              m_world.play();
            m_input.setGroup("Gameplay", m_world.live != nullptr);
        }

        if (m_world.live) {
            m_world.live->update(m_deltaTime);

            //test player, becomes a Script later. 2 is carB in the test scene
            Transform3D& player = m_world.live->gameItems[2]->transform;
            const glm::vec2 move = m_input.direction("Move");
            player.position.x += move.x * 3.0f * m_deltaTime;
            player.position.z -= move.y * 3.0f * m_deltaTime;   // forward is -Z
            player.scale = glm::clamp(player.scale + m_input.direction("Grow").x * 0.1f, 0.2f, 3.0f);
        }

        m_renderer->beginScene();    // clear to the teal colour
        m_shader->use();

        m_shader->setInt("texture_diffuse", 0);

        // searched every frame, so there is no stored pointer to go bad when play stops
        const FoundCamera eye = findCamera(m_world.active());
        if (eye.camera) {
            const float aspect = (float)m_settings.render.renderWidth / (float)m_settings.render.renderHeight;
            m_shader->setMat4("projection", eye.camera->projection(aspect));
            m_shader->setMat4("view", eye.camera->view(eye.world));

            for (const auto& item : m_world.active().gameItems)
                item->draw(glm::mat4(1.0f), *m_shader);
        }

        m_renderer->finishWindow();  // copy the finished picture onto the window

        // canvas goes last, straight onto the window. A box looks through the camera
        // in its own scene. Without one it gets a default camera, a few steps back and slightly above
        // for now only the 3D content of top-level boxes: 2D items need a 2D shader
        for (const auto& item : m_world.active().canvasItems) {
            const glm::vec2 size = item->transform.size;
            m_renderer->beginCanvasBox(item->transform.position, size);

            FoundCamera boxEye;
            if (item->scene) boxEye = findCamera(*item->scene);

            const CameraComponent defaultCamera;
            if (!boxEye.camera) {
                boxEye.camera = &defaultCamera;
                Transform3D place;
                place.position = glm::vec3(0.0f, 1.0f, 5.0f);
                place.rotation.x = -11.3f;   // down, towards the middle
                boxEye.world = place.matrix();
            }

            m_shader->setMat4("projection", boxEye.camera->projection(size.x / size.y));
            m_shader->setMat4("view", boxEye.camera->view(boxEye.world));

            for (const auto& component : item->components)
                component->draw(glm::mat4(1.0f), *m_shader);

            if (item->scene) {
                for (const auto& child : item->scene->gameItems)
                    child->draw(glm::mat4(1.0f), *m_shader);
            }
        }

        m_window->swapBuffers();     // show it
        m_window->pollEvents();      // answer the OS, handle X and resize
    }

    void shutdown() {
        //clears and resets everthing, shaders, scenes, objects, camera and shutsdown jobs
        //unload scenes from memory, for now simply turn it off
        m_world.live.reset();   // the world goes first: its components point to the model
        m_world.root.reset();
        model.reset(); //model cleanup
        m_shader.reset();
        if (!m_window) return;
    }

private:
// ----------------- variables
    inline static Engine* s_instance = nullptr; //engine instance
    EngineSettings m_settings;

    //window resolution
    int m_viewWidth  = 0;
    int m_viewHeight = 0;

    std::uint64_t m_frameNo = 0;    //used for debugging
    float m_deltaTime      = 0.0f;
    float m_lastFrame      = 0.0f;
    bool  m_running        = true;
    bool  m_cursorCaptured = true;

    //services
    std::unique_ptr<IWindow>         m_window;
    std::unique_ptr<IRenderer>      m_renderer;
    InputManager                    m_input;   // after the window, its devices read from it

    //testing shader and models
    std::unique_ptr<IShader>      m_shader;
    std::unique_ptr<IModel>      model;

    World m_world;   // after the model, so it's also destroyed before it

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