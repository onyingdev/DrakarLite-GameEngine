#include "Core/engine.h"

#include <iostream>
#include <stdexcept>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>

//rendering and settings
#include "Render/API/IRenderer.h"
#include "Render/API/RenderSettings.h"
#include "Render/GL/OpenGLRenderer.h"
#include "Render/API/IWindow.h"
#include "Render/GL/GLFWWindow.h"

//model loading
#include "Render/API/IModel.h"
#include "Render/Assets/ModelData.h"
#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLmodel.h"

// shaders
#include "Render/API/IShader.h"
#include "Render/GL/GLShader.h"

//components
#include "Components/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"

//editor
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneTreePanel.h"
#include "Editor/Panels/StatsPanel.h"

//scripts
#include "Core/Assets/Scripts/PlayControls.h"
#include "Core/Assets/Scripts/ViewportCamera.h"
#include "scripts/FollowScript.h"     // game scripts, only for the test scene
#include "scripts/PlayerScript.h"

// kept here and not in the header, so there is only ever one
static Engine* s_instance = nullptr;

Engine::Engine() { s_instance = this; }
Engine::~Engine() { shutdown(); if (s_instance == this) s_instance = nullptr; }

Engine& Engine::instance() { return *s_instance; }

void Engine::init() {
    std::cout << "[Engine starting]" << std::endl;

    // before anything loads a file. Later mods are added after it, so theirs win
    m_files.addSource("assets", "assets", true);
    m_files.scan();

    //load config core
    //read engine settings and other debug settings

    //build window
    
    m_window   = createWindow(m_settings.window);
    m_renderer = createRenderer({ .backend = m_settings.backend, .window = m_window.get(), .render = m_settings.render });

    // the window knows which devices it can read, the engine doesn't need to
    m_input.devices = m_window->createInputDevices();

    // editor: ImGui needs both the window and the renderer
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;
    m_window->initUI();
    m_renderer->initUI();
    m_editor.addPanel<StatsPanel>();
    m_editor.addPanel<SceneTreePanel>();
    m_editor.addPanel<InspectorPanel>();

    //test bindings, remove once they load from input.yaml
    m_input.alwaysOn = { "System", "Viewport" };   // the other groups answer only while open and on top
    m_input.bind("System",   "Quit", { { "Escape" } });
    m_input.bind("System",   "Play", { { "P" } });
    m_input.bind("System",   "Pause", { { "O" } });

    // same keys as Gameplay, but only ViewportCamera asks for these, and it only runs while stopped
    m_input.bind("Viewport", "Look", { { "MouseRight", "MouseX" }, { 1.0f, 0.0f } });   // drag
    m_input.bind("Viewport", "Look", { { "MouseRight", "MouseY" }, { 0.0f, 1.0f } });
    m_input.bind("Viewport", "Fly",  { { "W" }, {  0.0f,  1.0f } });
    m_input.bind("Viewport", "Fly",  { { "S" }, {  0.0f, -1.0f } });
    m_input.bind("Viewport", "Fly",  { { "A" }, { -1.0f,  0.0f } });
    m_input.bind("Viewport", "Fly",  { { "D" }, {  1.0f,  0.0f } });
    m_input.bind("Viewport", "FlyFast", { { "LeftShift" } });

    m_input.bind("Gameplay", "Move", { { "W" }, {  0.0f,  1.0f } });
    m_input.bind("Gameplay", "Move", { { "S" }, {  0.0f, -1.0f } });
    m_input.bind("Gameplay", "Move", { { "A" }, { -1.0f,  0.0f } });
    m_input.bind("Gameplay", "Move", { { "D" }, {  1.0f,  0.0f } });
    m_input.bind("Gameplay", "Sprint", { { "LeftShift" } });
    m_input.bind("Gameplay", "Jump",   { { "Space" } });
    m_input.bind("Gameplay", "Grow",   { { "MouseWheel" } });
    m_input.bind("Gameplay", "Reset",  { { "LeftCtrl", "R" } });

    //TODO: decouple for a custom shader loader interface and models too
    m_shader = std::make_unique<GLShader>(m_files, "assets/shaders/basic.vs", "assets/shaders/basic.fs");
    ModelData data = gltf::Load(m_files, "assets/models/911/porsche.gltf");
    model = std::make_unique<GLModel>(data);

    //test scene, remove once scenes load from files: one car scene, placed twice
    auto car = std::make_shared<Scene>();
    car->name = "car";

    auto body = std::make_unique<GameObject>();
    body->name = "body";
    body->addComponent<MeshComponent>()->model = model.get();
    body->addComponent<SpinComponent>();
    car->gameObjects.push_back(std::move(body));

    m_world.root = std::make_shared<Scene>();
    m_world.root->name = "root";

    // the camera is an object like any other: move or turn the object to move the view
    auto camera = std::make_unique<GameObject>();
    camera->name = "camera";
    camera->transform.position = glm::vec3(0.0f, 1.0f, 10.0f);
    camera->transform.rotation.x = -5.7f;   // slightly down, towards the middle
    camera->addComponent<CameraComponent>()->main = true;
    m_world.root->gameObjects.push_back(std::move(camera));

    auto carA = std::make_unique<GameObject>();
    carA->name = "carA";
    carA->transform.position.x = -2.0f;
    carA->scene = car;
    carA->addComponent<FollowScript>()->target = "carB";
    m_world.root->gameObjects.push_back(std::move(carA));

    auto carB = std::make_unique<GameObject>();
    carB->name = "carB";
    carB->transform.position.x = 2.0f;
    carB->scene = car;
    carB->addComponent<PlayerScript>();
    m_world.root->gameObjects.push_back(std::move(carB));

    // the same car in a box on the window
    auto carBox = std::make_unique<CanvasObject>();
    carBox->name = "carBox";
    carBox->transform.position = glm::vec2(0.8f, 0.03f);   // top-right corner
    carBox->transform.size = glm::vec2(200.0f);
    carBox->scene = car;
    m_world.root->canvasObjects.push_back(std::move(carBox));

    // a canvas object with a 3D component directly on it, no scene needed
    auto meshBox = std::make_unique<CanvasObject>();
    meshBox->name = "meshBox";
    meshBox->transform.position = glm::vec2(0.02f, 0.03f);   // top-left corner
    meshBox->transform.size = glm::vec2(150.0f);
    meshBox->addComponent<MeshComponent>()->model = model.get();
    m_world.root->canvasObjects.push_back(std::move(meshBox));

    // the engine scripts sit on objects too, in their own scene
    auto playControls = std::make_unique<GameObject>();
    playControls->name = "playControls";
    playControls->addComponent<PlayControls>();

    // the editor's camera, used while stopped. Starts at the same place as the game's
    auto viewport = std::make_unique<GameObject>();
    viewport->name = "viewport";
    viewport->transform.position = glm::vec3(0.0f, 1.0f, 10.0f);
    viewport->transform.rotation.x = -5.7f;
    viewport->addComponent<CameraComponent>();
    viewport->addComponent<ViewportCamera>();

    m_world.tools = std::make_shared<Scene>();
    m_world.tools->name = "tools";
    m_world.tools->gameObjects.push_back(std::move(playControls));
    m_world.tools->gameObjects.push_back(std::move(viewport));
    m_world.tools->start();

    m_world.play();   // no editor yet, so the game starts right away

    if (!findCamera(m_world.active()).camera)
        std::cerr << "[Engine] the scene has no camera, its 3D objects won't be drawn" << std::endl;

    m_lastFrame = static_cast<float>(m_window->time());   // so loading time doesn't count as the first frame
}

void Engine::run() {
    while (isRunning()) frame();
    shutdown();
}

bool Engine::isRunning() const { return m_running && m_window && !m_window->shouldClose(); }

void Engine::frame() {
    const float now = static_cast<float>(m_window->time());
    m_deltaTime = now - m_lastFrame;
    m_lastFrame = now;

    if (m_window->width() != m_viewWidth || m_window->height() != m_viewHeight) {
        m_viewWidth  = m_window->width();
        m_viewHeight = m_window->height();
        m_renderer->onResize(m_viewWidth, m_viewHeight);
    }

    // the bottom layer follows the game. Menus open their own on top
    if (m_world.live) m_input.open("Gameplay");
    else              m_input.close("Gameplay");

    m_input.update(m_window->time());
    if (m_input.pressed("Quit")) requestQuit();

    m_world.update(m_deltaTime);

    m_renderer->beginScene();    // clear to the teal colour
    m_shader->use();

    m_shader->setInt("texture_diffuse", 0);

    // searched every frame, so there is no stored pointer to go bad when play stops
    // playing: the game's camera. Stopped: the editor's
    const FoundCamera eye = findCamera(m_world.live ? *m_world.live : *m_world.tools);
    if (eye.camera) {
        const float aspect = (float)m_settings.render.renderWidth / (float)m_settings.render.renderHeight;
        m_shader->setMat4("projection", eye.camera->projection(aspect));
        m_shader->setMat4("view", eye.camera->view(eye.world));

        for (const auto& object : m_world.active().gameObjects)
            object->draw(glm::mat4(1.0f), *m_shader);
    }

    m_renderer->finishWindow();  // copy the finished picture onto the window

    // canvas goes last, straight onto the window. A box looks through the camera
    // in its own scene. Without one it gets a default camera, a few steps back and slightly above
    // for now only the 3D content of top-level boxes: 2D objects need a 2D shader
    for (const auto& object : m_world.active().canvasObjects) {
        const glm::vec2 size = object->transform.size;
        m_renderer->beginCanvasBox(object->transform.position, size);

        FoundCamera boxEye;
        if (object->scene) boxEye = findCamera(*object->scene);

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

        for (const auto& component : object->components)
            component->draw(glm::mat4(1.0f), *m_shader);

        if (object->scene) {
            for (const auto& child : object->scene->gameObjects)
                child->draw(glm::mat4(1.0f), *m_shader);
        }
    }

    // the editor goes over everything
    m_renderer->beginUI();
    m_window->beginUI();
    ImGui::NewFrame();
    m_editor.draw();
    ImGui::Render();
    m_renderer->drawUI();
    m_window->drawDetachedUI();

    m_window->swapBuffers();     // show it
    m_window->pollEvents();      // answer the OS, handle X and resize
}

void Engine::shutdown() {
    //clears and resets everthing, shaders, scenes, objects, camera and shutsdown jobs
    //unload scenes from memory, for now simply turn it off
    m_world.live.reset();   // the world goes first: its components point to the model
    m_world.root.reset();
    m_world.tools.reset();
    model.reset(); //model cleanup
    m_shader.reset();
    if (!m_window) return;

    // shutdown runs twice, from run and from the destructor
    if (ImGui::GetCurrentContext()) {
        m_renderer->shutdownUI();
        m_window->shutdownUI();
        ImGui::DestroyContext();
    }
}

std::unique_ptr<IRenderer> Engine::createRenderer(const RendererCreateInfo& info) {
    std::unique_ptr<IRenderer> renderer;
    switch (info.backend) {
        case RenderBackend::OpenGL: renderer = std::make_unique<OpenGLRenderer>(); break;
        default: throw std::runtime_error("[Renderer] unsupported backend");
    }
    renderer->init(info);   // throws with the reason if anything is wrong
    return renderer;
}

std::unique_ptr<IWindow> Engine::createWindow(const WindowSettings& settings) {
    // only GLFW for now; another platform becomes another case here
    return std::make_unique<GLFWWindow>(settings.width, settings.height, settings.title.c_str());
}
