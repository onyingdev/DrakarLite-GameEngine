#pragma once

#include <map>
#include <utility>
#include <vector>
#include "Core/Components/Script.h"
#include "Core/Scene/EntityObjects.h"
#include "scripts/MC-village-demo/Pathfinding.h"

// sits on an EntityObjects: places barriers with the mouse, and knows on which squares of the 1x1 grid they stand
// BarrierMode and PermanentMode turn placing on and off, RotateBarrier turns the next one. The keys are in input.yaml
// a permanent one has no Health, so nothing can break it
struct BarrierManager : Script {
    // the barrier itself: which squares it covers and what stops everyone. The model doesn't change this
    int   length  = 3;         // squares. It's always 1 square thick
    float health  = 100.0f;
    int   maxBarriers  = 20;   // how many you get. A broken one doesn't come back, only reset gives new ones
    int   maxPermanent = 5;
    float mapSize = 200.0f;     // nothing can be placed farther than this from the center

    // only how it looks. These fit the cube, which is 2 wide with its origin in the middle
    glm::vec3 modelScale{1.5f, 0.6f, 0.5f};    // 3 long, 1.2 high and 1 thick
    glm::vec3 modelOffset{0.0f, 0.6f, 0.0f};   // from the middle of the barrier on the ground, in meters. Turns with it. 0 when the model's origin is at its bottom
    float permanentHeight = 1.5f;              // a permanent one is drawn this many times higher, to tell them apart

    int barriersLeft  = 0;
    int permanentLeft = 0;
    bool permanent = false;
    bool placing = false;      
    bool turned  = false;      
    Entity preview;            // a flat one under the mouse, shows where the next one comes. Not solid
    std::map<std::pair<int, int>, Entity> squares;   // x and z of every square with a barrier, and which one it is
    PathGrid grid;             // the same squares, for finding a way around them

    void fields(Fields& f) override;
    void start() override;
    void tick(float dt) override;

    // removes every barrier and gives you all of them back to place. Not inside each
    void reset();

    // the barrier on this spot of the scene. When there is none you get one that isn't alive
    Entity barrierAt(const glm::vec3& point) const;

    // the closest square of a barrier that can break, at most distance meters away. Permanent ones don't count
    // middle becomes the middle of that square, in the scene. False when there is none, then middle stays the same
    bool nearestBreakable(const glm::vec3& point, float distance, glm::vec3& middle) const;

    // the squares a new barrier would cover, with this point in the middle one. Relative to the EntityObjects
    std::vector<std::pair<int, int>> squaresUnder(const glm::vec3& point) const;
};

// for a new entity that walks. me = the EntityObjects it's in, builder = null in a scene without barriers
// breakCost = how many extra meters it rather walks than break a barrier, 0 = can't break one
inline Path newPath(const BarrierManager* builder, const EntityObjects& me, float breakCost = 0.0f) {
    Path path;
    path.breakCost = breakCost;
    if (!builder) return path;
    path.grid   = &builder->grid;
    path.offset = me.transform.position - builder->pool()->transform.position;
    return path;
}
