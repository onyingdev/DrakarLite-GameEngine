#include "Components/ShapeComponent.h"

#include <iostream>
#include "Components/RaycastComponent.h"

// the names files and the inspector use, in the same order as ShapeKind
static const char* shapeNames[] = { "box", "obb", "sphere", "plane" };

ShapeComponent::~ShapeComponent() {
    for (RaycastComponent* ray : seenBy) ray->hit = {};   // nobody keeps a pointer to something that's gone
}

void ShapeComponent::fields(Fields& f) {
    const std::string current = shapeNames[(int)shape->kind()];
    std::string name = current;
    f.add("shape", name);

    // another shape: start with its default size, but at the same place
    if (name != current) {
        const glm::vec3 center = shape->center;
        unknownShape.clear();
        if (name == "box")         shape = std::make_unique<BoxShape>();
        else if (name == "obb")    shape = std::make_unique<OBBShape>();
        else if (name == "sphere") shape = std::make_unique<SphereShape>();
        else if (name == "plane")  shape = std::make_unique<PlaneShape>();
        else unknownShape = name;   // also while someone is still typing it in the inspector
        shape->center = center;
    }

    // only the values this shape has
    f.add("center", shape->center);
    if (auto* box = dynamic_cast<BoxShape*>(shape.get()))       f.add("halfExtents", box->halfExtents);
    if (auto* box = dynamic_cast<OBBShape*>(shape.get()))       f.add("halfExtents", box->halfExtents);
    if (auto* sphere = dynamic_cast<SphereShape*>(shape.get())) f.add("radius", sphere->radius);
    if (auto* plane = dynamic_cast<PlaneShape*>(shape.get())) {
        f.add("normal", plane->normal);
        f.add("infinite", plane->infinite);
        f.add("halfExtents", plane->halfExtents);
        f.add("oneSided", plane->oneSided);
    }
    f.add("layer", layer);
}

void ShapeComponent::start() {
    if (!unknownShape.empty())
        std::cerr << "[Shapes] \"" << owner->name << "\": there is no shape \"" << unknownShape << "\", only box, obb, sphere and plane\n";
}

ShapePose ShapeComponent::pose() const {
    const glm::mat4 world = static_cast<const GameObject*>(owner)->worldMatrix();
    ShapePose result;
    result.position = glm::vec3(world * glm::vec4(shape->center, 1.0f));

    // the first three columns are the object's own directions, as long as its scale
    for (int i = 0; i < 3; i++) {
        const glm::vec3 direction(world[i]);
        result.scale[i] = glm::length(direction);
        if (result.scale[i] > 0.0f) result.axes[i] = direction / result.scale[i];
    }
    return result;
}
