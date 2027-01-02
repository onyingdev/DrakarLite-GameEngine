#pragma once

#include "Core/Components/Script.h"
#include "scripts/MC-village-demo/ScriptHelper.h"

struct BarrierManager;

struct Zombie {
    float wait = 0.0f;   // seconds until it can hit again
    Zigzag zigzag;       // while searching
    Entity target;                         // who it goes to
    EntityObjects* targetPool = nullptr;   // where that one lives: the villagers or the golems. Null = nobody
    float lookTime = 0.0f;                 // seconds until it looks again who is the nearest
    bool roams = false;                    // nobody left, it already wanders around

    // to notice that it's jammed: it walks, but the others don't let it through
    glm::vec3 lastSpot{0.0f};   // where it was when walkTime started
    float walkTime = 0.0f;      // seconds since then
    Entity breaking;            // the barrier it breaks because it's jammed. Not alive = none
    glm::vec3 breakSpot{0.0f};  // where that one stands
};

// searching: nobody close, walks slowly in a zigzag. Chasing: somebody within seeDistance, walks fast and straight. Both go to the nearest one
// roaming: nobody left at all, each one wanders around the spot where it is
// sits on an EntityObjects: looks after all the zombies. Each one walks to the nearest villager or golem and hits it
struct ZombieManager : Script {
    int   count         = 10;      // in the first wave. WaveManager decides when they come
    float spawnDistance = 15.0f;   // how far from the center they start, in meters
    float walkSpeed     = 3.5f;    // while chasing, in meters per second
    float searchSpeed   = 2.0f;    // while searching
    float searchAngle   = 45.0f;   // degrees it may turn to either side while searching. 0 = always straight, stay below 90
    float seeDistance   = 6.0f;    // chases somebody this close
    float attackRange   = 1.0f;    // stops this far from its target and starts hitting
    float health        = 40.0f;
    float damage        = 4.0f;    // health per hit
    float hitsPerSecond = 2.0f;
    float knockback     = 4.0f;    // how hard a hit throws the victim back, in meters per second
    float roamRadius    = 18.0f;   // farther than this from the center it walks back, when nobody is left. In meters
    float roamStep      = 10.0f;   // how far away the next spot is at most while it wanders, in meters
    float detour        = 10.0f;   // how many extra meters it rather walks around a barrier than break it
    float jamTime       = 1.0f;    // walks this many seconds and hardly moves: it's jammed, and breaks a barrier next to it
    float breakReach    = 1.5f;    // how close that barrier has to be, in meters
    float lookEvery     = 0.25f;   // seconds until it looks again who is the nearest, on average
    EntityObjects* villagers = nullptr;
    EntityObjects* golems    = nullptr;   // stays null in a scene without golems
    BarrierManager* builder  = nullptr;   // the same for barriers

    void fields(Fields& f) override;
    void start() override;
    void tick(float dt) override;

    // makes this many new zombies around the village, or fewer when the pool is full. Not inside each
    void spawn(int amount);

    // ----- inside

    // a Place is relative to its own EntityObjects, and the two can stand on different spots
    glm::vec3 offsetTo(const EntityObjects& others) const;

    // the closest one of all villagers and golems
    void findTarget(Zombie& zombie, const Place& place);
};
