#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>

struct InputBinding {
    std::vector<std::string> controls;      // all needed together, usually just one. The last one gives the value
    glm::vec2 direction{1.0f, 0.0f};        // which way it pushes the action
};

struct InputAction {
    std::string group;                      // can be switched on and off together
    std::vector<InputBinding> bindings;     // any of them works
    glm::vec2 value{0.0f};
    bool   down      = false;
    bool   wasDown   = false;               // last frame
    double pressTime = -1000.0;             // when it last went down, for consume
};
