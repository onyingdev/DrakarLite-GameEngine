#pragma once

#include <memory>
#include <string>
#include <glm/glm.hpp>
#include "Core/Scene/Fields.h"
#include "Render/API/IShader.h"

struct Object;
struct GameObject;
struct HurtBoxComponent;
struct RaycastComponent;

// base of every component. The functions do nothing here, each type overrides the ones it needs
struct Component {
    Object* owner = nullptr;   // the object that holds this component
    std::string typeName;      // its name in files, like "Spin". REGISTER_COMPONENT gives it, so it's empty when made with addComponent

    virtual ~Component() = default;

    // makes a new component with the same values. makeComponent fills it in, so no type has to write its own
    std::unique_ptr<Component> (*copy)(const Component&) = nullptr;

    // the values a file may set and the inspector shows, by name. Only what someone would want to change, not things worked out while playing
    //   void fields(Fields& f) override { f.add("speed", speed); }
    virtual void fields(Fields& /*f*/) {}

    // the inspector just changed one of them. Only needed when something else has to follow, like loading another model
    virtual void fieldsChanged() {}

    virtual void start() {}                 // once, when play starts or when its object is spawned
    virtual void update(float /*dt*/) {}    // every frame while playing. dt = seconds since the last frame
    virtual void onDestroy() {}             // just before its object is deleted with destroy(). Not when the game stops

    // the object's HurtBox and another one touched each other, see HurtBoxComponent.h
    virtual void onTriggerEnter(HurtBoxComponent& /*other*/) {}   // the first frame
    virtual void onTriggerStay(HurtBoxComponent& /*other*/) {}    // every frame after that
    virtual void onTriggerExit(HurtBoxComponent& /*other*/) {}    // not anymore

    // the object's Raycast hits another object than before, see RaycastComponent.h
    virtual void onRayEnter(RaycastComponent& /*ray*/) {}                          // ray.hit is the new one
    virtual void onRayExit(RaycastComponent& /*ray*/, GameObject& /*before*/) {}   // not on this one anymore

    // world = where to draw. The object passes it in, so the same component works on a GameObject and a CanvasObject
    virtual void draw(const glm::mat4& /*world*/, IShader& /*shader*/) const {}
};

// every component on an object has to be made with this: only here the exact type is known, so it can remember how to copy it
template<typename T>
std::unique_ptr<T> makeComponent() {
    auto component = std::make_unique<T>();
    component->copy = [](const Component& from) -> std::unique_ptr<Component> {
        return std::make_unique<T>(static_cast<const T&>(from));
    };
    return component;
}
