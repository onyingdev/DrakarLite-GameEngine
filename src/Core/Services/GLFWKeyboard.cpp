#include "Core/Services/GLFWKeyboard.h"

#include <GLFW/glfw3.h>
#include <imgui.h>

// our name -> the GLFW key
static const std::unordered_map<std::string, int> keys = {
    { "W", GLFW_KEY_W }, { "A", GLFW_KEY_A }, { "S", GLFW_KEY_S }, { "D", GLFW_KEY_D },
    { "O", GLFW_KEY_O }, { "P", GLFW_KEY_P }, { "R", GLFW_KEY_R },
    { "Space", GLFW_KEY_SPACE }, { "Escape", GLFW_KEY_ESCAPE }, { "F1", GLFW_KEY_F1 },
    { "LeftShift", GLFW_KEY_LEFT_SHIFT }, { "LeftCtrl", GLFW_KEY_LEFT_CONTROL },
};

GLFWKeyboard::GLFWKeyboard(GLFWwindow* w) : window(w) {
    // a tap shorter than one frame still shows as down once, instead of being missed
    glfwSetInputMode(window, GLFW_STICKY_KEYS, GLFW_TRUE);
}

void GLFWKeyboard::update() {
    for (const auto& [control, key] : keys)
        values[control] = glfwGetKey(window, key) == GLFW_PRESS ? 1.0f : 0.0f;
}

float GLFWKeyboard::value(const std::string& control) const {
    auto found = values.find(control);
    return found != values.end() ? found->second : 0.0f;
}

bool GLFWKeyboard::has(const std::string& control) const {
    return keys.count(control) > 0;
}

// a P typed in a name must not start the game. No ImGui running = no editor, so always connected
bool GLFWKeyboard::connected() const {
    return !ImGui::GetCurrentContext() || !ImGui::GetIO().WantCaptureKeyboard;
}
