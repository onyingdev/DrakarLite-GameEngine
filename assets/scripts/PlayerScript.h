#pragma once

#include "Core/Components/Script.h"

// walk, sprint, jump, size and reset
struct PlayerScript : Script {
    float walkSpeed   = 3.0f;
    float sprintSpeed = 6.0f;
    float jumpHeight  = 0.0f;   // above the ground, others can read it
    float jumpSpeed   = 0.0f;
    Transform3D startPlace;     // for Reset

    std::unique_ptr<Component> clone() const override { return std::make_unique<PlayerScript>(*this); }

    void fields(Fields& f) override {
        f.add("walkSpeed", walkSpeed);
        f.add("sprintSpeed", sprintSpeed);
    }

    void start() override;
    void tick(float dt) override;
};
