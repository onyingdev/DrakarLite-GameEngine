#include "scripts/MC-village-demo/Pathfinding.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>
#include "scripts/MC-village-demo/ScriptHelper.h"

void PathGrid::reset(float mapSize) {
    half  = (int)std::ceil(glm::max(mapSize, 1.0f)) + 2;
    width = half * 2;
    used  = 0;
    const int amount = width * width;
    squares.assign(amount, Square::Free);
    costs.assign(amount, 0.0f);
    cameFrom.assign(amount, -1);
    seen.assign(amount, 0);
    done.assign(amount, 0);
    search = 0;
}

void PathGrid::set(int x, int z, Square square) {
    if (x < -half || x >= half || z < -half || z >= half) return;
    Square& old = squares[(z + half) * width + x + half];
    if (old != Square::Free)    used--;
    if (square != Square::Free) used++;
    old = square;
}

Square PathGrid::at(int x, int z) const {
    if (x < -half || x >= half || z < -half || z >= half) return Square::Free;
    return squares[(z + half) * width + x + half];
}

bool PathGrid::clear(glm::vec2 from, glm::vec2 to) const {
    const glm::vec2 way  = to - from;
    const float distance = glm::length(way);
    if (distance < 0.0001f) return true;

    // two lines next to each other, one for each shoulder. Looks at a point every 25 cm
    const glm::vec2 shoulder = glm::vec2(-way.y, way.x) / distance * 0.35f;
    const int steps = (int)(distance / 0.25f) + 1;
    for (int i = 0; i <= steps; i++) {
        const glm::vec2 point = from + way * ((float)i / (float)steps);
        const glm::vec2 left  = glm::floor(point - shoulder);
        const glm::vec2 right = glm::floor(point + shoulder);
        if (at((int)left.x, (int)left.y) != Square::Free)   return false;
        if (at((int)right.x, (int)right.y) != Square::Free) return false;
    }
    return true;
}

bool PathGrid::find(glm::vec2 from, glm::vec2 to, float breakCost, std::vector<glm::vec2>& way) const {
    way.clear();
    if (width == 0) return false;

    // which square. Somebody outside the grid starts or ends at its edge, because outside nothing is in the way
    auto squareOf = [&](float value) { return (int)glm::clamp(std::floor(value) + (float)half, 0.0f, (float)(width - 1)); };
    const int startX = squareOf(from.x), startZ = squareOf(from.y);
    int goalX = squareOf(to.x), goalZ = squareOf(to.y);

    auto canEnter = [&](int x, int z) {
        const Square square = squares[z * width + x];
        return square == Square::Free || (square == Square::Barrier && breakCost > 0.0f);
    };

    // the target is inside a barrier: then the closest free square next to it
    if (!canEnter(goalX, goalZ)) {
        float closest = 1000.0f;
        const int middleX = goalX, middleZ = goalZ;
        for (int z = std::max(middleZ - 2, 0); z <= std::min(middleZ + 2, width - 1); z++)
            for (int x = std::max(middleX - 2, 0); x <= std::min(middleX + 2, width - 1); x++) {
                const float distance = glm::length(glm::vec2(x - middleX, z - middleZ));
                if (distance >= closest || !canEnter(x, z)) continue;
                closest = distance;
                goalX   = x;
                goalZ   = z;
            }
    }

    // how far it is at least, when nothing is in the way: diagonal first, then straight
    auto atLeast = [&](int x, int z) {
        const float dx = (float)std::abs(x - goalX);
        const float dz = (float)std::abs(z - goalZ);
        return glm::max(dx, dz) + 0.4142f * glm::min(dx, dz);
    };

    search++;
    const int start = startZ * width + startX;
    const int goal  = goalZ * width + goalX;
    costs[start]    = 0.0f;
    cameFrom[start] = -1;
    seen[start]     = search;

    // the square that looks best comes out first: the way so far, plus how far it still is at least
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> open;
    open.push({ atLeast(startX, startZ), start });

    int   best     = start;   // the closest one to the goal, for when there is no way
    float bestLeft = atLeast(startX, startZ);
    int   looked   = 0;
    while (!open.empty() && looked < 2000) {   // never the whole of a huge map in one go
        const int here = open.top().second;
        open.pop();
        if (done[here] == search) continue;   // was in there twice
        done[here] = search;
        looked++;

        const int x = here % width;
        const int z = here / width;
        if (atLeast(x, z) < bestLeft) {
            bestLeft = atLeast(x, z);
            best     = here;
        }
        if (here == goal) break;

        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                const int nextX = x + dx;
                const int nextZ = z + dz;
                if (dx == 0 && dz == 0) continue;
                if (nextX < 0 || nextX >= width || nextZ < 0 || nextZ >= width) continue;
                if (!canEnter(nextX, nextZ)) continue;

                const int there    = nextZ * width + nextX;
                const bool barrier = squares[there] == Square::Barrier;
                const bool diagonal = dx != 0 && dz != 0;

                // not diagonally past a corner, there is no room for it. And a barrier is only broken from the front
                if (diagonal && (barrier || squares[z * width + nextX] != Square::Free || squares[nextZ * width + x] != Square::Free)) continue;

                const float cost = costs[here] + (diagonal ? 1.4142f : 1.0f) + (barrier ? breakCost : 0.0f);
                if (seen[there] == search && cost >= costs[there]) continue;
                seen[there]     = search;
                costs[there]    = cost;
                cameFrom[there] = here;
                open.push({ cost + atLeast(nextX, nextZ), there });
            }
    }

    for (int square = best; square != -1; square = cameFrom[square])
        way.push_back(glm::vec2((float)(square % width - half) + 0.5f, (float)(square / width - half) + 0.5f));
    std::reverse(way.begin(), way.end());
    return best == goal;
}

glm::vec3 Path::nextPoint(const glm::vec3& position, const glm::vec3& target, float dt) {
    time -= dt;
    if (!grid || grid->used == 0) {
        straight = true;
        next     = target;
        return next;
    }

    // look again: now and then, at the corner, or when the target is somewhere else
    const bool atCorner = !straight && !stuck && groundDistance(position, next) < 0.3f;
    if (time <= 0.0f || atCorner || groundDistance(goal, target) > 2.0f) {
        goal  = target;
        stuck = false;
        time  = randomBetween(0.3f, 0.7f);   // random, so they don't all look in the same frame

        const glm::vec2 from(position.x + offset.x, position.z + offset.z);
        const glm::vec2 to(target.x + offset.x, target.z + offset.z);
        straight = grid->clear(from, to);
        if (!straight) {
            static std::vector<glm::vec2> way;   // used again by everyone
            const bool found = grid->find(from, to, breakCost, way);
            if (!found) time = randomBetween(1.0f, 2.0f);   // no way is slow to find out, so not too often

            if (way.size() < 2) {
                straight = found;     // already in the square of the target
                stuck    = !found;
                next     = position;
            } else {
                // as far along the way as it can walk in a straight line
                size_t corner = 0;
                while (corner + 1 < way.size() && grid->clear(from, way[corner + 1])) corner++;

                // not even the next square: first to the middle of its own. Or into the barrier, to break it
                if (corner == 0) {
                    const bool barrier = grid->at((int)std::floor(way[1].x), (int)std::floor(way[1].y)) != Square::Free;
                    if (barrier || glm::distance(from, way[0]) < 0.3f) corner = 1;
                }
                next = glm::vec3(way[corner].x, 0.0f, way[corner].y) - offset;
            }
        }
    }
    if (straight) next = target;   // the target moves
    return next;
}
