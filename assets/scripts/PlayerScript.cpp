#include "scripts/PlayerScript.h"
#include "Core/Scene/ComponentTypes.h"

void PlayerScript::start() { startPlace = object()->transform; }

void PlayerScript::tick(float dt) {
    Transform3D& place = object()->transform;

    if (input().pressed("Reset")) place = startPlace;

    const float speed = input().held("Sprint") ? sprintSpeed : walkSpeed;
    glm::vec3 move(0.0f);
    move.x = input().value("MoveRight")    - input().value("MoveLeft");
    move.z = input().value("MoveBackward") - input().value("MoveForward");   // forward is -Z
    if (glm::length(move) > 1.0f) move = glm::normalize(move);               // two keys together must not be faster than one
    place.position += move * speed * dt;

    place.scale = glm::clamp(place.scale + input().value("Grow") * 0.1f, 0.2f, 3.0f);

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

REGISTER_COMPONENT(PlayerScript, "Player");
