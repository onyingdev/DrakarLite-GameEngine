#include "scripts/MC-village-demo/VillagerManager.h"

#include <iostream>
#include "Core/Scene/ComponentTypes.h"
#include "scripts/MC-village-demo/BarrierManager.h"
#include "scripts/MC-village-demo/Knockback.h"

void VillagerManager::fields(Fields& f) {
    f.add("count", count);
    f.add("roamRadius", roamRadius);
    f.add("walkSpeed", walkSpeed);
    f.add("runSpeed", runSpeed);
    f.add("runTime", runTime);
    f.add("health", health);
    f.add("healing", healing);
    f.add("seeDistance", seeDistance);
    f.add("calmDistance", calmDistance);
    f.add("fleeAngle", fleeAngle);
    f.add("alarmTime", alarmTime);
    f.add("mapSize", mapSize);
}

void VillagerManager::start() {
    if (!pool()) return;
    zombies = findPool(world().active(), "zombies");
    if (!zombies) std::cerr << "[VillagerManager] the scene has no entities called \"zombies\"\n";
    const EntityObjects* barriers = findPool(world().active(), "barriers");
    if (barriers) builder = barriers->getComponent<BarrierManager>();
    reset();
}

void VillagerManager::reset() {
    if (!pool()) return;
    Entities& entities = pool()->entities;
    removeAll(entities);
    alarmLeft = 0.0f;
    for (int i = 0; i < count; i++) {
        const Entity person = entities.tryCreate();
        if (!entities.alive(person)) break;   // the pool is full, see reserve in the scene file

        Place place;
        place.position   = randomPoint(center, roamRadius);
        place.position.y = 0.9f;                          // half its height, so the feet are on the ground
        //place.scale      = glm::vec3(0.3f, 0.9f, 0.3f);   // the cube is 2 wide, so this is 0.6 wide and 1.8 tall
        entities.add(person, place);

        Solid solid;
        solid.radius = 0.4f;   // from its middle almost to a corner of the box
        entities.add(person, solid);

        entities.add(person, newHealth(health));
        entities.add(person, Knockback{});
        entities.add(person, newRoaming(center, roamRadius));
        entities.add(person, newPath(builder, *pool()));

        // the spots make a spiral, like the seeds of a sunflower: everyone about 1 meter apart, for any count
        const float angle    = (float)i * 2.4f;
        const float distance = std::sqrt((float)i + 0.5f) * 0.6f;
        Villager villager;
        villager.spot = center + glm::vec3(std::cos(angle) * distance, 0.0f, std::sin(angle) * distance);
        entities.add(person, villager);
    }
}

void VillagerManager::tick(float dt) {
    if (!pool() || !zombies) return;
    alarmLeft -= dt;

    // a Place is relative to its own EntityObjects, and the two can stand on different spots
    const glm::vec3 offset = zombies->transform.position - pool()->transform.position;

    nearbyZombies.update(zombies->entities, 2.0f);

    Entities& entities = pool()->entities;
    entities.each<Villager, Health, Roaming, Path, Place>([&](Entity person, Villager& villager, Health& life, Roaming& roaming, Path& path, Place& place) {
        if (life.current <= 0.0f) {
            //std::cout << "[Village] a villager died\n";
            entities.destroy(person);
            return;
        }
        life.current   = glm::min(life.current + healing * dt, life.max);
        life.sinceHit += dt;

        const Entity nearest = nearbyZombies.findNearest(place.position - offset, calmDistance);
        const Place* zombie  = zombies->entities.get<Place>(nearest);   // null when none is within calmDistance
        if (zombie) {
            const glm::vec3 enemy = zombie->position + offset;
            if (groundDistance(place.position, enemy) < seeDistance) villager.fleeing = true;

            if (villager.fleeing) {
                alarmLeft = alarmTime;

                const glm::vec3 away = place.position - enemy;
                glm::vec3 target = place.position + zigzagWay(villager.zigzag, away, fleeAngle, dt);
                target.x = glm::clamp(target.x, center.x - mapSize, center.x + mapSize);
                target.z = glm::clamp(target.z, center.z - mapSize, center.z + mapSize);
                walkTo(place, path, target, life.sinceHit < runTime ? runSpeed : walkSpeed, dt);
                return;
            }
        } else {
            villager.fleeing = false;
        }

        if (alarmLeft > 0.0f) {
            walkTo(place, path, villager.spot, walkSpeed, dt, 0.1f);
            return;
        }

        roam(roaming, place, path, center, roamRadius, walkSpeed, dt);
    });
}

REGISTER_COMPONENT(VillagerManager, "VillagerManager");
