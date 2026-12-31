#include <iostream>
#include "Components/CameraComponent.h"
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "Render/API/IWindow.h"

// a camera that looks straight down, like in a strategy game. Drag or use the keys to move it, the wheel zooms
// it never turns: the rotation in the scene file stays, [-90, 0, 0] looks down. The Camera has to be orthographic
struct TopDownCameraScript : Script {
    float speed      = 1.0f;     // with the keys, in screen heights per second. So it feels the same at every zoom
    float zoomStep   = 0.1f;     // part of the height, per step of the wheel
    float minHeight  = 5.0f;
    float maxHeight  = 200.0f;
    CameraComponent* camera = nullptr;

    void fields(Fields& f) override {
        f.add("speed", speed);
        f.add("zoomStep", zoomStep);
        f.add("minHeight", minHeight);
        f.add("maxHeight", maxHeight);
    }

    void start() override {
        world().lockCursor = false;   // the mouse is needed to point at things
        if (object()) camera = object()->getComponent<CameraComponent>();
        if (!camera || !camera->orthographic) std::cerr << "[TopDownCamera] needs an orthographic Camera on the same object\n";
    }

    void tick(float dt) override {
        if (!camera) return;
        glm::vec3& position = object()->transform.position;

        camera->height -= input().value("CameraZoom") * zoomStep * camera->height;
        camera->height  = glm::clamp(camera->height, minHeight, maxHeight);

        // the ground follows the mouse, so the camera goes the other way. No dt: the mouse already gives a distance
        const float unitsPerPixel = camera->height / (float)glm::max(Engine::instance().window().height(), 1);
        position.x -= input().value("CameraDragX") * unitsPerPixel;
        position.z += input().value("CameraDragY") * unitsPerPixel;   // up on the screen is -Z

        glm::vec3 move(0.0f);
        move.x = input().value("CameraRight") - input().value("CameraLeft");
        move.z = input().value("CameraDown")  - input().value("CameraUp");
        if (glm::length(move) > 1.0f) move = glm::normalize(move);   // two keys together must not be faster than one
        position += move * speed * camera->height * dt;
    }
};

REGISTER_COMPONENT(TopDownCameraScript, "TopDownCamera");
