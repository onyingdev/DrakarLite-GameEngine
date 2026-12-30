#pragma once

#include "Core/Scene/Scene.h"

// the lens. Where it stands and where it looks come from its object's transform
// like in OpenGL, a camera with no rotation looks towards -Z
struct CameraComponent : Component {
    float fov       = 45.0f;    // degrees, top to bottom
    float nearPlane = 0.1f;     // closer than this isn't drawn
    float farPlane  = 100.0f;   // farther than this isn't drawn
    bool  main      = false;    // wins over the other cameras in the scene
    bool  orthographic = false;   // no depth: far things look as big as near ones
    float height       = 10.0f;   // orthographic only: how much of the world fits top to bottom

    void fields(Fields& f) override {
        f.add("fov", fov);
        f.add("nearPlane", nearPlane);
        f.add("farPlane", farPlane);
        f.add("main", main);
        f.add("orthographic", orthographic);
        f.add("height", height);
    }

    // world = where the camera is, its parents included
    glm::mat4 view(const glm::mat4& world) const;
    glm::mat4 projection(float aspect) const;
};

// a camera and where it is in the world
struct FoundCamera {
    const CameraComponent* camera = nullptr;   // null = the scene has no camera
    glm::mat4 world{1.0f};
};

// looks through the scene's objects, their children and nested scenes: the first main camera, or else the first camera
FoundCamera findCamera(const Scene& scene);
