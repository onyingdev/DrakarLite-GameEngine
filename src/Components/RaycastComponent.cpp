#include "Components/RaycastComponent.h"

#include "Components/HurtBoxComponent.h"
#include "Core/Components/ScriptBase.h"
#include "Core/Scene/ComponentTypes.h"

ObjectHit raycast(const Scene& live, glm::vec3 from, glm::vec3 direction, float distance, const GameObject* ignore, int mask, bool hurtBoxes) {
    ObjectHit nearest;
    const float length = glm::length(direction);
    if (length < 0.000001f) return nearest;   // no direction, for example towards something at the same place
    direction /= length;

    std::vector<ShapeComponent*> shapes;   // colliders and hurt boxes
    findComponents(live.gameObjects, shapes, ignore);
    for (ShapeComponent* shape : shapes) {
        if (!(shape->layer & mask)) continue;
        if (!hurtBoxes && dynamic_cast<HurtBoxComponent*>(shape)) continue;
        const RayHit found = shape->shape->raycast(from, direction, shape->pose());
        if (!found.hit || found.distance > distance) continue;

        distance = found.distance;   // from now on only something closer counts
        nearest  = { static_cast<GameObject*>(shape->owner), shape, distance, from + direction * distance, found.normal };
    }
    return nearest;
}

RaycastComponent::~RaycastComponent() {
    if (hit.shape) std::erase(hit.shape->seenBy, this);
}

void RaycastComponent::fields(Fields& f) {
    f.add("offset", offset);
    f.add("direction", direction);
    f.add("distance", distance);
    f.add("mask", mask);
    f.add("hurtBoxes", hurtBoxes);
}

void updateRaycasts(const Scene& live) {
    std::vector<RaycastComponent*> rays;
    findComponents(live.gameObjects, rays);

    std::vector<GameObject*> before;   // what each one hit last time
    for (RaycastComponent* ray : rays) {
        before.push_back(ray->hit.object);
        if (ray->hit.shape) std::erase(ray->hit.shape->seenBy, ray);

        const auto* object = static_cast<const GameObject*>(ray->owner);
        const glm::mat4 world = object->worldMatrix();
        glm::mat3 axes(world);
        for (int i = 0; i < 3; i++) {   // without the scale, or a flat object would bend its ray
            const float length = glm::length(axes[i]);
            if (length > 0.0f) axes[i] /= length;
        }
        ray->hit = raycast(live, glm::vec3(world * glm::vec4(ray->offset, 1.0f)), axes * ray->direction,
                           ray->distance, object, ray->mask, ray->hurtBoxes);
        if (ray->hit.shape) ray->hit.shape->seenBy.push_back(ray);
    }

    // only now, so every script sees the same finished picture
    for (size_t i = 0; i < rays.size(); i++) {
        if (rays[i]->hit.object == before[i]) continue;
        for (const auto& component : rays[i]->owner->components) {
            const auto* script = dynamic_cast<const ScriptBase*>(component.get());
            if (script && !script->enabled) continue;
            if (before[i])           component->onRayExit(*rays[i], *before[i]);
            if (rays[i]->hit.object) component->onRayEnter(*rays[i]);
        }
    }
}

REGISTER_COMPONENT(RaycastComponent, "Raycast");
