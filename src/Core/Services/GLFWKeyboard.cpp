#include "Core/Services/GLFWKeyboard.h"

#include <GLFW/glfw3.h>
#include <imgui.h>

// our name -> the GLFW key. Every key GLFW knows
// named by their place on a US keyboard: on a French one, "W" is the key with Z printed on it
static std::unordered_map<std::string, int> allKeys() {
    std::unordered_map<std::string, int> keys = {
        { "Space", GLFW_KEY_SPACE }, { "Escape", GLFW_KEY_ESCAPE }, { "Enter", GLFW_KEY_ENTER },
        { "Tab", GLFW_KEY_TAB }, { "Backspace", GLFW_KEY_BACKSPACE },

        { "Up", GLFW_KEY_UP }, { "Down", GLFW_KEY_DOWN }, { "Left", GLFW_KEY_LEFT }, { "Right", GLFW_KEY_RIGHT },
        { "Insert", GLFW_KEY_INSERT }, { "Delete", GLFW_KEY_DELETE },
        { "Home", GLFW_KEY_HOME }, { "End", GLFW_KEY_END },
        { "PageUp", GLFW_KEY_PAGE_UP }, { "PageDown", GLFW_KEY_PAGE_DOWN },

        // Super is the Windows key
        { "LeftShift", GLFW_KEY_LEFT_SHIFT },  { "RightShift", GLFW_KEY_RIGHT_SHIFT },
        { "LeftCtrl", GLFW_KEY_LEFT_CONTROL }, { "RightCtrl", GLFW_KEY_RIGHT_CONTROL },
        { "LeftAlt", GLFW_KEY_LEFT_ALT },      { "RightAlt", GLFW_KEY_RIGHT_ALT },
        { "LeftSuper", GLFW_KEY_LEFT_SUPER },  { "RightSuper", GLFW_KEY_RIGHT_SUPER },
        { "Menu", GLFW_KEY_MENU },

        { "CapsLock", GLFW_KEY_CAPS_LOCK }, { "ScrollLock", GLFW_KEY_SCROLL_LOCK }, { "NumLock", GLFW_KEY_NUM_LOCK },
        { "PrintScreen", GLFW_KEY_PRINT_SCREEN }, { "Pause", GLFW_KEY_PAUSE },

        // words and not the signs themselves: + , [ ] and # already mean something in the input files
        { "Apostrophe", GLFW_KEY_APOSTROPHE }, { "Comma", GLFW_KEY_COMMA }, { "Minus", GLFW_KEY_MINUS },
        { "Period", GLFW_KEY_PERIOD }, { "Slash", GLFW_KEY_SLASH }, { "Semicolon", GLFW_KEY_SEMICOLON },
        { "Equal", GLFW_KEY_EQUAL }, { "LeftBracket", GLFW_KEY_LEFT_BRACKET }, { "Backslash", GLFW_KEY_BACKSLASH },
        { "RightBracket", GLFW_KEY_RIGHT_BRACKET }, { "GraveAccent", GLFW_KEY_GRAVE_ACCENT },
        { "World1", GLFW_KEY_WORLD_1 }, { "World2", GLFW_KEY_WORLD_2 },   // extra keys on non-US keyboards

        // the number pad, its digits are below
        { "NumDecimal", GLFW_KEY_KP_DECIMAL }, { "NumDivide", GLFW_KEY_KP_DIVIDE },
        { "NumMultiply", GLFW_KEY_KP_MULTIPLY }, { "NumSubtract", GLFW_KEY_KP_SUBTRACT },
        { "NumAdd", GLFW_KEY_KP_ADD }, { "NumEnter", GLFW_KEY_KP_ENTER }, { "NumEqual", GLFW_KEY_KP_EQUAL },
    };

    // GLFW numbers these in order
    for (int i = 0; i < 26; i++)  keys[std::string(1, (char)('A' + i))] = GLFW_KEY_A + i;
    for (int i = 0; i <= 9; i++)  keys[std::to_string(i)]               = GLFW_KEY_0 + i;
    for (int i = 0; i <= 9; i++)  keys["Num" + std::to_string(i)]       = GLFW_KEY_KP_0 + i;
    for (int i = 1; i <= 25; i++) keys["F" + std::to_string(i)]         = GLFW_KEY_F1 + (i - 1);
    return keys;
}

static const std::unordered_map<std::string, int> keys = allKeys();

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
