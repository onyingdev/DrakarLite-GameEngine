#pragma once

#include <string>
#include <unordered_map>
#include "Core/Services/IInputDevice.h"

struct GLFWwindow;   // so files that include this don't get GLFW too

struct GLFWMouse : IInputDevice {
    GLFWwindow* window;
    // MouseX, MouseY and MouseWheel are how far it moved since the last frame, up and right are positive
    std::unordered_map<std::string, float> values = {
        { "MouseLeft", 0.0f }, { "MouseRight", 0.0f }, { "MouseMiddle", 0.0f },   // middle = pressing the wheel
        { "MouseX", 0.0f }, { "MouseY", 0.0f }, { "MouseWheel", 0.0f },
    };
    double lastX = 0.0, lastY = 0.0;
    // GLFW can't be asked for the wheel, it only tells the window when it turns
    // so the window adds it here, and it waits until the next update
    float  wheel = 0.0f;

    GLFWMouse(GLFWwindow* w);

    void  update() override;
    float value(const std::string& control) const override;
    bool  has(const std::string& control) const override;
    bool  connected() const override;   // false while the editor uses it
    bool  isDistance(const std::string& control) const override;
};
