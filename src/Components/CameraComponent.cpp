#include "Components/CameraComponent.h"

glm::mat4 CameraComponent::view(const glm::mat4& world) const
{
    // the columns of the matrix are the item's right, up, back and position
    // lookAt only uses the directions, so a scaled parent doesn't zoom the picture
    const glm::vec3 position = glm::vec3(world[3]);
    const glm::vec3 forward  = -glm::vec3(world[2]);
    const glm::vec3 up       = glm::vec3(world[1]);
    return glm::lookAt(position, position + forward, up);
}

glm::mat4 CameraComponent::projection(float aspect) const
{
    return glm::perspective(glm::radians(fov), aspect, nearPlane, farPlane);
}

// same walk as GameItem::draw, so the camera ends up exactly where a model on that item would
static void searchItems(const std::vector<std::unique_ptr<GameItem>>& items, const glm::mat4& parent, FoundCamera& found)
{
    for (const auto& item : items) {
        const glm::mat4 world = parent * item->transform.matrix();

        if (const auto* camera = item->getComponent<CameraComponent>()) {
            if (!found.camera || (camera->main && !found.camera->main))
                found = { camera, world };
        }

        searchItems(item->children, world, found);
        if (item->scene) searchItems(item->scene->gameItems, world, found);
    }
}

FoundCamera findCamera(const Scene& scene)
{
    FoundCamera found;
    searchItems(scene.gameItems, glm::mat4(1.0f), found);
    return found;
}
