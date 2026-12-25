#pragma once

#include "Core/engine.h"

// what both script types share
struct ScriptBase : Component {
    bool enabled = true;                    // pause just this script

    virtual void tick(float /*dt*/) {}      // every frame while the script may run
    virtual bool canRun() const = 0;        // the only difference between the two types

    void update(float dt) override final {
        if (enabled && canRun()) tick(dt);
    }

    // the item it sits on, null on a CanvasItem
    GameItem* item() const { return dynamic_cast<GameItem*>(owner); }

    // an item of the scene being played, by name. Null if there is none
    GameItem* find(const std::string& name) const { return world().active().find(name); }

    // shortcuts, so a script doesn't have to spell out the engine every time
    InputManager& input() const { return Engine::instance().input(); }
    World&        world() const { return Engine::instance().world(); }
};
