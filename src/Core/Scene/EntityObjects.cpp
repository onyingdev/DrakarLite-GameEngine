#include "Core/Scene/EntityObjects.h"

#include <algorithm>
#include "Components/MeshComponent.h"

std::unique_ptr<EntityObjects> EntityObjects::makeLive() const
{
    auto live = std::make_unique<EntityObjects>();
    copyTo(*live);
    live->transform = transform;
    live->reserve   = reserve;
    live->entities.reserve(std::max(reserve, 0));
    return live;
}

void EntityObjects::start() { startSelf(); }

void EntityObjects::update(float dt)
{
    updateSelf(dt);   // the scripts give the orders, one after the other. They may create and destroy

    // the simple work, on all processor cores
    entities.eachParallel<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
        place.position += velocity.value * dt;
    });
    entities.eachParallel<Spin, Place>([&](Entity, Spin& spin, Place& place) {
        place.rotation = glm::normalize(glm::angleAxis(glm::radians(spin.speed * dt), spin.axis) * place.rotation);
    });

    entities.flush();
}

void pushEntitiesApart(const std::vector<std::unique_ptr<EntityObjects>>& pools)
{
    struct Circle {
        Place* place;
        glm::mat4 pool;        // where its EntityObjects is in the scene
        glm::vec2 position;    // x and z in the scene, so different pools can be compared
        glm::vec2 before;
        float radius;
        float left() const { return position.x - radius; }
    };
    std::vector<Circle> circles;
    for (const auto& pool : pools) {
        const glm::mat4 matrix = pool->transform.matrix();
        pool->entities.each<Solid, Place>([&](Entity, Solid& solid, Place& place) {
            const glm::vec3 position = glm::vec3(matrix * glm::vec4(place.position, 1.0f));
            const glm::vec2 ground(position.x, position.z);
            circles.push_back({ &place, matrix, ground, ground, solid.radius });
        });
    }

    // more than once, because getting out of one can push it into another. Done as soon as nothing pushes anymore
    bool pushed = true;
    for (int round = 0; round < 4 && pushed; round++) {
        pushed = false;

        // sorted from left to right: once one starts after this one ends, all the others do too. So far away ones are never compared
        std::sort(circles.begin(), circles.end(), [](const Circle& a, const Circle& b) { return a.left() < b.left(); });

        for (size_t i = 0; i < circles.size(); i++)
            for (size_t j = i + 1; j < circles.size() && circles[j].left() < circles[i].position.x + circles[i].radius; j++) {
                Circle& a = circles[i];
                Circle& b = circles[j];
                const glm::vec2 way  = b.position - a.position;
                const float distance = glm::length(way);
                const float overlap  = a.radius + b.radius - distance;
                if (overlap <= 0.001f) continue;

                const glm::vec2 direction = distance > 0.0001f ? way / distance : glm::vec2(1.0f, 0.0f);   // on the same spot any way is good
                a.position -= direction * overlap * 0.5f;   // both go half of the way
                b.position += direction * overlap * 0.5f;
                pushed = true;
            }
    }

    for (const Circle& circle : circles) {
        const glm::vec2 moved = circle.position - circle.before;
        if (moved == glm::vec2(0.0f)) continue;
        circle.place->position += glm::inverse(glm::mat3(circle.pool)) * glm::vec3(moved.x, 0.0f, moved.y);   // a Place is relative to its pool
    }
}

void EntityObjects::draw(const glm::mat4& parentWorld, IShader& shader)
{
    const auto* mesh = getComponent<MeshComponent>();
    if (!mesh || !mesh->model) return;

    // first list the ones that are awake, so every thread knows where its matrices go
    std::vector<const Place*> places;
    places.reserve(entities.count());
    entities.each<Place>([&](Entity, Place& place) { places.push_back(&place); });
    if (places.empty()) return;

    const glm::mat4 world = parentWorld * transform.matrix();
    std::vector<glm::mat4> matrices(places.size());
    parallelFor((int)places.size(), [&](int i) {
        const Place& place = *places[i];
        const glm::mat4 matrix = world * glm::translate(glm::mat4(1.0f), place.position) * glm::mat4_cast(place.rotation);
        matrices[i] = glm::scale(matrix, place.scale);
    });

    shader.setBool("instanced", true);
    mesh->model->DrawInstanced(matrices);
    shader.setBool("instanced", false);   // everything else uses the same shader
}
