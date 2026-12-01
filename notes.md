Input interface rework:
    issue old engine had input binded with GLFW, doesnt allow scalability with other types of controls
    solution: build small input interface for each input device with its own subclass (basically a superclass inheritance pattern)

class IInputDevice {
public:
    virtual ~IInputDevice() = default;
    virtual void  update() = 0;             // once per frame
    virtual float value(int control) const = 0;
};

use actions to bind the control to said device
keyboard, regular pc -> GLFW
other stuff -> need research