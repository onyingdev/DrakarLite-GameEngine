#pragma once

#include <string>
#include <unordered_map>
#include "Core/Services/IInputDevice.h"

struct GLFWwindow;   // so files that include this don't get GLFW too

struct GLFWKeyboard : IInputDevice {
    GLFWwindow* window;
    std::unordered_map<std::string, float> values;

    GLFWKeyboard(GLFWwindow* w);

    void  update() override;
    float value(const std::string& control) const override;
    bool  has(const std::string& control) const override;
    bool  connected() const override;   // false while the editor uses it
};
