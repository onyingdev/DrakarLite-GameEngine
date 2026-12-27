#pragma once

#include "Core/Scene/Object.h"

// turns its object around while playing. Does nothing on a CanvasObject, which has no 3D transform
struct SpinComponent : Component {
    float speed = 50.0f;   // degrees per second

    std::unique_ptr<Component> clone() const override { return std::make_unique<SpinComponent>(*this); }

    void fields(Fields& f) override { f.add("speed", speed); }

    void update(float dt) override {
        if (auto* object = dynamic_cast<GameObject*>(owner))
            object->transform.rotation.y += speed * dt;
    }
};
