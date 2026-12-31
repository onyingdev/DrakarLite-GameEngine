#include "Components/CameraComponent.h"
#include "Core/Scene/ComponentTypes.h"

glm::mat4 CameraComponent::view(const glm::mat4& world) const
{
    // the columns of the matrix are the object's right, up, back and position
    // lookAt only uses the directions, so a scaled parent doesn't zoom the picture
    const glm::vec3 position = glm::vec3(world[3]);
    const glm::vec3 forward  = -glm::vec3(world[2]);
    const glm::vec3 up       = glm::vec3(world[1]);
    return glm::lookAt(position, position + forward, up);
}

glm::mat4 CameraComponent::projection(float aspect) const
{
    if (orthographic) {
        const float y = height * 0.5f;
        const float x = y * aspect;
        return glm::ortho(-x, x, -y, y, nearPlane, farPlane);
    }
    return glm::perspective(glm::radians(fov), aspect, nearPlane, farPlane);
}

// same walk as GameObject::draw, so the camera ends up exactly where a model on that object would
static void searchObject(const GameObject& object, const glm::mat4& parent, FoundCamera& found)
{
    const glm::mat4 world = parent * object.transform.matrix();

    if (const auto* camera = object.getComponent<CameraComponent>()) {
        if (!found.camera || (camera->main && !found.camera->main))
            found = { camera, world };
    }

    if (object.source) searchObject(*object.source, world, found);
    for (const auto& child : object.children) searchObject(*child, world, found);
    if (object.scene) {
        for (const auto& child : object.scene->gameObjects) searchObject(*child, world, found);
    }
}

FoundCamera findCamera(const Scene& scene)
{
    FoundCamera found;
    for (const auto& object : scene.gameObjects) searchObject(*object, glm::mat4(1.0f), found);
    return found;
}

REGISTER_COMPONENT(CameraComponent, "Camera");
