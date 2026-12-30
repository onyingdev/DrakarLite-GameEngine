#include "Components/ColliderComponent.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include "Core/engine.h"
#include "Core/Scene/ComponentTypes.h"

void ColliderComponent::move(glm::vec3 way) {
    onGround   = false;
    hitCeiling = false;
    auto* object = dynamic_cast<GameObject*>(owner);
    const World& game = Engine::instance().world();
    if (!object || !game.live || shape->kind() == ShapeKind::Plane) return;

    // everything it could run into. Canvas objects aren't in here: what they show has its own place, not in the level
    std::vector<ColliderComponent*> others;
    findComponents(game.live->gameObjects, others, object);

    struct Solid {
        const ColliderShape* shape;
        ShapePose pose;
        Bounds bounds;
    };
    std::vector<Solid> solids;
    solids.reserve(others.size());
    for (const ColliderComponent* other : others) {
        const ShapePose place = other->pose();
        solids.push_back({ other->shape.get(), place, other->shape->worldBounds(place) });
    }

    ShapePose me = pose();
    const glm::vec3 before = me.position;

    // in steps of at most a quarter of its own size, so a fast one can't jump through a wall
    const float stepSize = std::max(shape->reach(me) * 0.5f, 0.01f);
    const int steps = (int)glm::clamp(std::ceil(glm::length(way) / stepSize), 1.0f, 100.0f);

    for (int step = 0; step < steps; step++) {
        me.position += way / (float)steps;
        Bounds bounds = shape->worldBounds(me);

        // more than once, because getting out of one can push it into another. Done as soon as nothing pushes anymore
        bool pushed = true;
        for (int round = 0; round < 4 && pushed; round++) {
            pushed = false;
            for (const Solid& solid : solids) {
                if (!bounds.touches(solid.bounds)) continue;   // almost all of them stop here, before the expensive maths
                const Contact contact = shape->collide(*solid.shape, me, solid.pose);
                if (!contact.hit) continue;

                glm::vec3 push = -contact.normal * contact.penetration;   // the shortest way out
                const float up = -contact.normal.y;   // 1 = a flat floor, 0 = a wall, -1 = a ceiling
                if (up > 0.7f) {
                    push = glm::vec3(0.0f, contact.penetration / up, 0.0f);   // straight up, or it would slowly slide down ramps
                    onGround = true;
                }
                if (up < -0.7f) hitCeiling = true;
                me.position += push;
                bounds = shape->worldBounds(me);
                pushed = true;
            }
        }
    }

    glm::vec3 moved = me.position - before;
    if (object->parent) moved = glm::inverse(glm::mat3(object->parent->worldMatrix())) * moved;   // the transform is relative to the parent
    object->transform.position += moved;
}

REGISTER_COMPONENT(ColliderComponent, "Collider");
