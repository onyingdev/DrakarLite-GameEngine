#pragma once

#include "Core/Components/Script.h"
#include "scripts/MC-village-demo/ScriptHelper.h"

struct BarrierManager;

struct Golem {
    float wait = 0.0f;   // seconds until it can hit again
};

// sits on an EntityObjects: looks after all the iron golems
// the first one that fits wins: hit a zombie, walk to a zombie, or else roam
struct GolemManager : Script {
    int   count         = 1;
    float startRadius   = 3.0f;    // they start at most this far from the center, in meters
    float walkSpeed     = 2.0f;    // meters per second
    float roamRadius    = 18.0f;   // how far from the center of the village they walk. The ground ends at 20
    float seeDistance   = 7.0f;    // walks to a zombie this close
    float attackRange   = 1.5f;    // starts a hit when a zombie is this close
    float hitWidth      = 2.0f;    // the box in front of it, every zombie inside gets hit
    float hitLength     = 2.0f;    // not less than attackRange, or it hits nothing
    float health        = 200.0f;
    float damage        = 20.0f;   // health per hit, for every zombie in the box
    float hitsPerSecond = 0.5f;
    float resistance    = 0.5f;    // against being thrown back: 0 = like a villager, 1 = doesn't move at all
    float knockback     = 12.0f;   // how hard a hit throws the zombie back, in meters per second
    EntityObjects* zombies = nullptr;
    BarrierManager* builder = nullptr;   // stays null in a scene without barriers
    NearbyEntities nearbyZombies;

    void fields(Fields& f) override;
    void start() override;
    void tick(float dt) override;

    // removes every golem, also the placed ones, and makes the ones from the start again. Not inside each
    void reset();

    // false when the pool is full, see reserve in the scene file. Not inside each: the lists would change
    bool makeGolem(const glm::vec3& position);
};
