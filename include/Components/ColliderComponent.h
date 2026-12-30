#pragma once

#include "Components/ShapeComponent.h"

// makes a GameObject solid. The shapes are listed in ShapeComponent.h
//   - Collider: { shape: sphere, radius: 1 }
// it only stops things that move with move(). Changing a transform by hand still goes through walls
struct ColliderComponent : ShapeComponent {
    // about the last move
    bool onGround   = false;   // stands on something, up to a slope of about 45 degrees
    bool hitCeiling = false;

    // moves the object this far through the world, but not into other colliders. Only while playing, and not for a plane
    //   collider->move(velocity * dt);
    void move(glm::vec3 way);
};
