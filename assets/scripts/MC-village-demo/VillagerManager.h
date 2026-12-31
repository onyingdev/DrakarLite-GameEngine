#pragma once

#include "Core/Components/Script.h"
#include "scripts/MC-village-demo/ScriptHelper.h"

struct BarrierManager;

struct Villager {
    glm::vec3 spot{0.0f};   // its own place in the group when the alarm is on, so they don't all want the same one
    bool fleeing = false;
    Zigzag zigzag;          // while fleeing
};

// sits on an EntityObjects: looks after all the villagers. pool()->entities is where they live
// the first one that fits wins: run away from a zombie, group up when the alarm is on, or else roam
struct VillagerManager : Script {
    int   count        = 20;
    float roamRadius   = 10.0f;  // how far from the center they walk, in meters
    float walkSpeed    = 3.0f;   // meters per second
    float runSpeed     = 5.0f;   // right after a hit
    float runTime      = 1.0f;   // seconds it runs that fast
    float health       = 20.0f;
    float healing      = 1.0f;   // health per second
    float seeDistance  = 5.0f;   // runs away from a zombie this close
    float calmDistance = 7.0f;   // and stops running at this distance. More than seeDistance, or it would turn around every frame
    float fleeAngle    = 45.0f;  // degrees it may turn to either side while running away. 0 = always straight
    float alarmTime    = 5.0f;   // seconds the alarm stays on after the last villager stopped running
    float mapSize      = 200.0f;  // nobody runs farther than this from the center, the ground ends at 20

    float alarmLeft = 0.0f;      // seconds. Above 0 = the alarm is on
    EntityObjects* zombies = nullptr;
    BarrierManager* builder = nullptr;   // stays null in a scene without barriers
    NearbyEntities nearbyZombies;
    glm::vec3 center{0.0f};      // of the village. Places are relative to the EntityObjects, so 0, 0, 0 is where that stands

    void fields(Fields& f) override;
    void start() override;
    void tick(float dt) override;

    // removes everyone and makes a new, healthy village. Not inside each
    void reset();
};
