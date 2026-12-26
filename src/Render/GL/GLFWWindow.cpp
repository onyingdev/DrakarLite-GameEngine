#include "Render/GL/GLFWWindow.h"

#include <stdexcept>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"

GLFWWindow::GLFWWindow(int width, int height, const char* title) {
    if (!glfwInit())
        throw std::runtime_error("[GLFWWindow] failed to initialize GLFW");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4); // TODO: take these from WindowSettings
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    m_window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!m_window) {
        glfwTerminate(); // the destructor doesn't run when a constructor throws
        throw std::runtime_error("[GLFWWindow] failed to create window");
    }

    glfwMakeContextCurrent(m_window);

    // the real size can differ from the request (display scaling), and GLFW never reports the first size
    glfwGetFramebufferSize(m_window, &m_width, &m_height);

    glfwSetWindowUserPointer(m_window, this);
    glfwSetFramebufferSizeCallback(m_window, framebufferSizeCallback);
    glfwSetScrollCallback(m_window, scrollCallback);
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

std::vector<std::unique_ptr<IInputDevice>> GLFWWindow::createInputDevices() {
    auto mouse = std::make_unique<GLFWMouse>(m_window);
    m_mouse = mouse.get();

    std::vector<std::unique_ptr<IInputDevice>> devices;
    devices.push_back(std::make_unique<GLFWKeyboard>(m_window));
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
