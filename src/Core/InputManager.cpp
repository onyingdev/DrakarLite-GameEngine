#include "Core/InputManager.h"

#include <algorithm>
#include <cmath>
#include <iostream>

void InputManager::bind(const std::string& group, const std::string& name, const InputBinding& binding) {
    actions[name].group = group;
    actions[name].bindings.push_back(binding);

    // text names can be misspelled, and the compiler won't notice
    for (const std::string& control : binding.controls) {
        bool known = false;
        for (const auto& device : devices)
            if (device->has(control)) known = true;
        if (!known) std::cerr << "[Input] \"" << name << "\": no device has a control called \"" << control << "\"\n";
    }
}

void InputManager::open(const std::string& group) {
    if (std::find(layers.begin(), layers.end(), group) == layers.end())
        layers.push_back(group);
}

void InputManager::close(const std::string& group) {
    layers.erase(std::find(layers.begin(), layers.end(), group), layers.end());
}

void InputManager::update(double time) {
    now = time;
    top = layers.empty() ? "" : layers.back();

    for (const auto& device : devices) device->update();

    for (auto& [name, action] : actions) {
        glm::vec2 push{0.0f};       // keys and sticks
        glm::vec2 distance{0.0f};   // mouse movement

        for (const InputBinding& binding : action.bindings) {
            float value = 0.0f;
            for (const std::string& control : binding.controls) {
                value = strongest(control);
                if (value == 0.0f) break;   // one is missing, so the whole binding is
            }

            bool isDistance = false;
            for (const auto& device : devices)
                if (device->isDistance(binding.controls.back())) isDistance = true;

            if (isDistance)
                distance += value * binding.direction;
            else
                push += value * binding.direction;
        }

        // W + D together must not be faster than W alone
        if (glm::length(push) > 1.0f) push = glm::normalize(push);

        action.value   = push + distance;
        action.wasDown = action.down;
        action.down    = glm::length(action.value) > 0.5f;   // a stick counts as pressed from half way

        if (action.down && !action.wasDown && answers(action.group))
            action.pressTime = now;
    }
}

bool InputManager::held(const std::string& name)     { InputAction* a = find(name); return a && a->down; }
bool InputManager::pressed(const std::string& name)  { InputAction* a = find(name); return a && a->down && !a->wasDown; }
bool InputManager::released(const std::string& name) { InputAction* a = find(name); return a && !a->down && a->wasDown; }

glm::vec2 InputManager::direction(const std::string& name) { InputAction* a = find(name); return a ? a->value : glm::vec2(0.0f); }

bool InputManager::consume(const std::string& name) {
    InputAction* a = find(name);
    if (!a || now - a->pressTime > bufferTime) return false;
    a->pressTime = -1000.0;
    return true;
}

float InputManager::strongest(const std::string& control) const {
    float best = 0.0f;
    for (const auto& device : devices) {
        if (!device->connected()) continue;
        const float value = device->value(control);
        if (std::abs(value) > std::abs(best)) best = value;
    }
    return best;
}

bool InputManager::answers(const std::string& group) const {
    return group == top || alwaysOn.count(group);
}

InputAction* InputManager::find(const std::string& name) {
    auto found = actions.find(name);
    if (found == actions.end()) {
        if (warned.insert(name).second) std::cerr << "[Input] no action called \"" << name << "\"\n";
        return nullptr;
    }
    return answers(found->second.group) ? &found->second : nullptr;
}
