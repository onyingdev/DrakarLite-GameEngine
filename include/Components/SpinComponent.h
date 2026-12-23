#pragma once

#include "Core/Scene/Item.h"

// turns its item around while playing. Does nothing on a CanvasItem, which has no 3D transform
struct SpinComponent : Component {
    float speed = 50.0f;   // degrees per second

    std::unique_ptr<Component> clone() const override { return std::make_unique<SpinComponent>(*this); }

    void update(float dt) override {
        if (auto* item = dynamic_cast<GameItem*>(owner))
            item->transform.rotation.y += speed * dt;
    }
};
