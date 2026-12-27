#pragma once

#include <memory>
#include <glm/glm.hpp>
#include "Render/API/IShader.h"

struct Object;

// base of every component. The functions do nothing here, each type overrides the ones it needs
struct Component {
    Object* owner = nullptr;   // the object that holds this component

    virtual ~Component() = default;

    // a new component with the same values. Every type has to write its own
    virtual std::unique_ptr<Component> clone() const = 0;

    virtual void start() {}                 // once, when play starts
    virtual void update(float /*dt*/) {}    // every frame while playing. dt = seconds since the last frame

    // world = where to draw. The object passes it in, so the same component works on a GameObject and a CanvasObject
    virtual void draw(const glm::mat4& /*world*/, IShader& /*shader*/) const {}
};
