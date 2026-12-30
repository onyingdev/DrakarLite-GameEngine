#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Core/Collision.h"
#include "Core/Scene/Component.h"
#include "Core/Scene/Scene.h"

struct RaycastComponent;

// what Collider and HurtBox have in common: a shape that follows its object's position, rotation and scale. Not used by itself
//   { shape: box, halfExtents: [1, 1, 1] }     never turns, even if the object does
//   { shape: obb, halfExtents: [1, 1, 1] }     a box that turns with the object
//   { shape: sphere, radius: 1 }
//   { shape: plane, normal: [0, 1, 0], oneSided: false }      the ground, without edges
//   { shape: plane, infinite: false, halfExtents: [2, 3] }    a sheet. Only its front is solid
// every shape also has a center. In a script: collider->shape = std::make_unique<SphereShape>(1.0f);
struct ShapeComponent : Component {
    std::unique_ptr<ColliderShape> shape = std::make_unique<BoxShape>();   // never empty

    // what it is. Every bit is one group: 1, 2, 4, 8... and added together for more than one
    // a mask on a HurtBox or a Raycast says which ones it looks for. Walls stop everyone, whatever the layer
    int layer = 1;

    std::vector<RaycastComponent*> seenBy;   // rays that hit this right now. They look after it themselves

    ShapeComponent() = default;
    // play copies every component, and each copy needs a shape of its own
    ShapeComponent(const ShapeComponent& other) : Component(other), shape(other.shape->copy()), layer(other.layer), unknownShape(other.unknownShape) {}
    ~ShapeComponent() override;

    void fields(Fields& f) override;
    void start() override;

    // where the shape is right now. Only on a GameObject, and only while playing
    ShapePose pose() const;

private:
    std::string unknownShape;   // a name that doesn't exist, start() complains about it
};

// every T in these objects, their children and their nested scenes, but not on skip or anything under it
template<typename T>
void findComponents(const std::vector<std::unique_ptr<GameObject>>& objects, std::vector<T*>& found, const GameObject* skip = nullptr) {
    for (const auto& object : objects) {
        if (object.get() == skip) continue;
        for (const auto& component : object->components)
            if (T* one = dynamic_cast<T*>(component.get())) found.push_back(one);
        findComponents(object->children, found, skip);
        if (object->scene) findComponents(object->scene->gameObjects, found, skip);
    }
}
