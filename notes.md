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


VFS improvements.

    issue paths are complicated, and linking depends on each OS and system. 
    Suggested solution: 
        a universal VFS with find(file_name.type), finds said file and need to register the folder
        issue comes in form of repeated file names. In that case for textures or files that needs to be more precise we use another function which is path(/relative_path/from_project_root). Idk need further investigation.