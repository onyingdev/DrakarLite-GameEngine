#include <iostream>
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "scripts/PlayerScript.h"

// follow the position of a gameobject transform
struct CameraFollowScript : Script {
    std::string target;               // name of the object to follow, it needs a PlayerScript
    float speed    = 2.0f;
    float distance = 3.0f;            // stops this close
    float degreesPerPixel = 0.2f;     // how fast the mouse turns it
    GameObject* followed = nullptr;   // found in start, so it points to the playing copy and not to the recipe

    void fields(Fields& f) override {
        f.add("target", target);
        f.add("distance", distance);
        f.add("degreesPerPixel", degreesPerPixel);
    }

    void start() override {
        followed = scene().find(target);
        if (!followed) std::cerr << "[CameraFollow] no object called \"" << target << "\"\n";
    }

    void tick(float dt) override {
        if (!followed || !object()) return;
        const glm::vec3 targetPosition = followed->transform.position;
        //std::cout << targetPosition.x << ", " << targetPosition.y << ", " << targetPosition.z << "\n";

        Transform3D& place = object()->transform;

        // no dt for the mouse: it already gives a distance, not a speed
        place.rotation.y -= input().value("CameraX") * degreesPerPixel;
        place.rotation.x += input().value("CameraY") * degreesPerPixel;
        place.rotation.x  = glm::clamp(place.rotation.x, -80.0f, 20.0f);   // not over the top, and not through the ground

        // backwards from where it looks, so it circles around a point just above the target
        place.position = targetPosition + glm::vec3(0.0f, 2.0f, 0.0f) - place.forward() * distance;
    }
};

REGISTER_COMPONENT(CameraFollowScript, "CameraFollow");
