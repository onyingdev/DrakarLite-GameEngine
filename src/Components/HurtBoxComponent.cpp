#include "Components/HurtBoxComponent.h"

#include <algorithm>
#include "Core/Components/ScriptBase.h"
#include "Core/Scene/ComponentTypes.h"

HurtBoxComponent::~HurtBoxComponent() {
    for (HurtBoxComponent* other : touching) std::erase(other->touching, this);   // nobody keeps a pointer to something that's gone
}

void HurtBoxComponent::fields(Fields& f) {
    ShapeComponent::fields(f);
    f.add("layer", layer);
    f.add("mask", mask);
}

static bool contains(const std::vector<HurtBoxComponent*>& boxes, const HurtBoxComponent* wanted) {
    return std::find(boxes.begin(), boxes.end(), wanted) != boxes.end();
}

// calls one of the onTrigger functions on everything the box's object has
static void tell(const HurtBoxComponent& box, HurtBoxComponent& other, void (Component::*what)(HurtBoxComponent&)) {
    for (const auto& component : box.owner->components) {
        const auto* script = dynamic_cast<const ScriptBase*>(component.get());
        if (script && !script->enabled) continue;
        (component.get()->*what)(other);
    }
}

void updateHurtBoxes(const Scene& live) {
    std::vector<HurtBoxComponent*> found;
    findShapes(live.gameObjects, found);

    struct Placed {
        HurtBoxComponent* box;
        ShapePose pose;
        Bounds bounds;
        std::vector<HurtBoxComponent*> before;   // what it touched last time
    };
    std::vector<Placed> boxes;
    for (HurtBoxComponent* box : found) {
        const ShapePose pose = box->pose();
        boxes.push_back({ box, pose, box->shape->worldBounds(pose), {} });
        boxes.back().before.swap(box->touching);
    }

    // sorted from left to right: once one starts after this one ends, all the others do too. So far away ones are never compared
    std::sort(boxes.begin(), boxes.end(), [](const Placed& a, const Placed& b) { return a.bounds.min.x < b.bounds.min.x; });

    for (size_t i = 0; i < boxes.size(); i++)
        for (size_t j = i + 1; j < boxes.size() && boxes[j].bounds.min.x <= boxes[i].bounds.max.x; j++) {
            const Placed& a = boxes[i];
            const Placed& b = boxes[j];
            if (!(a.box->layer & b.box->mask) || !(b.box->layer & a.box->mask)) continue;
            if (!a.bounds.touches(b.bounds)) continue;
            if (!a.box->shape->collide(*b.box->shape, a.pose, b.pose).hit) continue;
            a.box->touching.push_back(b.box);
            b.box->touching.push_back(a.box);
        }

    // only now, so every script sees the same finished picture
    for (const Placed& placed : boxes) {
        for (HurtBoxComponent* other : placed.box->touching)
            tell(*placed.box, *other, contains(placed.before, other) ? &Component::onTriggerStay : &Component::onTriggerEnter);
        for (HurtBoxComponent* other : placed.before)
            if (!contains(placed.box->touching, other)) tell(*placed.box, *other, &Component::onTriggerExit);
    }
}

REGISTER_COMPONENT(HurtBoxComponent, "HurtBox");
