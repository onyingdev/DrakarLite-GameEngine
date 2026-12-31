#include "scripts/MC-village-demo/BarrierManager.h"

#include <cmath>
#include <iostream>
#include "Core/Scene/ComponentTypes.h"
#include "scripts/MC-village-demo/ScriptHelper.h"

void BarrierManager::fields(Fields& f) {
    f.add("length", length);
    f.add("health", health);
    f.add("maxBarriers", maxBarriers);
    f.add("maxPermanent", maxPermanent);
    f.add("mapSize", mapSize);
    f.add("modelScale", modelScale);
    f.add("modelOffset", modelOffset);
    f.add("permanentHeight", permanentHeight);
}

void BarrierManager::start() {
    if (!pool()) return;
    length = glm::max(length, 1);
    reset();
}

void BarrierManager::reset() {
    if (!pool()) return;
    pool()->entities.destroy(preview);   // by hand: removeAll doesn't see it while it sleeps
    removeAll(pool()->entities);
    squares.clear();
    grid.reset(mapSize);
    barriersLeft  = maxBarriers;
    permanentLeft = maxPermanent;
    placing       = false;

    preview = pool()->entities.tryCreate();
    pool()->entities.add(preview, Place{});
    pool()->entities.sleep(preview);   // not drawn until placing is on
}

Entity BarrierManager::barrierAt(const glm::vec3& point) const {
    const glm::vec3 local = point - pool()->transform.position;
    const auto found = squares.find({ (int)std::floor(local.x), (int)std::floor(local.z) });
    return found != squares.end() ? found->second : Entity{};
}

bool BarrierManager::nearestBreakable(const glm::vec3& point, float distance, glm::vec3& middle) const {
    const glm::vec3 local = point - pool()->transform.position;
    const int reach   = (int)std::ceil(distance);
    const int centerX = (int)std::floor(local.x);
    const int centerZ = (int)std::floor(local.z);
    bool found = false;
    for (int z = centerZ - reach; z <= centerZ + reach; z++)
        for (int x = centerX - reach; x <= centerX + reach; x++) {
            if (grid.at(x, z) != Square::Barrier) continue;

            // to the edge of the square, not to its middle
            const glm::vec3 edge(glm::clamp(local.x, (float)x, (float)x + 1.0f), 0.0f, glm::clamp(local.z, (float)z, (float)z + 1.0f));
            const float away = groundDistance(local, edge);
            if (away > distance) continue;
            distance = away;
            found    = true;
            middle   = pool()->transform.position + glm::vec3((float)x + 0.5f, 0.0f, (float)z + 0.5f);
        }
    return found;
}

std::vector<std::pair<int, int>> BarrierManager::squaresUnder(const glm::vec3& point) const {
    int x = (int)std::floor(point.x);
    int z = (int)std::floor(point.z);
    if (turned) z -= length / 2;
    else        x -= length / 2;

    std::vector<std::pair<int, int>> under;
    for (int i = 0; i < length; i++) {
        if (turned) under.push_back({ x, z + i });
        else        under.push_back({ x + i, z });
    }
    return under;
}

void BarrierManager::tick(float /*dt*/) {
    if (!pool()) return;
    Entities& entities = pool()->entities;

    // the broken ones. The preview and the permanent ones have no Health
    entities.each<Health>([&](Entity barrier, Health& life) {
        if (life.current > 0.0f) return;
        entities.destroy(barrier);
        std::erase_if(squares, [&](const auto& square) {
            if (square.second != barrier) return false;
            grid.set(square.first.first, square.first.second, Square::Free);
            return true;
        });
    });

    // the same key again turns it off, the other one changes to the other kind
    const bool normalKey    = input().pressed("BarrierMode");
    const bool permanentKey = input().pressed("PermanentMode");
    if (normalKey || permanentKey) {
        placing   = !placing || permanent != permanentKey;
        permanent = permanentKey;
        if (placing) std::cout << "[Village] " << barriersLeft << " barriers and " << permanentLeft << " permanent ones left\n";
    }
    if (placing && input().pressed("RotateBarrier")) turned = !turned;

    glm::vec3 point(0.0f);
    int& left = permanent ? permanentLeft : barriersLeft;
    if (!placing || left <= 0 || !mouseOnGround(point)) {
        entities.sleep(preview);
        return;
    }

    const std::vector<std::pair<int, int>> under = squaresUnder(point - pool()->transform.position);
    bool free = true;
    for (const auto& [x, z] : under) {
        if (squares.contains({ x, z })) free = false;
        if ((float)x < -mapSize || (float)x + 1.0f > mapSize) free = false;   // a square goes from x to x + 1
        if ((float)z < -mapSize || (float)z + 1.0f > mapSize) free = false;
    }
    if (!free) {
        entities.sleep(preview);
        return;
    }

    Place place;
    place.position.x = (float)(under.front().first + under.back().first + 1) * 0.5f;
    place.position.z = (float)(under.front().second + under.back().second + 1) * 0.5f;
    if (turned) place.rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    place.scale = modelScale;
    glm::vec3 offset = place.rotation * modelOffset;
    if (permanent) {   // both, so it still stands on the ground
        place.scale.y *= permanentHeight;
        offset.y      *= permanentHeight;
    }

    Place flat = place;   // the same model, ten times lower
    flat.position += offset * glm::vec3(1.0f, 0.1f, 1.0f);
    flat.scale.y  *= 0.1f;
    entities.add(preview, flat);   // replaces its old Place
    entities.wake(preview);

    if (!input().pressed("PlaceBarrier")) return;
    const Entity barrier = entities.tryCreate();
    if (!entities.alive(barrier)) {
        std::cout << "[Village] no room for more barriers\n";   // see reserve in the scene file
        return;
    }

    // the wall is one thing and its model another: the wall stands exactly on its squares
    SolidBox box;
    box.halfSize = glm::vec2((float)length * 0.5f, 0.5f);
    box.center   = glm::vec2(-modelOffset.x, -modelOffset.z);   // a Place is where the model is, so back to the squares
    entities.add(barrier, box);

    place.position += offset;
    entities.add(barrier, place);
    if (!permanent) entities.add(barrier, newHealth(health));

    for (const auto& square : under) {
        squares[square] = barrier;
        grid.set(square.first, square.second, permanent ? Square::Wall : Square::Barrier);
    }

    left--;
    std::cout << "[Village] " << left << (permanent ? " permanent barriers left\n" : " barriers left\n");
}

REGISTER_COMPONENT(BarrierManager, "BarrierManager");
