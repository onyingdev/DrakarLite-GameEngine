#include "Core/InputManager.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <sstream>
#include <ryml.hpp>
#include "Core/Yaml.h"

static std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
}

bool InputManager::load(FileManager& files, const std::string& path) {
    ryml::Tree tree;
    if (!loadYaml(files, path, tree)) return false;   // it already says why

    ryml::ConstNodeRef root = tree.crootref();
    if (!root.is_map() || !root.has_child("actions") || !root["actions"].is_map()) {
        std::cerr << "[Input] " << path << ": expected \"actions:\" with groups under it\n";
        return false;
    }

    // adds to the list, so a second file doesn't erase the first one's
    if (root.has_child("alwaysOn")) {
        if (!root["alwaysOn"].is_seq()) std::cerr << "[Input] " << path << ": \"alwaysOn\" must be a list, like [System, Viewport]\n";
        for (ryml::ConstNodeRef group : root["alwaysOn"].children())
            if (group.has_val()) alwaysOn.insert(text(group.val()));
    }

    for (ryml::ConstNodeRef group : root["actions"].children()) {
        const std::string groupName = text(group.key());   // "Gameplay"
        if (!group.is_map()) {
            std::cerr << "[Input] " << path << ": \"" << groupName << "\" has no actions under it\n";
            continue;
        }

        for (ryml::ConstNodeRef action : group.children()) {
            const std::string actionName = text(action.key());   // "Jump"

            // one entry, or a list where any of them works: [Space, Enter]
            std::vector<ryml::ConstNodeRef> entries;
            if (action.is_seq()) {
                for (ryml::ConstNodeRef child : action.children()) entries.push_back(child);
            } else {
                entries.push_back(action);
            }

            for (ryml::ConstNodeRef entry : entries) {
                // "LeftCtrl+R": all needed together
                InputBinding binding;
                std::istringstream keys(entry.has_val() ? text(entry.val()) : "");
                std::string control;
                while (std::getline(keys, control, '+')) binding.controls.push_back(control);

                if (binding.controls.empty())
                    std::cerr << "[Input] " << path << ": \"" << actionName << "\" needs a key, like Space or LeftCtrl+R\n";
                else
                    bind(groupName, actionName, binding);
            }
        }
    }
    return true;
}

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
        float push     = 0.0f;   // keys and sticks
        float distance = 0.0f;   // mouse movement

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
                distance += value;
            else
                push += value;
        }

        // two keys for the same action must not count double
        action.value   = std::clamp(push, -1.0f, 1.0f) + distance;
        action.wasDown = action.down;
        action.down    = action.value > 0.5f;   // a stick counts as pressed from half way

        if (action.down && !action.wasDown && answers(action.group))
            action.pressTime = now;
    }
}

bool InputManager::held(const std::string& name)     { InputAction* a = find(name); return a && a->down; }
bool InputManager::pressed(const std::string& name)  { InputAction* a = find(name); return a && a->down && !a->wasDown; }
bool InputManager::released(const std::string& name) { InputAction* a = find(name); return a && !a->down && a->wasDown; }

float InputManager::value(const std::string& name) { InputAction* a = find(name); return a ? a->value : 0.0f; }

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
