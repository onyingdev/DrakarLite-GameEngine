#include "scripts/MC-village-demo/GolemManager.h"

#include <iostream>
#include "Core/Scene/ComponentTypes.h"
#include "scripts/MC-village-demo/BarrierManager.h"
#include "scripts/MC-village-demo/Knockback.h"

void GolemManager::fields(Fields& f) {
    f.add("count", count);
    f.add("startRadius", startRadius);
    f.add("walkSpeed", walkSpeed);
    f.add("roamRadius", roamRadius);
    f.add("seeDistance", seeDistance);
    f.add("attackRange", attackRange);
    f.add("hitWidth", hitWidth);
    f.add("hitLength", hitLength);
    f.add("health", health);
    f.add("damage", damage);
    f.add("hitsPerSecond", hitsPerSecond);
    f.add("resistance", resistance);
    f.add("knockback", knockback);
}

void GolemManager::start() {
    if (!pool()) return;
    zombies = findPool(world().active(), "zombies");
    if (!zombies) std::cerr << "[GolemManager] the scene has no entities called \"zombies\"\n";

    const EntityObjects* barriers = findPool(world().active(), "barriers");
    if (barriers) builder = barriers->getComponent<BarrierManager>();
    reset();
}

void GolemManager::reset() {
    if (!pool()) return;
    removeAll(pool()->entities);
    for (int i = 0; i < count; i++) {
        if (!makeGolem(randomPoint(glm::vec3(0.0f), startRadius))) break;
    }
}

bool GolemManager::makeGolem(const glm::vec3& position) {
    Entities& entities = pool()->entities;
    const Entity golem = entities.tryCreate();
    if (!entities.alive(golem)) return false;

    Place place;
    place.position   = position;
    place.position.y = 1.4f;                             // half its height, so the feet are on the ground
    //place.scale      = glm::vec3(0.45f, 1.4f, 0.45f);    // 0.9 wide and 2.8 tall
    entities.add(golem, place);

    Solid solid;
    solid.radius = 0.5f;    // with the radius of a zombie this has to stay below the zombie's attackRange, or it can't reach
    solid.weight = 20.0f;   // a villager or zombie can hardly move it
    entities.add(golem, solid);

    entities.add(golem, newHealth(health));

    Knockback thrown;
    thrown.resistance = resistance;
    entities.add(golem, thrown);

    entities.add(golem, newRoaming(glm::vec3(0.0f), roamRadius));
    entities.add(golem, newPath(builder, *pool()));
    entities.add(golem, Golem{});

    EntityHurtBox box;
    box.width  = hitWidth;
    box.length = hitLength;
    entities.add(golem, box);
    return true;
}

void GolemManager::tick(float dt) {
    if (!pool() || !zombies) return;
    if (dt <= 0.0f) return;   // paused, nobody gets hit

    // a click puts a new one on the ground, unless it places barriers now
    glm::vec3 clicked(0.0f);
    const bool building = builder && builder->placing;
    if (!building && input().pressed("PlaceGolem") && mouseOnGround(clicked)) {
        if (!makeGolem(clicked - pool()->transform.position)) std::cout << "[Village] no room for more golems\n";
    }

    // a Place is relative to its own EntityObjects, and the two can stand on different spots
    const glm::vec3 zombieOffset = zombies->transform.position - pool()->transform.position;

    nearbyZombies.update(zombies->entities, 2.0f);

    Entities& entities = pool()->entities;
    entities.each<Golem, Health, EntityHurtBox, Roaming, Path, Place>([&](Entity me, Golem& golem, Health& life, EntityHurtBox& box, Roaming& roaming, Path& path, Place& place) {
        if (life.current <= 0.0f) {
            //std::cout << "[Village] a golem died\n";
            entities.destroy(me);
            return;
        }
        golem.wait -= dt;

        const Entity nearestZombie = nearbyZombies.findNearest(place.position - zombieOffset, glm::max(seeDistance, attackRange));
        const Place* zombie        = zombies->entities.get<Place>(nearestZombie);   // null when none is close
        const glm::vec3 enemy      = zombie ? zombie->position + zombieOffset : glm::vec3(0.0f);
        const float toEnemy        = zombie ? groundDistance(place.position, enemy) : std::numeric_limits<float>::infinity();

        if (toEnemy <= attackRange) {
            turnTo(place, enemy);
            if (golem.wait > 0.0f) return;
            golem.wait = 1.0f / hitsPerSecond;

            // everyone in the box in front of it, not only the nearest one
            const glm::vec2 here(place.position.x - zombieOffset.x, place.position.z - zombieOffset.z);
            nearbyZombies.grid.eachNear(here, box.width + box.length, [&](int i) {
                const glm::vec2 point    = nearbyZombies.points[i];
                const glm::vec3 position = glm::vec3(point.x, 0.0f, point.y) + zombieOffset;
                if (!box.contains(place, position)) return;

                const Entity target = nearbyZombies.entities[i];
                Health* victim      = zombies->entities.get<Health>(target);
                if (!victim) return;
                victim->current -= damage;
                victim->sinceHit = 0.0f;
                knockBack(zombies->entities, target, position - place.position, knockback);
            });
            return;
        }

        if (toEnemy <= seeDistance) {
            walkTo(place, path, enemy, walkSpeed, dt);
            return;
        }

        roam(roaming, place, path, glm::vec3(0.0f), roamRadius, walkSpeed, dt);
    });
}

REGISTER_COMPONENT(GolemManager, "GolemManager");
