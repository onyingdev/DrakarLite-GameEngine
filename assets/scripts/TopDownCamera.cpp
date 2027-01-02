#include <cmath>
#include <iostream>
#include <glm/glm.hpp>
#include "Components/CameraComponent.h"
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "Render/API/IWindow.h"
 
struct TopDownCameraScript : Script {
    float speed      = 1.0f;
    float zoomStep   = 0.1f;     // part of the height, per step of the wheel
    float zoomSpeed  = 1.5f;     // the same for the stick, per second fully pushed
    float turnStep   = 0.3f;     // degrees per pixel of mouse drag. Negative turns the other way
    float turnSpeed  = 120.0f;   // the same for the stick, degrees per second fully pushed
    float minHeight  = 5.0f;
    float maxHeight  = 200.0f;
    CameraComponent* camera = nullptr;
 
    void fields(Fields& f) override {
        f.add("speed", speed);
        f.add("zoomStep", zoomStep);
        f.add("zoomSpeed", zoomSpeed);
        f.add("turnStep", turnStep);
        f.add("turnSpeed", turnSpeed);
        f.add("minHeight", minHeight);
        f.add("maxHeight", maxHeight);
    }
 
    void start() override {
        world().lockCursor = false;   // the mouse is needed to point at things
        if (object()) camera = object()->getComponent<CameraComponent>();
        if (!camera || !camera->orthographic) std::cerr << "[TopDownCamera] needs an orthographic Camera on the same object\n";
    }
 
    // turn and zoom share a stick, and a thumb never pushes perfectly straight
    // squared, the little that goes to the other axis almost disappears, and a full push is still 1
    static float soften(float stick) { return stick * std::abs(stick); }
 
    void tick(float dt) override {
        if (!camera) return;
        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        glm::vec3& position = object()->transform.position;
        Transform3D& transform = object()->transform;
 
        // the mouse and the wheel give a distance, so no dt. The stick gives how hard it's pushed, so dt
        const float turn = input().value("CameraTurn") * turnStep
                         + soften(input().value("CameraTurnStick")) * turnSpeed * dt;

        // turns around the spot on the ground in the middle of the picture, so that spot stays where it is
        const glm::vec3 forward = transform.forward();
        if (forward.y < -0.01f) {   // or else it doesn't look at the ground, then it turns on its own spot
            const glm::vec3 middle = position + forward * (-position.y / forward.y);   // where it looks at height 0
            position = middle + glm::angleAxis(glm::radians(-turn), worldUp) * (position - middle);
        }
        // y turns around the world's up, so the camera keeps looking down. Minus: right turns it clockwise seen from above
        transform.rotation.y -= turn;
 
        camera->height -= input().value("CameraZoom") * zoomStep * camera->height;
        camera->height *= std::exp(-soften(input().value("CameraZoomStick")) * zoomSpeed * dt);
        camera->height  = glm::clamp(camera->height, minHeight, maxHeight);
 
        // where right and up on the screen are on the ground. Before any turn: +X and -Z
        const glm::vec3 right = transform.right();
        const glm::vec3 up    = glm::cross(worldUp, right);
 
        // the ground follows the mouse, so the camera goes the other way. No dt: the mouse already gives a distance
        const float unitsPerPixel = camera->height / (float)glm::max(Engine::instance().window().height(), 1);
        position -= (right * input().value("CameraDragX") + up * input().value("CameraDragY")) * unitsPerPixel;
 
        glm::vec3 move = right * (input().value("CameraRight") - input().value("CameraLeft"))
                       + up    * (input().value("CameraUp")    - input().value("CameraDown"));
        if (glm::length(move) > 1.0f) move = glm::normalize(move);   // two keys together must not be faster than one
        position += move * speed * camera->height * dt;
    }
};
 
REGISTER_COMPONENT(TopDownCameraScript, "TopDownCamera");
 