#include "Core/Services/GLFWGamepad.h"
 
#include <algorithm>
#include <cmath>
#include <GLFW/glfw3.h>
 
// what is left after the dead zone, stretched back to 0..1 so it starts from 0 and not with a jump
static float cutDeadZone(float amount, float deadZone) {
    return std::clamp((amount - deadZone) / (1.0f - deadZone), 0.0f, 1.0f);
}
 
GLFWGamepad::GLFWGamepad(GLFWwindow* w) : window(w) {}
 
void GLFWGamepad::update() {
    // keep the same gamepad while it's there, look for another when it's gone
    if (slot < 0 || !glfwJoystickIsGamepad(slot)) {
        slot = -1;
        for (int i = GLFW_JOYSTICK_1; i <= GLFW_JOYSTICK_LAST && slot < 0; i++)
            if (glfwJoystickIsGamepad(i)) slot = i;
    }
 
    GLFWgamepadstate state;
    if (slot < 0 || !glfwGetGamepadState(slot, &state)) {
        slot = -1;
        for (auto& control : values) control.second = 0.0f;   // unplugged while holding something
        return;
    }
 
    auto button = [&](int id) { return state.buttons[id] == GLFW_PRESS ? 1.0f : 0.0f; };
    values["PadA"]     = button(GLFW_GAMEPAD_BUTTON_A);
    values["PadB"]     = button(GLFW_GAMEPAD_BUTTON_B);
    values["PadX"]     = button(GLFW_GAMEPAD_BUTTON_X);
    values["PadY"]     = button(GLFW_GAMEPAD_BUTTON_Y);
    values["PadLB"]    = button(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER);
    values["PadRB"]    = button(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
    values["PadBack"]  = button(GLFW_GAMEPAD_BUTTON_BACK);
    values["PadStart"] = button(GLFW_GAMEPAD_BUTTON_START);
    values["PadUp"]    = button(GLFW_GAMEPAD_BUTTON_DPAD_UP);
    values["PadDown"]  = button(GLFW_GAMEPAD_BUTTON_DPAD_DOWN);
    values["PadLeft"]  = button(GLFW_GAMEPAD_BUTTON_DPAD_LEFT);
    values["PadRight"] = button(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT);
    values["LeftStickPress"]  = button(GLFW_GAMEPAD_BUTTON_LEFT_THUMB);
    values["RightStickPress"] = button(GLFW_GAMEPAD_BUTTON_RIGHT_THUMB);
 
    // GLFW gives triggers as -1 untouched, 1 fully pressed
    values["PadLT"] = cutDeadZone((state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]  + 1.0f) * 0.5f, triggerDeadZone);
    values["PadRT"] = cutDeadZone((state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] + 1.0f) * 0.5f, triggerDeadZone);
 
    setStick("LeftStick",  state.axes[GLFW_GAMEPAD_AXIS_LEFT_X],  state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]);
    setStick("RightStick", state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X], state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]);
}
 
void GLFWGamepad::setStick(const std::string& name, float x, float y) {
    y = -y;   // GLFW counts y downwards
 
    // the dead zone is a circle around the middle. One per axis would make the stick snap to straight lines
    float length = std::sqrt(x * x + y * y);
    float scale  = length > 0.0f ? cutDeadZone(length, stickDeadZone) / length : 0.0f;
    x *= scale;
    y *= scale;
 
    values[name + "X"]     = x;
    values[name + "Y"]     = y;
    values[name + "Right"] = std::max( x, 0.0f);
    values[name + "Left"]  = std::max(-x, 0.0f);
    values[name + "Up"]    = std::max( y, 0.0f);
    values[name + "Down"]  = std::max(-y, 0.0f);
}
 
float GLFWGamepad::value(const std::string& control) const {
    auto found = values.find(control);
    return found != values.end() ? found->second : 0.0f;
}
 
bool GLFWGamepad::has(const std::string& control) const {
    return values.count(control) > 0;
}
 
// unlike keys, GLFW keeps reading the gamepad when the player is in another window
bool GLFWGamepad::connected() const {
    return slot >= 0 && glfwGetWindowAttrib(window, GLFW_FOCUSED);
}
 