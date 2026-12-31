#include <iostream>
#include "Components/CameraComponent.h"
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "Render/API/IWindow.h"

// a camera that looks down, like in a strategy game. Drag or use the keys to move it, the wheel zooms
// press the wheel and drag to turn it, only left and right: how far it looks down stays as in the scene file, [-90, 0, 0] is straight down
// the Camera has to be orthographic
struct TopDownCameraScript : Script {
    float speed      = 1.0f;     // with the keys, in screen heights per second. So it feels the same at every zoom
    float turnSpeed  = 0.3f;     // degrees per pixel the mouse moves
    float zoomStep   = 0.1f;     // part of the height, per step of the wheel
    float minHeight  = 5.0f;
    float maxHeight  = 200.0f;
    CameraComponent* camera = nullptr;

    void fields(Fields& f) override {
        f.add("speed", speed);
        f.add("turnSpeed", turnSpeed);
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

        // turns around the spot on the ground in the middle of the picture, so that spot stays where it is
        const float turn = -input().value("CameraTurn") * turnSpeed;   // no dt, see below
        const glm::vec3 forward = object()->transform.forward();
        if (forward.y < -0.01f) {   // or else it doesn't look at the ground, then it turns on its own spot
            const glm::vec3 middle = position + forward * (-position.y / forward.y);   // where it looks at height 0
            position = middle + glm::angleAxis(glm::radians(turn), glm::vec3(0.0f, 1.0f, 0.0f)) * (position - middle);
        }
        object()->transform.rotation.y += turn;

        // the ground follows the mouse, so the camera goes the other way. No dt: the mouse already gives a distance
        const float unitsPerPixel = camera->height / (float)glm::max(Engine::instance().window().height(), 1);
        glm::vec3 drag(0.0f);
        drag.x = -input().value("CameraDragX") * unitsPerPixel;
        drag.z =  input().value("CameraDragY") * unitsPerPixel;   // up on the screen is -Z

        glm::vec3 move(0.0f);
        move.x = input().value("CameraRight") - input().value("CameraLeft");
        move.z = input().value("CameraDown")  - input().value("CameraUp");
        if (glm::length(move) > 1.0f) move = glm::normalize(move);   // two keys together must not be faster than one

        // right and up as you see them on the screen, also when the camera is turned
        const glm::quat turned = glm::angleAxis(glm::radians(object()->transform.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        position += turned * (drag + move * speed * camera->height * dt);
    }
};

REGISTER_COMPONENT(TopDownCameraScript, "TopDownCamera");
