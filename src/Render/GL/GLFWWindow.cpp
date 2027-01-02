#include "Render/GL/GLFWWindow.h"

#include <iostream>
#include <stdexcept>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include "Core/Services/GLFWGamepad.h"
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"

GLFWWindow::GLFWWindow(const WindowSettings& settings) {
    if (!glfwInit())
        throw std::runtime_error("[GLFWWindow] failed to initialize GLFW");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, settings.glMajor);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, settings.glMinor);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RESIZABLE, settings.resize == ResizeMode::Locked ? GLFW_FALSE : GLFW_TRUE);

    m_window = glfwCreateWindow(settings.width, settings.height, settings.title.c_str(), nullptr, nullptr);
    if (!m_window) {
        glfwTerminate(); // the destructor doesn't run when a constructor throws
        throw std::runtime_error("[GLFWWindow] failed to create window");
    }

    glfwMakeContextCurrent(m_window);
    if (settings.resize == ResizeMode::KeepAspect) glfwSetWindowAspectRatio(m_window, settings.width, settings.height);

    // the real size can differ from the request (display scaling), and GLFW never reports the first size
    glfwGetFramebufferSize(m_window, &m_width, &m_height);

    glfwSetWindowUserPointer(m_window, this);
    glfwSetFramebufferSizeCallback(m_window, framebufferSizeCallback);
    glfwSetScrollCallback(m_window, scrollCallback);

    apply(settings);   // it always starts as a normal window
}

GLFWWindow::~GLFWWindow() {
    if (m_window) glfwDestroyWindow(m_window);
    glfwTerminate();
}

void GLFWWindow::pollEvents()        { glfwPollEvents(); }
void GLFWWindow::swapBuffers()       { glfwSwapBuffers(m_window); }
bool GLFWWindow::shouldClose() const { return glfwWindowShouldClose(m_window); }
void GLFWWindow::requestQuit()       { glfwSetWindowShouldClose(m_window, GLFW_TRUE); }
double GLFWWindow::time() const      { return glfwGetTime(); }

void GLFWWindow::apply(const WindowSettings& settings) {
    glfwSwapInterval(settings.vsync ? 1 : 0);
    if (settings.mode == m_mode) return;

    // every change goes through the normal window, so the monitor has the desktop's resolution again
    if (m_mode == WindowMode::Windowed) {
        if (glfwGetWindowAttrib(m_window, GLFW_MAXIMIZED)) glfwRestoreWindow(m_window);
        glfwGetWindowPos(m_window, &m_normalX, &m_normalY);
        glfwGetWindowSize(m_window, &m_normalWidth, &m_normalHeight);
        glfwSetWindowAspectRatio(m_window, GLFW_DONT_CARE, GLFW_DONT_CARE);   // the screen can have another shape
    } else {
        m_hiddenRows = 0;
        glfwSetWindowAttrib(m_window, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowMonitor(m_window, nullptr, m_normalX, m_normalY, m_normalWidth, m_normalHeight, 0);
    }
    m_mode = WindowMode::Windowed;
    if (settings.mode == WindowMode::Windowed) {
        if (settings.resize == ResizeMode::KeepAspect) glfwSetWindowAspectRatio(m_window, settings.width, settings.height);
        return;
    }

    // the monitor under the middle of the window. On Wayland a program can't know where its window is, so it can be the wrong one
    const int middleX = m_normalX + m_normalWidth / 2;
    const int middleY = m_normalY + m_normalHeight / 2;
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    for (int i = 0; i < count; i++) {
        int x, y;
        glfwGetMonitorPos(monitors[i], &x, &y);
        const GLFWvidmode* size = glfwGetVideoMode(monitors[i]);
        if (size && middleX >= x && middleX < x + size->width && middleY >= y && middleY < y + size->height)
            monitor = monitors[i];
    }

    const GLFWvidmode* desktop = monitor ? glfwGetVideoMode(monitor) : nullptr;
    if (!desktop) {
        std::cerr << "[GLFWWindow] no monitor found, staying windowed\n";
        return;
    }
    m_mode = settings.mode;

    if (m_mode == WindowMode::Fullscreen) {
        glfwSetWindowAttrib(m_window, GLFW_AUTO_ICONIFY, GLFW_TRUE);   // gets out of the way when you switch to another program
        glfwSetWindowMonitor(m_window, monitor, 0, 0, settings.width, settings.height, GLFW_DONT_CARE);
        return;
    }

#ifdef _WIN32
    // a normal window without a title bar. One row taller than the screen: with exactly the same size Windows
    // treats it as real fullscreen, and the screen can go black for a moment when you switch to another program
    // the extra row is above the screen, and height() leaves it out
    int x, y;
    glfwGetMonitorPos(monitor, &x, &y);
    m_hiddenRows = 1;
    glfwSetWindowAttrib(m_window, GLFW_DECORATED, GLFW_FALSE);
    glfwSetWindowMonitor(m_window, nullptr, x, y - 1, desktop->width, desktop->height + 1, 0);
#else
    // Linux may not let a program place its own window. Fullscreen at the desktop's resolution is the same there
    glfwSetWindowAttrib(m_window, GLFW_AUTO_ICONIFY, GLFW_FALSE);
    glfwSetWindowMonitor(m_window, monitor, 0, 0, desktop->width, desktop->height, desktop->refreshRate);
#endif
}

void GLFWWindow::lockCursor(bool lock) {
    if (lock == m_cursorLocked) return;
    m_cursorLocked = lock;
    glfwSetInputMode(m_window, GLFW_CURSOR, lock ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

    // the mouse's own movement, without the speed-up the desktop adds. Only works while locked
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(m_window, GLFW_RAW_MOUSE_MOTION, lock ? GLFW_TRUE : GLFW_FALSE);

    // the position can jump here, and that must not count as movement
    if (m_mouse) glfwGetCursorPos(m_window, &m_mouse->lastX, &m_mouse->lastY);
}

std::vector<std::unique_ptr<IInputDevice>> GLFWWindow::createInputDevices() {
    auto mouse = std::make_unique<GLFWMouse>(m_window);
    m_mouse = mouse.get();

    std::vector<std::unique_ptr<IInputDevice>> devices;
    devices.push_back(std::make_unique<GLFWKeyboard>(m_window));
    devices.push_back(std::make_unique<GLFWGamepad>(m_window));
    devices.push_back(std::move(mouse));
    return devices;
}

// true = ImGui adds its own callbacks. It passes everything on to ours, so the wheel still works
void GLFWWindow::initUI()     { ImGui_ImplGlfw_InitForOpenGL(m_window, true); }
void GLFWWindow::beginUI()    { ImGui_ImplGlfw_NewFrame(); }
void GLFWWindow::shutdownUI() { ImGui_ImplGlfw_Shutdown(); }

void GLFWWindow::drawDetachedUI() {
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
    glfwMakeContextCurrent(m_window);   // the detached windows took it
}

GLLoaderFn GLFWWindow::glLoader() const {
    return (GLLoaderFn)glfwGetProcAddress;
}

void GLFWWindow::framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    GLFWWindow* self = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(window));
    if (!self) return;
    self->m_width  = width;
    self->m_height = height;
}

void GLFWWindow::scrollCallback(GLFWwindow* window, double, double y) {
    GLFWWindow* self = static_cast<GLFWWindow*>(glfwGetWindowUserPointer(window));
    if (self && self->m_mouse) self->m_mouse->wheel += (float)y;
}
