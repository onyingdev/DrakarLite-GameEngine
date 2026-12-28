#pragma once

#include "Core/Components/EngineScript.h"

// flies the editor's camera while the game is stopped. Sits on an object in World::tools, next to a CameraComponent
struct ViewportCamera : EngineScript {
    float speed           = 5.0f;
    float fastSpeed       = 15.0f;
    float degreesPerPixel = 0.2f;

    std::unique_ptr<Component> clone() const override { return std::make_unique<ViewportCamera>(*this); }

    void fields(Fields& f) override {
        f.add("speed", speed);
        f.add("fastSpeed", fastSpeed);
        f.add("degreesPerPixel", degreesPerPixel);
    }

    // other engine scripts always run, this one leaves the game alone
    bool canRun() const override { return !world().live; }

    void tick(float dt) override {
        Transform3D& place = object()->transform;

        // no dt for the mouse: it already gives a distance, not a speed
        place.rotation.y -= input().value("LookX") * degreesPerPixel;
        place.rotation.x += input().value("LookY") * degreesPerPixel;
        place.rotation.x  = glm::clamp(place.rotation.x, -89.0f, 89.0f);   // no rolling over backwards

        // forward is where it looks, so looking down and pressing W goes down
        glm::vec3 fly = place.forward() * (input().value("FlyForward") - input().value("FlyBackward"))
                      + place.right()   * (input().value("FlyRight")   - input().value("FlyLeft"));
        if (glm::length(fly) > 1.0f) fly = glm::normalize(fly);   // two keys together must not be faster than one

        const float now = input().held("FlyFast") ? fastSpeed : speed;
        place.position += fly * now * dt;
    }
};
