#pragma once

#include <random>
#include <vector>
#include "Core/Components/Script.h"

// sits on an EntityObjects: makes its cubes and hands each one its own values. To try out many entities
struct CubeSpawner : Script {
    float count = 10000.0f;         // a float because Fields has no int yet
    std::mt19937 random;            // the same cubes on every play
    std::vector<Entity> sleeping;   // to wake them again

    void fields(Fields& f) override { f.add("count", count); }

    void handOut(Entity cube);
    void start() override;
    void tick(float dt) override;
};
