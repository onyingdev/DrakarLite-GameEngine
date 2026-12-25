#pragma once

#include <string>

//Design notes: As for this version of the engine we dont have input component. 
// Since its not really necessary, an input component would be really good for separating
// input sources and device sources, previous version input component had much more use cases.

// one per device and library: a keyboard through GLFW, a gamepad through Steam...
// controls are plain names like "Space" or "MouseX", each device keeps its own list of them
struct IInputDevice {
    virtual ~IInputDevice() = default;
    virtual void  update() = 0;                       // once per frame
    virtual float value(const std::string& control) const = 0;   // buttons 0 or 1, sticks -1..1, mouse movement in pixels. 0 = not touched, or not on this device
    virtual bool  has(const std::string& control) const = 0;     // does this device know the name
    virtual bool  isDistance(const std::string&) const { return false; }   // true for mouse movement: how far it went, not how hard it is pushed
    virtual bool  connected() const { return true; }
};
