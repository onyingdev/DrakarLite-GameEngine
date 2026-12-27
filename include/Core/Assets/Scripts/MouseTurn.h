#pragma once

#include "Core/Components/EngineScript.h"

// turns an object with the mouse, playing or stopped
// while stopped it turns the recipe, so the change stays, like an edit in the editor
struct MouseTurn : EngineScript {
    std::string target;             // name of the object to turn
    float degreesPerPixel = 0.5f;

    std::unique_ptr<Component> clone() const override { return std::make_unique<MouseTurn>(*this); }

    void fields(Fields& f) override {
        f.add("target", target);
        f.add("degreesPerPixel", degreesPerPixel);
    }

    void tick(float /*dt*/) override {
        // searched every frame: play and stop swap the object for another one
        GameObject* found = find(target);
        if (!found) return;

        // no dt here: the mouse already gives a distance, not a speed
        const glm::vec2 turn = input().direction("Turn");
        found->transform.rotation.y += turn.x * degreesPerPixel;
        found->transform.rotation.x -= turn.y * degreesPerPixel;
    }
};
