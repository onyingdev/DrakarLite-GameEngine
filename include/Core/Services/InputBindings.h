#pragma once

#include <string>
#include <vector>

struct InputBinding {
    std::vector<std::string> controls;      // all needed together, usually just one. The last one gives the value
};

struct InputAction {
    std::string group;                      // can be switched on and off together
    std::vector<InputBinding> bindings;     // any of them works
    float  value     = 0.0f;                // keys 0 or 1, sticks -1..1, mouse movement in pixels
    bool   down      = false;
    bool   wasDown   = false;               // last frame
    double pressTime = -1000.0;             // when it last went down, for consume
};
