#include <iostream>
#include "Components/RaycastComponent.h"
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// prints what its object's Raycast is looking at, each time that changes
struct LookScript : Script {
    void onRayEnter(RaycastComponent& ray) override {
        std::cout << ray.owner->name << " looks at " << ray.hit.object->name << ", distance " << ray.hit.distance << "\n";
    }
    void onRayExit(RaycastComponent& ray, GameObject& before) override {
        std::cout << ray.owner->name << " doesn't look at " << before.name << " anymore\n";
    }
};

REGISTER_COMPONENT(LookScript, "Look");
