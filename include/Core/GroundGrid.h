#pragma once

#include <vector>
#include <glm/glm.hpp>

// divides the ground into squares and remembers which points are in each one
//   grid.build(points, 1.0f);                                    // again every frame, because the points move
//   grid.eachNear(points[5], 2.0f, [&](int i) { ... });          // points[i] can be close
struct GroundGrid {
    glm::vec2 corner{0.0f};     // where the first square starts
    float cellSize = 1.0f;      // how wide a square is
    int columns = 0;
    int rows    = 0;
    std::vector<int> order;     // the numbers of all points, one square after the other
    std::vector<int> starts;    // where a square begins in order. It ends where the next one begins

    void build(const std::vector<glm::vec2>& points, float wantedSize) {
        columns = 0;
        rows    = 0;
        if (points.empty()) return;

        // the grid is only as big as the points need
        corner = points[0];
        glm::vec2 end = points[0];
        for (const glm::vec2& point : points) {
            corner = glm::min(corner, point);
            end    = glm::max(end, point);
        }
        const glm::vec2 size = end - corner;

        // one point very far away would need millions of squares, then they get bigger instead
        cellSize = glm::max(wantedSize, 0.01f);
        const float most = 1000.0f + 8.0f * (float)points.size();
        while ((size.x / cellSize + 1.0f) * (size.y / cellSize + 1.0f) > most) cellSize *= 2.0f;
        columns = (int)(size.x / cellSize) + 1;
        rows    = (int)(size.y / cellSize) + 1;

        // count how many are in each square, so we know where each one starts
        starts.assign(columns * rows + 1, 0);
        for (const glm::vec2& point : points) starts[cellOf(point) + 1]++;
        for (int cell = 0; cell < columns * rows; cell++) starts[cell + 1] += starts[cell];

        // then put every point in the next free place of its square
        std::vector<int> next = starts;
        order.resize(points.size());
        for (int i = 0; i < (int)points.size(); i++) order[next[cellOf(points[i])]++] = i;
    }

    // calls function(i) for every point in the squares around here
    // nobody within the distance is missed, but some are a bit farther away, so measure the distance yourself
    template<typename Function>
    void eachNear(glm::vec2 here, float distance, Function function) const {
        if (columns == 0) return;   // no points
        const int left   = number(here.x - distance - corner.x, columns);
        const int right  = number(here.x + distance - corner.x, columns);
        const int top    = number(here.y - distance - corner.y, rows);
        const int bottom = number(here.y + distance - corner.y, rows);

        for (int row = top; row <= bottom; row++)
            for (int column = left; column <= right; column++) {
                const int cell = row * columns + column;
                for (int i = starts[cell]; i < starts[cell + 1]; i++) function(order[i]);
            }
    }

    // ----- inside

    // which column or row it is, this far from the corner. Outside the grid gives the closest one
    int number(float fromCorner, int amount) const {
        const float squares = fromCorner / cellSize;
        return squares > 0.0f ? (int)glm::min(squares, (float)(amount - 1)) : 0;
    }

    int cellOf(glm::vec2 point) const {
        return number(point.y - corner.y, rows) * columns + number(point.x - corner.x, columns);
    }
};
