#include "scripts/PlayerScript.h"

#include <algorithm>
#include <iostream>
#include "Core/Scene/ComponentTypes.h"

void PlayerScript::start() {
    if (!object()) return;
    startPlace = object()->transform;
    collider   = object()->getComponent<ColliderComponent>();
    if (!collider) std::cerr << "[PlayerScript] \"" << object()->name << "\" needs a Collider to move\n";
}

void PlayerScript::tick(float dt) {
    if (!collider) return;
    Transform3D& place = object()->transform;

    if (input().pressed("Reset")) {
        place     = startPlace;
        jumpSpeed = 0.0f;
    }

    const float speed = input().held("Sprint") ? sprintSpeed : walkSpeed;
    glm::vec3 move(0.0f);
    move.x = input().value("MoveRight")    - input().value("MoveLeft");
    move.z = input().value("MoveBackward") - input().value("MoveForward");   // forward is -Z
    if (glm::length(move) > 1.0f) move = glm::normalize(move);               // two keys together must not be faster than one
    move *= speed;

    place.scale = glm::clamp(place.scale + input().value("Grow") * 0.1f, 0.2f, 3.0f);

    // on the ground: a press from just before landing still counts
    if (collider->onGround && input().consume("Jump")) jumpSpeed = 5.0f;
    jumpSpeed -= 12.0f * dt;   // gravity
    move.y = jumpSpeed;

    collider->move(move * dt);
    if (collider->onGround)   jumpSpeed = std::max(jumpSpeed, 0.0f);
    if (collider->hitCeiling) jumpSpeed = std::min(jumpSpeed, 0.0f);

    jumpHeight = place.position.y - startPlace.position.y;
}

REGISTER_COMPONENT(PlayerScript, "Player");
