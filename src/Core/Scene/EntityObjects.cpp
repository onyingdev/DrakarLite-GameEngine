#include "Core/Scene/EntityObjects.h"

#include <algorithm>
#include "Components/MeshComponent.h"
#include "Core/GroundGrid.h"

std::unique_ptr<EntityObjects> EntityObjects::makeLive(Scene* in) const
{
    auto live = std::make_unique<EntityObjects>();
    copyTo(*live);
    live->inScene   = in;
    live->transform = transform;
    live->reserve   = reserve;
    live->entities.reserve(std::max(reserve, 0));
    return live;
}

void EntityObjects::start() { startSelf(); }

void EntityObjects::update(float dt)
{
    updateSelf(dt);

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
        glm::mat4 pool;
        glm::vec2 position;
        glm::vec2 before;
        float radius;
        float weight;
    };
    struct Box {
        glm::vec2 position;
        glm::vec2 right;
        glm::vec2 front;
        glm::vec2 halfSize;
    };
    std::vector<Box> boxes;
    std::vector<Circle> circles;
    float biggest = 0.0f;
    for (const auto& pool : pools) {
        const glm::mat4 matrix = pool->transform.matrix();
        pool->entities.each<Solid, Place>([&](Entity, Solid& solid, Place& place) {
            const glm::vec3 position = glm::vec3(matrix * glm::vec4(place.position, 1.0f));
            const glm::vec2 ground(position.x, position.z);
            circles.push_back({ &place, matrix, ground, ground, solid.radius, solid.weight });
            biggest = std::max(biggest, solid.radius);
        });
        pool->entities.each<SolidBox, Place>([&](Entity, SolidBox& box, Place& place) {
            const glm::vec3 middle   = place.position + place.rotation * glm::vec3(box.center.x, 0.0f, box.center.y);
            const glm::vec3 position = glm::vec3(matrix * glm::vec4(middle, 1.0f));
            const glm::vec3 right    = glm::mat3(matrix) * (place.rotation * glm::vec3(1.0f, 0.0f, 0.0f));
            const glm::vec3 front    = glm::mat3(matrix) * (place.rotation * glm::vec3(0.0f, 0.0f, 1.0f));
            boxes.push_back({ glm::vec2(position.x, position.z), glm::normalize(glm::vec2(right.x, right.z)),
                              glm::normalize(glm::vec2(front.x, front.z)), box.halfSize });
        });
    }

    GroundGrid grid;
    std::vector<glm::vec2> points(circles.size());

    bool pushed = true;
    for (int round = 0; round < 4 && pushed; round++) {
        pushed = false;

        for (size_t i = 0; i < circles.size(); i++) points[i] = circles[i].position;
        grid.build(points, biggest * 2.0f);

        for (int i = 0; i < (int)circles.size(); i++)
            grid.eachNear(points[i], circles[i].radius + biggest, [&](int j) {
                if (j <= i) return;
                Circle& a = circles[i];
                Circle& b = circles[j];
                const glm::vec2 way  = b.position - a.position;
                const float distance = glm::length(way);
                const float overlap  = a.radius + b.radius - distance;
                if (overlap <= 0.001f) return;

                const glm::vec2 direction = distance > 0.0001f ? way / distance : glm::vec2(1.0f, 0.0f);
                const float share = b.weight / (a.weight + b.weight);
                a.position -= direction * overlap * share;
                b.position += direction * overlap * (1.0f - share);
                pushed = true;
            });

        for (const Box& box : boxes)
            grid.eachNear(box.position, glm::length(box.halfSize) + biggest, [&](int i) {
                Circle& circle = circles[i];
                const glm::vec2 way = circle.position - box.position;
                const glm::vec2 local(glm::dot(way, box.right), glm::dot(way, box.front));
                const glm::vec2 out  = local - glm::clamp(local, -box.halfSize, box.halfSize);
                const float distance = glm::length(out);

                glm::vec2 push(0.0f);
                if (distance > 0.0001f) {
                    if (distance >= circle.radius - 0.001f) return;
                    push = out / distance * (circle.radius - distance);
                } else {
                    const glm::vec2 room = box.halfSize - glm::abs(local);
                    if (room.x < room.y) push.x = (local.x < 0.0f ? -1.0f : 1.0f) * (room.x + circle.radius);
                    else                 push.y = (local.y < 0.0f ? -1.0f : 1.0f) * (room.y + circle.radius);
                }
                circle.position += box.right * push.x + box.front * push.y;
                pushed = true;
            });
    }

    for (const Circle& circle : circles) {
        const glm::vec2 moved = circle.position - circle.before;
        if (moved == glm::vec2(0.0f)) continue;
        circle.place->position += glm::inverse(glm::mat3(circle.pool)) * glm::vec3(moved.x, 0.0f, moved.y);
    }
}

void EntityObjects::draw(const glm::mat4& parentWorld, IShader& shader)
{
    const auto* mesh = getComponent<MeshComponent>();
    if (!mesh || !mesh->model) return;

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

    const IShader& used = mesh->startShader(shader);
    used.setBool("instanced", true);
    mesh->model->DrawInstanced(matrices);
    used.setBool("instanced", false);
    if (&used != &shader) shader.use();
}
