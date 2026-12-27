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

    void start() override { startPlace = object()->transform; }

    void tick(float dt) override {
        Transform3D& place = object()->transform;

        if (input().pressed("Reset")) place = startPlace;

        const float speed = input().held("Sprint") ? sprintSpeed : walkSpeed;
        const glm::vec2 move = input().direction("Move");
        place.position.x += move.x * speed * dt;
        place.position.z -= move.y * speed * dt;   // forward is -Z

        place.scale = glm::clamp(place.scale + input().direction("Grow").x * 0.1f, 0.2f, 3.0f);

        // on the ground: a press from just before landing still counts
        if (jumpHeight <= 0.0f && input().consume("Jump")) jumpSpeed = 5.0f;
        jumpSpeed  -= 12.0f * dt;   // gravity
        jumpHeight += jumpSpeed * dt;
        if (jumpHeight <= 0.0f) {
            jumpHeight = 0.0f;
            jumpSpeed  = 0.0f;
        }
        place.position.y = startPlace.position.y + jumpHeight;
    }
};
