#pragma once

#include <cmath>
#include <limits>
#include <random>
#include <string>
#include "Core/engine.h"
#include "Core/GroundGrid.h"
#include "Core/Scene/Scene.h"
#include "scripts/MC-village-demo/Pathfinding.h"

// one for the whole demo, different on every run
inline std::mt19937 randomNumbers{ std::random_device{}() };

inline float randomBetween(float low, float high) {
    return std::uniform_real_distribution<float>(low, high)(randomNumbers);
}

// somewhere on the ground, at most radius away from the center
inline glm::vec3 randomPoint(const glm::vec3& center, float radius) {
    const float angle    = randomBetween(0.0f, 6.2832f);
    const float distance = std::sqrt(randomBetween(0.0f, 1.0f)) * radius; // without sqrt most end up in the middle
    return center + glm::vec3(std::cos(angle) * distance, 0.0f, std::sin(angle) * distance);
}

// how far apart two positions are when height doesn't count. A golem's middle is higher than a zombie's
inline float groundDistance(const glm::vec3& a, const glm::vec3& b) {
    return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
}

// where the mouse points on the ground, at height 0. False when it doesn't point at the ground, then point stays the same
inline bool mouseOnGround(glm::vec3& point) {
    const MouseRay ray = Engine::instance().mouseRay();
    if (!ray.valid || ray.direction.y > -0.001f) return false;   // looks at the sky or the horizon
    const float distance = -ray.from.y / ray.direction.y;        // how far along the ray it reaches height 0
    if (distance < 0.0f) return false;                           // the camera is under the ground
    point = ray.from + ray.direction * distance;
    return true;
}

// turns to face the target, without looking up or down
inline void turnTo(Place& place, const glm::vec3& target) {
    const glm::vec3 way = target - place.position;
    place.rotation = glm::angleAxis(std::atan2(way.x, way.z), glm::vec3(0.0f, 1.0f, 0.0f));
}

// one step towards the target, around everything that's in the way, and looks where it walks. True when it's there
// closeEnough = how far from the target it may stop, in meters
inline bool walkTo(Place& place, Path& path, const glm::vec3& target, float speed, float dt, float closeEnough = 0.0f) {
    const float step = speed * dt;
    if (groundDistance(place.position, target) <= glm::max(step, closeEnough)) return true;

    const glm::vec3 next = path.nextPoint(place.position, target, dt);
    glm::vec3 way = next - place.position;
    way.y = 0.0f;
    const float distance = glm::length(way);
    if (distance < 0.0001f) return false;   // no way to get closer

    turnTo(place, next);
    place.position += way / distance * glm::min(step, distance);
    return false;
}

struct Zigzag {
    float turn = 0.0f;   // radians to the side right now, 0 = straight on
    float time = 0.0f;   // seconds until it picks another turn
};

// turns a direction up to maxAngle degrees to a random side, and picks a new side every 0.5 to 1.5 seconds
// call it every frame. Below 90 degrees it still gets closer to where it was going
inline glm::vec3 zigzagWay(Zigzag& zigzag, const glm::vec3& way, float maxAngle, float dt) {
    zigzag.time -= dt;
    if (zigzag.time <= 0.0f) {
        zigzag.turn = glm::radians(randomBetween(-maxAngle, maxAngle));
        zigzag.time = randomBetween(0.5f, 1.5f);
    }
    return glm::angleAxis(zigzag.turn, glm::vec3(0.0f, 1.0f, 0.0f)) * way;
}

// the EntityObjects with this name in the scene file, or null
//   EntityObjects* villagers = findPool(world().active(), "villagers");
inline EntityObjects* findPool(const Scene& scene, const std::string& name) {
    for (const auto& pool : scene.entityObjects)
        if (pool->name == name) return pool.get();
    return nullptr;
}

// removes everyone right away. Not inside each: the lists change
inline void removeAll(Entities& entities) {
    entities.each<Place>([&](Entity entity, Place&) { entities.destroy(entity); });
    entities.flush();
}

// the entity closest to a position, looks at all of them. When there is nobody you get one that isn't alive
inline Entity findNearest(Entities& entities, const glm::vec3& position) {
    Entity nearest;
    float shortest = std::numeric_limits<float>::infinity();
    entities.each<Place>([&](Entity entity, Place& place) {
        const float distance = glm::distance(place.position, position);
        if (distance >= shortest) return;
        shortest = distance;
        nearest  = entity;
    });
    return nearest;
}

// to find who is close when many ask in the same frame. Much faster than findNearest, but only up to a distance
//   nearby.update(zombies->entities, 2.0f);   // once per frame, before asking
//   const Entity zombie = nearby.findNearest(position, 7.0f);
struct NearbyEntities {
    std::vector<Entity> entities;
    std::vector<glm::vec2> points;   // points[i] is where entities[i] is on the ground
    GroundGrid grid;

    void update(Entities& all, float cellSize) {
        entities.clear();
        points.clear();
        all.each<Place>([&](Entity entity, Place& place) {
            entities.push_back(entity);
            points.push_back(glm::vec2(place.position.x, place.position.z));
        });
        grid.build(points, cellSize);
    }

    // when nobody is within maxDistance you get one that isn't alive
    Entity findNearest(const glm::vec3& position, float maxDistance) const {
        const glm::vec2 here(position.x, position.z);

        // looks close by first, and twice as far as long as there is nobody
        float reach = glm::min(grid.cellSize, maxDistance);
        while (true) {
            Entity nearest;
            float shortest = reach;
            grid.eachNear(here, reach, [&](int i) {
                const float distance = glm::distance(points[i], here);
                if (distance > shortest) return;
                shortest = distance;
                nearest  = entities[i];
            });
            if (nearest != Entity{} || reach >= maxDistance) return nearest;
            reach = glm::min(reach * 2.0f, maxDistance);
        }
    }
};

// the area an entity hits, a box on the ground that turns with it. Give one to every entity that hits more than one at a time
// not the engine's HurtBox component: that one is for GameObjects, and here every entity needs its own
struct EntityHurtBox {
    float width  = 2.0f;   // left to right, the entity is in the middle
    float length = 2.0f;   // from the middle of the entity to the front

    // height doesn't count
    bool contains(const Place& me, const glm::vec3& point) const {
        const glm::vec3 local = glm::inverse(me.rotation) * (point - me.position);   // as the entity sees it: z is how far in front
        return std::abs(local.x) <= width * 0.5f && local.z >= 0.0f && local.z <= length;
    }
};

// whoever hits lowers current and sets sinceHit to 0. The manager of the one that was hit removes it when it's dead
struct Health {
    float current  = 1.0f;
    float max      = 1.0f;
    float sinceHit = 1000.0f;   // seconds since the last hit, a long time ago when it never happened
};

inline Health newHealth(float max) {
    Health health;
    health.current = max;
    health.max     = max;
    return health;
}

struct Roaming {
    glm::vec3 target{0.0f};   // where it's walking to
    float wait = 0.0f;        // seconds to stand still once it's there
    float walked = 0.0f;      // seconds it's already on its way
};

inline Roaming newRoaming(const glm::vec3& center, float radius) {
    Roaming roaming;
    roaming.target = randomPoint(center, radius);
    roaming.wait   = randomBetween(1.0f, 3.0f);
    return roaming;
}

// call it every frame: walks to a random point around the center, stands still for a moment, then picks the next one
inline void roam(Roaming& roaming, Place& place, Path& path, const glm::vec3& center, float radius, float speed, float dt) {
    // within 1 meter is fine: somebody else can be standing on the exact spot, and then it would push forever
    if (!walkTo(place, path, roaming.target, speed, dt, 1.0f)) {
        roaming.walked += dt;
        if (roaming.walked > 10.0f) roaming = newRoaming(center, radius);   // it can be a spot nobody can reach, then it goes somewhere else
        return;
    }

    roaming.wait -= dt;
    if (roaming.wait <= 0.0f) roaming = newRoaming(center, radius);
}
