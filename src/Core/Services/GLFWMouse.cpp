#include "Core/Services/GLFWMouse.h"

#include <GLFW/glfw3.h>
#include <imgui.h>

GLFWMouse::GLFWMouse(GLFWwindow* w) : window(w) {
    glfwSetInputMode(window, GLFW_STICKY_MOUSE_BUTTONS, GLFW_TRUE);
    glfwGetCursorPos(window, &lastX, &lastY);   // so the first frame isn't a big jump
}

void GLFWMouse::update() {
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    values["MouseX"] = (float)(x - lastX);
    values["MouseY"] = (float)(lastY - y);   // GLFW counts y downwards
    lastX = x;
    lastY = y;

    values["MouseWheel"] = wheel;
    wheel = 0.0f;

    values["MouseLeft"]  = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT)  == GLFW_PRESS ? 1.0f : 0.0f;
    values["MouseRight"] = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS ? 1.0f : 0.0f;
    values["MouseMiddle"] = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS ? 1.0f : 0.0f;
}

float GLFWMouse::value(const std::string& control) const {
    auto found = values.find(control);
    return found != values.end() ? found->second : 0.0f;
}

bool GLFWMouse::has(const std::string& control) const {
    return values.count(control) > 0;
}

bool GLFWMouse::isDistance(const std::string& control) const {
    return control == "MouseX" || control == "MouseY" || control == "MouseWheel";
}

// a click on a panel must not reach the game. No ImGui running = no editor, so always connected
bool GLFWMouse::connected() const {
    return !ImGui::GetCurrentContext() || !ImGui::GetIO().WantCaptureMouse;
}
