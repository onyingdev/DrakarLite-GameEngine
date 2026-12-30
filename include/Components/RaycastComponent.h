#pragma once

#include "Components/ShapeComponent.h"

// what a ray ran into. object is null when that's nothing
struct ObjectHit {
    GameObject*     object = nullptr;
    ShapeComponent* shape  = nullptr;   // its Collider or HurtBox
    float     distance = 0.0f;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f};             // of the side that was hit, length 1
};

// one question, answered right away: what is the first thing in this direction? For a shot, or "can the enemy see me"
//   ObjectHit hit = raycast(*world().live, from, direction, 50.0f, object());
//   if (hit.object) ...
// only sees objects with a Collider, and with a HurtBox if hurtBoxes is true. A model alone is invisible to it
// ignore = skip this object and everything under it, usually the one that asks. mask = only these layers, -1 = all
ObjectHit raycast(const Scene& live, glm::vec3 from, glm::vec3 direction, float distance = 1000.0f,
                  const GameObject* ignore = nullptr, int mask = -1, bool hurtBoxes = false);

// a ray that stays on its object, like a laser pointer. It never hits its own object or anything under it
//   - Raycast: { offset: [0, 1, 0], direction: [0, 0, -1], distance: 25 }
// a script can look at hit, or be told when it changes:
//   void onRayEnter(RaycastComponent& ray) override { ... ray.hit.object ... }
struct RaycastComponent : Component {
    glm::vec3 offset{0.0f};                   // where it starts, seen from the object
    glm::vec3 direction{0.0f, 0.0f, -1.0f};   // turns with the object. Any length
    float     distance  = 100.0f;             // how far it reaches
    int       mask      = -1;                 // the layers it looks for, -1 = everything
    bool      hurtBoxes = false;              // also stops at hurt boxes, not only at solid things

    ObjectHit hit;   // of this frame. Only to read, it's empty again when the object it hit is deleted

    RaycastComponent() = default;
    RaycastComponent(const RaycastComponent& other)   // a copy hits nothing yet
        : Component(other), offset(other.offset), direction(other.direction), distance(other.distance), mask(other.mask), hurtBoxes(other.hurtBoxes) {}
    ~RaycastComponent() override;

    void fields(Fields& f) override;
};

// casts every Raycast and tells their objects what changed. The world calls this once per frame, after everything moved
void updateRaycasts(const Scene& live);
