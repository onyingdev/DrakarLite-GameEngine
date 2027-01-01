#include "scripts/CubeSpawner.h"

#include <cmath>
#include <iostream>
#include "Core/Scene/ComponentTypes.h"

// the cubes fly around in this box, with the EntityObjects in the middle
static const glm::vec3 boxHalf(35.0f, 20.0f, 25.0f);

void CubeSpawner::handOut(Entity cube) {
    std::uniform_real_distribution<float> range(-1.0f, 1.0f);

    // one line each: inside glm::vec3( , , ) the compiler may pick the order, so Windows and Linux could differ
    glm::vec3 position, velocity, axis;
    for (int a = 0; a < 3; a++) position[a] = range(random) * boxHalf[a];
    for (int a = 0; a < 3; a++) velocity[a] = range(random) * 5.0f;
    for (int a = 0; a < 3; a++) axis[a]     = range(random);
    axis.y += 2.0f;   // never zero, so it can be normalized

    Entities& entities = pool()->entities;

    Place place;
    place.position = position;
    place.scale    = glm::vec3(0.2f);
    entities.add(cube, place);

    entities.add(cube, Velocity{ velocity });
    if (cube.index % 2 == 0) entities.add(cube, Spin{ glm::normalize(axis), 90.0f });   // only half of them spin
}

void CubeSpawner::start() {
    if (!pool()) {
        std::cerr << "[CubeSpawner] \"" << owner->name << "\" isn't an EntityObjects, it goes under entities: in the scene file\n";
        return;
    }
    for (int i = 0; i < count; i++) handOut(pool()->entities.create());
}

void CubeSpawner::tick(float /*dt*/) {
    if (!pool()) return;
    Entities& entities = pool()->entities;

    if (input().pressed("MoreCubes"))
        for (int i = 0; i < 1000; i++) handOut(entities.create());

    // the same, but stops when the reserved room is full
    if (input().pressed("TryMoreCubes")) {
        for (int i = 0; i < 1000; i++) {
            const Entity cube = entities.tryCreate();
            if (!entities.alive(cube)) break;
            handOut(cube);
        }
    }

    int left = 1000;
    if (input().pressed("FewerCubes"))
        entities.each<Place>([&](Entity cube, Place&) { if (left-- > 0) entities.destroy(cube); });

    left = 1000;
    if (input().pressed("SleepCubes")) {
        entities.each<Place>([&](Entity cube, Place&) {
            if (left-- <= 0) return;
            entities.sleep(cube);
            sleeping.push_back(cube);
        });
    }
    if (input().pressed("WakeCubes")) {
        for (Entity cube : sleeping) entities.wake(cube);
        sleeping.clear();
    }

    // turns around at the walls of the box
    entities.eachParallel<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
        for (int a = 0; a < 3; a++)
            if (std::abs(place.position[a]) > boxHalf[a] && place.position[a] * velocity.value[a] > 0.0f)   // outside and still leaving
                velocity.value[a] = -velocity.value[a];
    });
}

REGISTER_COMPONENT(CubeSpawner, "CubeSpawner");
