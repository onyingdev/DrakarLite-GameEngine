#include "Core/engine.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>

#include "Render/API/IRenderer.h"
#include "Render/API/RenderSettings.h"
#include "Render/GL/OpenGLRenderer.h"
#include "Render/API/IWindow.h"
#include "Render/GL/GLFWWindow.h"

#include "Render/API/IShader.h"

#include "Components/CameraComponent.h"

#include "Editor/Panels/GamePanel.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneTreePanel.h"
#include "Editor/Panels/StatsPanel.h"

static Engine* s_instance = nullptr;

Engine::Engine() { s_instance = this; }
Engine::~Engine() { shutdown(); if (s_instance == this) s_instance = nullptr; }

Engine& Engine::instance() { return *s_instance; }

void Engine::init() {
    std::cout << "[Engine starting]" << std::endl;

    m_files.addSource("assets", "assets", true);
    m_files.addSource("config", "app/Config", true);
    m_files.addSource("render", "app/Render", true);
    m_files.scan();

    if (m_files.exists("config/settings.yaml")) m_settings.load(m_files, "config/settings.yaml");
    else                                        m_settings.save(m_files, "config/settings.yaml");
    if (m_files.exists("render/render.yaml")) m_settings.loadRender(m_files, "render/render.yaml");
    else                                      m_settings.saveRender(m_files, "render/render.yaml");

    m_window   = createWindow(m_settings.window);

    RendererCreateInfo info;
    info.backend = m_settings.backend;
    info.window  = m_window.get();
    info.render  = m_settings.render;
    m_renderer = createRenderer(info);

    m_input.devices = m_window->createInputDevices();

    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;
    ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
    m_window->initUI();
    m_renderer->initUI();
    m_gamePanel = m_editor.addPanel<GamePanel>();
    m_editor.addPanel<StatsPanel>();
    m_editor.addPanel<SceneTreePanel>();
    m_editor.addPanel<InspectorPanel>();

    m_input.load(m_files, "config/engine_input.yaml");
    m_input.load(m_files, "config/input.yaml");

    m_scenes.materials.loadShaders("render/shaders.yaml");
    m_shader = m_scenes.materials.program(Material{});
    if (!m_shader) throw std::runtime_error("[Engine] the \"lit\" shader must work, see the messages above");

    m_scenes.textureFilter = m_settings.render.textureFilter;
    m_scenes.faceCulling   = m_settings.render.faceCulling;
    m_scenes.materials.textureFilter = m_settings.render.textureFilter;
    m_world.root = m_scenes.loadScene(m_settings.scene);
    auto tools   = m_scenes.loadScene("assets/scenes/tools.scn");
    if (!m_world.root) throw std::runtime_error("[Engine] can't start with " + m_settings.scene + ", see the messages above. Another one can be set in app/Config/settings.yaml");
    if (!tools)        throw std::runtime_error("[Engine] tools.scn must load, see the messages above");

    m_world.tools = tools->makeLive();
    m_world.tools->start();

    if (!findCamera(m_world.active()).camera)
        std::cerr << "[Engine] the scene has no camera, its 3D objects won't be drawn while playing" << std::endl;

    m_lastFrame = static_cast<float>(m_window->time());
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

    if (m_world.live) m_input.open("Gameplay");
    else              m_input.close("Gameplay");

    if (m_world.paused) m_input.open("Pause");
    else                m_input.close("Pause");

    m_input.update(m_window->time());
    if (m_input.pressed("ToggleFullscreen")) {
        WindowSettings window = m_settings.window;
        window.mode = window.mode == WindowMode::Windowed ? WindowMode::Borderless : WindowMode::Windowed;
        setWindow(window);
    }

    m_world.update(m_deltaTime);

    if (m_input.pressed("FreeCursor")) m_cursorFree = true;
    if (m_input.pressed("LockCursor")) m_cursorFree = false;
    if (!m_world.live || m_world.paused) m_cursorFree = false;

    const bool lockCursor = m_world.live && !m_world.paused && m_world.lockCursor && !m_cursorFree;
    m_window->lockCursor(lockCursor);

    if (lockCursor) ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouse;
    else            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse;

    m_renderer->beginScene();
    m_shader->use();

    FrameValues look;
    look.time    = now;
    look.toLight = m_settings.render.sunDirection;
    look.ambient = m_settings.render.ambient;
    look.gamma   = m_settings.render.gamma;

    const FoundCamera eye = findCamera(m_world.live ? *m_world.live : *m_world.tools);
    if (eye.camera) {
        const float aspect = (float)m_settings.render.renderWidth / (float)m_settings.render.renderHeight;
        look.projection     = eye.camera->projection(aspect);
        look.view           = eye.camera->view(eye.world);
        look.cameraPosition = glm::vec3(eye.world[3]);
        m_scenes.materials.setFrame(look);

        for (const auto& object : m_world.active().gameObjects)
            object->draw(glm::mat4(1.0f), *m_shader);
        for (const auto& object : m_world.active().entityObjects)
            object->draw(glm::mat4(1.0f), *m_shader);
    }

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
            place.rotation.x = -11.3f;
            boxEye.world = place.matrix();
        }

        look.projection     = boxEye.camera->projection(size.x / size.y);
        look.view           = boxEye.camera->view(boxEye.world);
        look.cameraPosition = glm::vec3(boxEye.world[3]);
        m_scenes.materials.setFrame(look);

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

    m_renderer->beginUI();
    m_window->beginUI();
    ImGui::NewFrame();
    m_gamePanel->hovered = false;
    m_editor.draw();
    ImGui::Render();
    m_renderer->drawUI();
    m_window->drawDetachedUI();

    m_window->swapBuffers();
    m_window->pollEvents();
}

MouseRay Engine::mouseRay() const {
    MouseRay ray;
    if (!m_gamePanel) return ray;
    const FoundCamera eye = findCamera(m_world.live ? *m_world.live : *m_world.tools);
    if (!eye.camera) return ray;

    const float width  = (float)m_settings.render.renderWidth;
    const float height = (float)m_settings.render.renderHeight;

    glm::vec2 mouse = m_gamePanel->mouse;
    if (m_gamePanel->open) {
        if (!m_gamePanel->hovered) return ray;
    } else {
        const ImGuiViewport* window = ImGui::GetMainViewport();
        const ImVec2 pointer = ImGui::GetMousePos();
        const float scale = std::min(window->Size.x / width, window->Size.y / height);
        if (scale <= 0.0f) return ray;
        mouse.x = (pointer.x - window->Pos.x - window->Size.x * 0.5f) / (width * scale * 0.5f);
        mouse.y = (window->Pos.y + window->Size.y * 0.5f - pointer.y) / (height * scale * 0.5f);
        if (std::abs(mouse.x) > 1.0f || std::abs(mouse.y) > 1.0f) return ray;
    }

    const glm::mat4 back = glm::inverse(eye.camera->projection(width / height) * eye.camera->view(eye.world));
    const glm::vec4 closest  = back * glm::vec4(mouse, -1.0f, 1.0f);
    const glm::vec4 farthest = back * glm::vec4(mouse, 1.0f, 1.0f);
    ray.from      = glm::vec3(closest) / closest.w;
    ray.direction = glm::normalize(glm::vec3(farthest) / farthest.w - ray.from);
    ray.valid     = true;
    return ray;
}

void Engine::setWindow(const WindowSettings& window) {
    if (!m_window) return;
    m_settings.window = window;
    m_window->apply(window);
    m_settings.save(m_files, "config/settings.yaml");
}

void Engine::shutdown() {
    m_world.live.reset();
    m_world.root.reset();
    m_world.next.reset();
    m_world.tools.reset();
    m_scenes.scenes.clear();
    m_scenes.objects.clear();
    m_scenes.models.clear();
    m_scenes.materials.clear();
    m_shader = nullptr;
    if (!m_window) return;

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
    renderer->init(info);
    return renderer;
}

std::unique_ptr<IWindow> Engine::createWindow(const WindowSettings& settings) {
    return std::make_unique<GLFWWindow>(settings);
}
