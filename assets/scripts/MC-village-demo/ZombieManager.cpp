#include "scripts/MC-village-demo/ZombieManager.h"

#include <iostream>
#include "Core/Scene/ComponentTypes.h"
#include "scripts/MC-village-demo/BarrierManager.h"
#include "scripts/MC-village-demo/Knockback.h"

void ZombieManager::fields(Fields& f) {
    f.add("count", count);
    f.add("spawnDistance", spawnDistance);
    f.add("walkSpeed", walkSpeed);
    f.add("searchSpeed", searchSpeed);
    f.add("searchAngle", searchAngle);
    f.add("seeDistance", seeDistance);
    f.add("attackRange", attackRange);
    f.add("health", health);
    f.add("damage", damage);
    f.add("hitsPerSecond", hitsPerSecond);
    f.add("knockback", knockback);
    f.add("roamRadius", roamRadius);
    f.add("roamStep", roamStep);
    f.add("detour", detour);
    f.add("jamTime", jamTime);
    f.add("breakReach", breakReach);
    f.add("lookEvery", lookEvery);
}

void ZombieManager::start() {
    if (!pool()) return;
    villagers = findPool(scene(), "villagers");
    golems    = findPool(scene(), "golems");
    const EntityObjects* barriers = findPool(scene(), "barriers");
    if (barriers) builder = barriers->getComponent<BarrierManager>();
    if (!villagers) std::cerr << "[ZombieManager] the scene has no entities called \"villagers\"\n";
}

void ZombieManager::spawn(int amount) {
    if (!pool()) return;
    Entities& entities = pool()->entities;
    for (int i = 0; i < amount; i++) {
        const Entity zombie = entities.tryCreate();
        if (!entities.alive(zombie)) break;   // the pool is full, see reserve in the scene file

        const float angle = randomBetween(0.0f, 6.2832f);
        Place place;
        place.position.x = std::cos(angle) * spawnDistance;
        place.position.y = 1.1f;                            // half its height, so the feet are on the ground
        place.position.z = std::sin(angle) * spawnDistance;
        //place.scale      = glm::vec3(0.35f, 1.1f, 0.35f);   // 0.7 wide and 2.2 tall, a bit bigger than a villager
        entities.add(zombie, place);

        Solid solid;
        solid.radius = 0.45f;
        entities.add(zombie, solid);

        entities.add(zombie, newHealth(health));
        entities.add(zombie, Knockback{});
        entities.add(zombie, Zombie{});
        entities.add(zombie, Roaming{});
        entities.add(zombie, newPath(builder, *pool(), detour));
    }
}

glm::vec3 ZombieManager::offsetTo(const EntityObjects& others) const {
    return others.transform.position - pool()->transform.position;
}

void ZombieManager::findTarget(Zombie& zombie, const Place& place) {
    zombie.targetPool = nullptr;
    float shortest = std::numeric_limits<float>::infinity();
    for (EntityObjects* others : { villagers, golems }) {
        if (!others) continue;
        const glm::vec3 offset = offsetTo(*others);
        const Entity nearest   = findNearest(others->entities, place.position - offset);
        const Place* other     = others->entities.get<Place>(nearest);
        if (!other) continue;

        const float distance = groundDistance(place.position, other->position + offset);
        if (distance >= shortest) continue;
        shortest          = distance;
        zombie.target     = nearest;
        zombie.targetPool = others;
    }
}

void ZombieManager::tick(float dt) {
    if (!pool() || !villagers) return;
    if (dt <= 0.0f) return;   // paused, nobody gets hit

    Entities& entities = pool()->entities;
    entities.each<Zombie, Health, Roaming, Path, Place>([&](Entity me, Zombie& zombie, Health& life, Roaming& roaming, Path& path, Place& place) {
        if (life.current <= 0.0f) {
           // std::cout << "[Village] a zombie died\n";
            entities.destroy(me);
            return;
        }
        zombie.wait -= dt;

        // not every frame: looking at all of them is slow. But right away when the target is gone
        zombie.lookTime -= dt;
        const bool gone = !zombie.targetPool || !zombie.targetPool->entities.alive(zombie.target);
        if (gone || zombie.lookTime <= 0.0f) {
            findTarget(zombie, place);
            zombie.lookTime = lookEvery * randomBetween(0.5f, 1.5f);   // random, so they don't all look in the same frame
        }
        if (!zombie.targetPool) {
            // to a spot close to itself, not to the center: then the horde spreads out. Only when it's too far away it goes back
            const bool tooFar      = groundDistance(place.position, glm::vec3(0.0f)) > roamRadius;
            const glm::vec3 center = tooFar ? glm::vec3(0.0f) : place.position;
            const float radius     = tooFar ? roamRadius : roamStep;
            if (!zombie.roams) roaming = newRoaming(center, radius);   // it just lost its target, so start from here
            zombie.roams = true;
            roam(roaming, place, path, center, radius, searchSpeed, dt);
            return;
        }
        zombie.roams = false;

        const Place* other = zombie.targetPool->entities.get<Place>(zombie.target);
        Health* victim     = zombie.targetPool->entities.get<Health>(zombie.target);
        if (!other || !victim) return;
        glm::vec3 target = other->position + offsetTo(*zombie.targetPool);

        const bool  searching = groundDistance(place.position, target) > seeDistance;
        const float speed     = searching ? searchSpeed : walkSpeed;

        if (searching) target = place.position + zigzagWay(zombie.zigzag, target - place.position, searchAngle, dt);

        const bool close = groundDistance(place.position, target) <= attackRange;
        if (close) zombie.walkTime = 0.0f;   // it stands still because it's there, not because it's jammed

        // a barrier on its way, and it can't or won't walk around it: break it. See detour
        glm::vec3 way = path.next - place.position;
        way.y = 0.0f;
        const float length = glm::length(way);
        if (builder && !close) {
            Entities& barriers = builder->pool()->entities;
            Health* wall       = nullptr;
            glm::vec3 wallSpot = path.next;
            if (length > 0.0001f) {
                const glm::vec3 ahead = pool()->transform.position + place.position + way / length * glm::min(length, 1.0f);
                wall = barriers.get<Health>(builder->barrierAt(ahead));   // a permanent one has none
            }

            // or the one next to it, because it's jammed. Until that one is gone, or the others pushed it too far away
            if (!wall && groundDistance(place.position, zombie.breakSpot) <= breakReach + 1.0f) {   // breakSpot is in the middle of a square, so a bit more
                wall     = barriers.get<Health>(zombie.breaking);
                wallSpot = zombie.breakSpot;
            }

            if (wall) {
                zombie.walkTime = 0.0f;
                turnTo(place, wallSpot);
                if (zombie.wait > 0.0f) return;
                zombie.wait = 1.0f / hitsPerSecond;
                wall->current -= damage;
                wall->sinceHit = 0.0f;
                return;
            }
        }

        // is it jammed? Looks once every jamTime how far it got, slower than a quarter of searchSpeed is jammed
        if (builder && !close) {
            if (zombie.walkTime <= 0.0f) zombie.lastSpot = place.position;
            zombie.walkTime += dt;
            if (zombie.walkTime >= jamTime) {
                const bool jammed = groundDistance(place.position, zombie.lastSpot) < searchSpeed * 0.25f * zombie.walkTime;
                zombie.walkTime   = 0.0f;
                glm::vec3 middle(0.0f);
                if (jammed && builder->nearestBreakable(pool()->transform.position + place.position, breakReach, middle)) {
                    zombie.breaking  = builder->barrierAt(middle);
                    zombie.breakSpot = middle - pool()->transform.position;
                }
            }
        }

        if (!walkTo(place, path, target, speed, dt, attackRange)) return;

        turnTo(place, target);
        if (zombie.wait > 0.0f) return;
        zombie.wait = 1.0f / hitsPerSecond;
        victim->current -= damage;
        victim->sinceHit = 0.0f;
        knockBack(zombie.targetPool->entities, zombie.target, target - place.position, knockback);
    });
}

REGISTER_COMPONENT(ZombieManager, "ZombieManager");
