#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "Core/Services/IInputDevice.h"
#include "Core/Services/InputBindings.h"

struct FileManager;

// devices (what is touched) -> InputManager (what it means) -> the game asks by action name
struct InputManager {
    std::vector<std::unique_ptr<IInputDevice>> devices;
    std::unordered_map<std::string, InputAction> actions;
    std::unordered_set<std::string> alwaysOn; // groups no layer can block, like System
    std::vector<std::string> layers;          // open groups, piled up. Only the last one answers
    std::string top;                          // the one answering this frame
    std::unordered_set<std::string> warned;   // unknown names already reported
    double now = 0.0;
    double bufferTime = 0.15;                 // seconds a press waits for consume

    // binds every action written in a file, once per file and after adding the devices. False when it can't be read
    // mistakes in it are printed and skipped. How to write one is explained in app/Config/input.yaml
    //   input.load(files, "config/input.yaml");
    bool load(FileManager& files, const std::string& path);

    // the same for one action, by hand
    // add the devices first, so a control name nobody knows can be reported
    // an action has one group: give the same thing in another group its own name
    void bind(const std::string& group, const std::string& name, const InputBinding& binding);

    // put a group on top of the pile: it answers, the ones below wait
    // both count from the next frame, so the key that closes a menu doesn't also make the player jump
    void open(const std::string& group);
    void close(const std::string& group);     // closes everything on top of it too

    // once per frame, after the window has polled its events
    void update(double time);

    // ----- what the game asks

    bool held(const std::string& name);
    bool pressed(const std::string& name);
    bool released(const std::string& name);

    // how much: keys 0 or 1, sticks -1..1, mouse movement in pixels. What it moves is up to the script
    //   input().value("MoveRight") - input().value("MoveLeft")   // -1 left, 1 right, 0 none or both
    float value(const std::string& name);

    // true once per press, also a moment after it. So a jump pressed just before landing still counts
    bool consume(const std::string& name);

    // ----- inside

    // the device pushing this control the hardest wins, unplugged ones don't count
    float strongest(const std::string& control) const;

    bool answers(const std::string& group) const;

    // null when the action doesn't exist or its group doesn't answer now
    InputAction* find(const std::string& name);
};
