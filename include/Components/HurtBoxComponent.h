#pragma once

#include <vector>
#include "Components/ShapeComponent.h"

// an area that notices other hurt boxes but never stops anything: hits, pickups, a door that opens
// like the one in the original engine. The shapes are listed in ShapeComponent.h
//   - HurtBox: { shape: sphere, radius: 1.5 }
// both objects need one, and both are told. A script on the same object only has to override what it needs:
//   void onTriggerEnter(HurtBoxComponent& other) override { ... other.owner ... }
// to delete an object in there use destroy(), that waits until everyone is told
struct HurtBoxComponent : ShapeComponent {
    // the layers it looks for, -1 = everything. Two boxes only notice each other when both look for the other
    int mask = -1;

    std::vector<HurtBoxComponent*> touching;   // right now. For a script that would rather look than be told

    HurtBoxComponent() = default;
    HurtBoxComponent(const HurtBoxComponent& other) : ShapeComponent(other), mask(other.mask) {}   // a copy touches nothing yet
    ~HurtBoxComponent() override;

    void fields(Fields& f) override;
};

// looks which ones touch and tells their objects. The world calls this once per frame, after everything moved
void updateHurtBoxes(const Scene& live);
