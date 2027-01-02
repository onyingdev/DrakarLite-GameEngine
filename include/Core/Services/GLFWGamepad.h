#pragma once
 
#include <string>
#include <unordered_map>
#include "Core/Services/IInputDevice.h"
 
struct GLFWwindow;   // so files that include this don't get GLFW too
 
// Xbox gamepad
// with several plugged in it uses the first one, until that one is unplugged
struct GLFWGamepad : IInputDevice {
    GLFWwindow* window;
    // every name is here from the start, so bindings are known even with no gamepad plugged in
    std::unordered_map<std::string, float> values = {
        { "PadA", 0.0f }, { "PadB", 0.0f }, { "PadX", 0.0f }, { "PadY", 0.0f },   // PadX is the X button
        { "PadLB", 0.0f }, { "PadRB", 0.0f },
        { "PadLT", 0.0f }, { "PadRT", 0.0f },                                     // triggers, 0..1
        { "PadBack", 0.0f }, { "PadStart", 0.0f },
        { "PadUp", 0.0f }, { "PadDown", 0.0f }, { "PadLeft", 0.0f }, { "PadRight", 0.0f },   // the d-pad
        { "LeftStickPress", 0.0f }, { "RightStickPress", 0.0f },
        // the whole axis, -1..1, up and right are positive
        { "LeftStickX", 0.0f }, { "LeftStickY", 0.0f },
        { "RightStickX", 0.0f }, { "RightStickY", 0.0f },
        // one direction only, 0..1, so it can share an action with a key: MoveLeft = A or LeftStickLeft
        { "LeftStickUp", 0.0f }, { "LeftStickDown", 0.0f }, { "LeftStickLeft", 0.0f }, { "LeftStickRight", 0.0f },
        { "RightStickUp", 0.0f }, { "RightStickDown", 0.0f }, { "RightStickLeft", 0.0f }, { "RightStickRight", 0.0f },
    };
    int   slot = -1;                // which GLFW joystick it is, -1 = none plugged in
    float stickDeadZone   = 0.2f;   // a stick never rests exactly at 0, less than this is ignored
    float triggerDeadZone = 0.1f;
 
    GLFWGamepad(GLFWwindow* w);
 
    void  update() override;
    float value(const std::string& control) const override;
    bool  has(const std::string& control) const override;
    bool  connected() const override;   // false while unplugged or the window isn't focused
 
    // ----- inside
 
    // name is "LeftStick" or "RightStick", x and y as GLFW gives them
    void  setStick(const std::string& name, float x, float y);
};
 