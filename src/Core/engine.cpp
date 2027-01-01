#include "Core/engine.h"

#include <algorithm>
#include <cmath>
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

// shaders
#include "Render/API/IShader.h"
#include "Render/GL/GLShader.h"

//components
#include "Components/CameraComponent.h"

//editor
#include "Editor/Panels/GamePanel.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneTreePanel.h"
#include "Editor/Panels/StatsPanel.h"

// kept here and not in the header, so there is only ever one
static Engine* s_instance = nullptr;

Engine::Engine() { s_instance = this; }
Engine::~Engine() { shutdown(); if (s_instance == this) s_instance = nullptr; }

Engine& Engine::instance() { return *s_instance; }

void Engine::init() {
    std::cout << "[Engine starting]" << std::endl;

    // before anything loads a file. Later mods are added after it, so theirs win
    m_files.addSource("assets", "assets", true);
    m_files.addSource("config", "app/Config", true);
    m_files.addSource("render", "app/Render", true);
    m_files.scan();

    // the first start has no settings files yet, so it makes them with the defaults
    if (m_files.exists("config/settings.yaml")) m_settings.load(m_files, "config/settings.yaml");
    else                                        m_settings.save(m_files, "config/settings.yaml");
    if (m_files.exists("render/render.yaml")) m_settings.loadRender(m_files, "render/render.yaml");
    else                                      m_settings.saveRender(m_files, "render/render.yaml");

    //build window
    
    m_window   = createWindow(m_settings.window);
    m_renderer = createRenderer({ .backend = m_settings.backend, .window = m_window.get(), .render = m_settings.render });

    // the window knows which devices it can read, the engine doesn't need to
    m_input.devices = m_window->createInputDevices();

    // editor: ImGui needs both the window and the renderer
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;
    ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;   // dragging on the game's picture must not move its panel
    m_window->initUI();
    m_renderer->initUI();
    m_gamePanel = m_editor.addPanel<GamePanel>();
    m_editor.addPanel<StatsPanel>();
    m_editor.addPanel<SceneTreePanel>();
    m_editor.addPanel<InspectorPanel>();

    // keys. A file that can't be read only prints a message: the engine still runs, without those keys
    m_input.load(m_files, "config/engine_input.yaml");
    m_input.load(m_files, "config/input.yaml");

    //TODO: decouple for a custom shader loader interface
    m_shader = std::make_unique<GLShader>(m_files, "assets/shaders/basic.vs", "assets/shaders/basic.fs");

    m_scenes.textureFilter = m_settings.render.textureFilter;   // before the first model is loaded
    m_scenes.faceCulling   = m_settings.render.faceCulling;
    m_world.root = m_scenes.loadScene(m_settings.scene);
    auto tools   = m_scenes.loadScene("assets/scenes/tools.scn");
    if (!m_world.root) throw std::runtime_error("[Engine] can't start with " + m_settings.scene + ", see the messages above. Another one can be set in app/Config/settings.yaml");
    if (!tools)        throw std::runtime_error("[Engine] tools.scn must load, see the messages above");

    m_world.tools = tools->makeLive();   // engine scripts always run, so they need their own copy right away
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

    // on top of Gameplay, so the player stops listening. Here, so it works for the key and the toolbar
    if (m_world.paused) m_input.open("Pause");
    else                m_input.close("Pause");

    m_input.update(m_window->time());
    if (m_input.pressed("Quit")) requestQuit();
    if (m_input.pressed("ToggleFullscreen")) {
        WindowSettings window = m_settings.window;
        window.mode = window.mode == WindowMode::Windowed ? WindowMode::Borderless : WindowMode::Windowed;
        setWindow(window);
    }

    m_world.update(m_deltaTime);

    // playing locks the mouse in the game. FreeCursor gives it back, a click on the picture locks it again
    // clicks on a panel don't count, the mouse device already leaves those out
    if (m_input.pressed("FreeCursor")) m_cursorFree = true;
    if (m_input.pressed("LockCursor")) m_cursorFree = false;
    if (!m_world.live || m_world.paused) m_cursorFree = false;   // so play and resume lock it

    const bool lockCursor = m_world.live && !m_world.paused && m_world.lockCursor && !m_cursorFree;
    m_window->lockCursor(lockCursor);

    // the hidden mouse still moves, the panels must not react to it
    if (lockCursor) ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouse;
    else            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse;

    m_renderer->beginScene();    // clear to the background color
    m_shader->use();

    m_shader->setInt("texture_diffuse", 0);
    m_shader->setVec3("toLight", m_settings.render.sunDirection);
    m_shader->setFloat("ambient", m_settings.render.ambient);
    m_shader->setFloat("gamma", m_settings.render.gamma);

    // searched every frame, so there is no stored pointer to go bad when play stops
    // playing: the game's camera. Stopped: the editor's
    const FoundCamera eye = findCamera(m_world.live ? *m_world.live : *m_world.tools);
    if (eye.camera) {
        const float aspect = (float)m_settings.render.renderWidth / (float)m_settings.render.renderHeight;
        m_shader->setMat4("projection", eye.camera->projection(aspect));
        m_shader->setMat4("view", eye.camera->view(eye.world));

        for (const auto& object : m_world.active().gameObjects)
            object->draw(glm::mat4(1.0f), *m_shader);
        for (const auto& object : m_world.active().entityObjects)
            object->draw(glm::mat4(1.0f), *m_shader);
    }

    // canvas goes last, on top of the scene. A box looks through the camera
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
            for (const auto& child : object->scene->entityObjects)
                child->draw(glm::mat4(1.0f), *m_shader);
        }
    }

    m_renderer->finishWindow(!m_gamePanel->open);

    // the editor goes over everything
    m_renderer->beginUI();
    m_window->beginUI();
    ImGui::NewFrame();
    m_gamePanel->hovered = false;   // it says so itself when it is. Behind another tab it isn't drawn at all
    m_editor.draw();
    ImGui::Render();
    m_renderer->drawUI();
    m_window->drawDetachedUI();

    m_window->swapBuffers();     // show it
    m_window->pollEvents();      // answer the OS, handle X and resize
}

MouseRay Engine::mouseRay() const {
    MouseRay ray;
    if (!m_gamePanel) return ray;   // before init
    const FoundCamera eye = findCamera(m_world.live ? *m_world.live : *m_world.tools);   // the one we look through, like in frame
    if (!eye.camera) return ray;

    const float width  = (float)m_settings.render.renderWidth;
    const float height = (float)m_settings.render.renderHeight;

    // where on the picture, -1..1 from left to right and from bottom to top
    glm::vec2 mouse = m_gamePanel->mouse;
    if (m_gamePanel->open) {
        if (!m_gamePanel->hovered) return ray;
    } else {
        // the picture is straight on the window, in the middle and not stretched. The same maths as finishWindow
        const ImGuiViewport* window = ImGui::GetMainViewport();
        const ImVec2 pointer = ImGui::GetMousePos();
        const float scale = std::min(window->Size.x / width, window->Size.y / height);
        if (scale <= 0.0f) return ray;   // minimized
        mouse.x = (pointer.x - window->Pos.x - window->Size.x * 0.5f) / (width * scale * 0.5f);
        mouse.y = (window->Pos.y + window->Size.y * 0.5f - pointer.y) / (height * scale * 0.5f);
        if (std::abs(mouse.x) > 1.0f || std::abs(mouse.y) > 1.0f) return ray;   // on the black bars
    }

    // the camera turns the world into the picture, the inverse goes back. Once for the closest point and once for the farthest
    const glm::mat4 back = glm::inverse(eye.camera->projection(width / height) * eye.camera->view(eye.world));
    const glm::vec4 closest  = back * glm::vec4(mouse, -1.0f, 1.0f);
    const glm::vec4 farthest = back * glm::vec4(mouse, 1.0f, 1.0f);
    ray.from      = glm::vec3(closest) / closest.w;
    ray.direction = glm::normalize(glm::vec3(farthest) / farthest.w - ray.from);
    ray.valid     = true;
    return ray;
}

void Engine::setWindow(const WindowSettings& window) {
    if (!m_window) return;   // Testing uses the editor without init, so there is no window here
    m_settings.window = window;
    m_window->apply(window);
    m_settings.save(m_files, "config/settings.yaml");
}

void Engine::shutdown() {
    //clears and resets everthing, shaders, scenes, objects, camera and shutsdown jobs
    //unload scenes from memory, for now simply turn it off
    m_world.live.reset();   // the world goes first: its components point to the models
    m_world.root.reset();
    m_world.next.reset();
    m_world.tools.reset();
    m_scenes.scenes.clear();
    m_scenes.objects.clear();
    m_scenes.models.clear(); // while the window still exists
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
    return std::make_unique<GLFWWindow>(settings);
}
