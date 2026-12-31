#pragma once

#include <vector>
#include <glm/glm.hpp>

enum class Square : unsigned char {
    Free,
    Barrier,   // in the way, but a zombie can break it
    Wall,      // nobody gets through, ever
};

// the map as squares of 1x1 meter, seen from above. BarrierManager fills it in. Outside of it everything is free
struct PathGrid {
    int half  = 0;               // squares from the center to each side
    int width = 0;               // squares from one side to the other
    int used  = 0;               // how many aren't free. 0 = nobody has to look for a way
    std::vector<Square> squares;

    // empties it, and makes it a bit bigger than the map so there is always a way around the outside
    void reset(float mapSize);
    void set(int x, int z, Square square);
    Square at(int x, int z) const;

    // can somebody walk straight from here to there? Leaves room for their shoulders
    bool clear(glm::vec2 from, glm::vec2 to) const;

    // the shortest way (A*), as the middles of the squares, the first one is where it starts. False when it can't get there: then the way ends as close as possible
    // breakCost = how many meters of walking breaking a barrier is worth, 0 = can't break one
    bool find(glm::vec2 from, glm::vec2 to, float breakCost, std::vector<glm::vec2>& way) const;

    // ----- inside, only find uses these. Kept, so it doesn't ask for new memory every time. So not on several threads at once
    mutable std::vector<float> costs;    // of the best way so far to every square
    mutable std::vector<int>   cameFrom;
    mutable std::vector<int>   seen;     // in which search, so nothing has to be cleared
    mutable std::vector<int>   done;
    mutable int search = 0;
};

// what an entity remembers to find its way. Give one to everybody who uses walkTo, see newPath in BarrierManager.h
// it only remembers the next corner: once it's there, it looks again
struct Path {
    const PathGrid* grid = nullptr;   // null = nothing is ever in the way
    glm::vec3 offset{0.0f};           // from its own EntityObjects to the one of the barriers
    float breakCost = 0.0f;

    glm::vec3 next{0.0f};    // where it walks to right now
    glm::vec3 goal{0.0f};    // the target when it last looked for a way
    float time    = 0.0f;    // seconds until it looks again
    bool straight = true;    // nothing between it and the target
    bool stuck    = false;   // it's as close as it can get

    // where to walk now to get to the target. Call it every frame, most of the time it only gives back next
    glm::vec3 nextPoint(const glm::vec3& position, const glm::vec3& target, float dt);
};
