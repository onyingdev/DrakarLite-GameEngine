#pragma once

#include "Core/engine.h"
#include "Core/Scene/Ref.h"

// what both script types share
struct ScriptBase : Component {
    bool enabled = true;                    // pause just this script

    virtual void tick(float /*dt*/) {}      // every frame while the script may run
    virtual bool canRun() const = 0;        // the only difference between the two types

    void update(float dt) override final {
        if (enabled && canRun()) tick(dt);
    }

    // the object it sits on, null on a CanvasObject or EntityObjects
    GameObject* object() const { return owner->asGameObject(); }

    // the EntityObjects it sits on, to reach its entities. Null on the other object types
    //   pool()->entities.create();
    EntityObjects* pool() const { return owner->asEntityObjects(); }

    // the scene this script is in. object()->scene is the one its object holds
    Scene& scene() const { return *owner->inScene; }

    // the main scene or one nested in it, by name. Null if there is none
    Scene* findScene(const std::string& name) const { return world().active().findScene(name); }

    // shortcuts, so a script doesn't have to spell out the engine every time
    InputManager& input() const { return Engine::instance().input(); }
    World&        world() const { return Engine::instance().world(); }
};
