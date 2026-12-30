#pragma once

#include "Components/ColliderComponent.h"
#include "Core/Components/Script.h"

// walk, sprint, jump, size and reset. The object needs a Collider too, that one keeps it out of walls
struct PlayerScript : Script {
    float walkSpeed   = 3.0f;
    float sprintSpeed = 6.0f;
    float jumpHeight  = 0.0f;   // above the place it started, others can read it
    float jumpSpeed   = 0.0f;   // negative = falling
    Transform3D startPlace;     // for Reset
    ColliderComponent* collider = nullptr;

    void fields(Fields& f) override {
        f.add("walkSpeed", walkSpeed);
        f.add("sprintSpeed", sprintSpeed);
    }

    void start() override;
    void tick(float dt) override;
};
