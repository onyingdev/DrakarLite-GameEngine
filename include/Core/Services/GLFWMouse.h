#pragma once

#include <string>
#include <unordered_map>
#include "Core/Services/IInputDevice.h"

struct GLFWwindow;   // so files that include this don't get GLFW too

struct GLFWMouse : IInputDevice {
    GLFWwindow* window;
    // MouseX, MouseY and MouseWheel are how far it moved since the last frame, up and right are positive
    std::unordered_map<std::string, float> values = {
        { "MouseLeft", 0.0f }, { "MouseRight", 0.0f },
        { "MouseX", 0.0f }, { "MouseY", 0.0f }, { "MouseWheel", 0.0f },
    };
    double lastX = 0.0, lastY = 0.0;
    float  wheel = 0.0f;   // gathered by the callback until the next update

    GLFWMouse(GLFWwindow* w);

    void  update() override;
    float value(const std::string& control) const override;
    bool  has(const std::string& control) const override;
    bool  isDistance(const std::string& control) const override;
};
