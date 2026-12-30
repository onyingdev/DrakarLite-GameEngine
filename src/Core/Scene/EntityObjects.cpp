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
