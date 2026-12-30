#include "Core/Collision.h"

#include <algorithm>
#include <cmath>
#include <limits>

// ----------------- the maths, each used by more than one shape

// the same contact seen from the other shape
static Contact flip(Contact contact) {
    contact.normal = -contact.normal;
    return contact;
}

static int smallestAxis(glm::vec3 v) {
    int axis = 0;
    if (v.y < v[axis]) axis = 1;
    if (v.z < v[axis]) axis = 2;
    return axis;
}

// normal from the box to the sphere
static Contact boxAndSphere(const ShapePose& box, const glm::mat3& axes, glm::vec3 half, glm::vec3 sphere, float radius) {
    const glm::vec3 place    = (sphere - box.position) * axes;   // seen from the box, as if it wasn't turned
    const glm::vec3 away     = place - glm::clamp(place, -half, half);
    const float     distance = glm::length(away);
    if (distance >= radius) return {};
    if (distance > 0.00001f) return { true, axes * (away / distance), radius - distance };

    // its center is inside the box: out of the closest side
    const glm::vec3 depth = half - glm::abs(place);
    const int axis = smallestAxis(depth);
    return { true, place[axis] < 0.0f ? -axes[axis] : axes[axis], depth[axis] + radius };
}

// two boxes, at least one of them turned. If there is any direction where you can see a gap between them, they don't touch
// for boxes it's enough to look along their sides (3 + 3) and across every pair of edges (3 x 3)
// between = from a to b, the normal goes the same way
// everything is seen from a, as if a wasn't turned: then most of the numbers are 0 or already known
static Contact turnedBoxes(glm::vec3 between, const glm::mat3& a, glm::vec3 halfA, const glm::mat3& b, glm::vec3 halfB) {
    const glm::mat3 turn = glm::transpose(a) * b;   // turn[j] = direction j of b
    const glm::mat3 size(glm::abs(turn[0]), glm::abs(turn[1]), glm::abs(turn[2]));
    const glm::vec3 placeA = between * a;           // along the directions of a
    const glm::vec3 placeB = between * b;           // along the directions of b

    // the sides
    const glm::vec3 depthA = halfA + size * halfB - glm::abs(placeA);
    const glm::vec3 depthB = halfB + halfA * size - glm::abs(placeB);
    const int i = smallestAxis(depthA);
    const int j = smallestAxis(depthB);
    if (depthA[i] <= 0.0f || depthB[j] <= 0.0f) return {};

    // the edges
    float leastDepth = std::numeric_limits<float>::max();
    glm::vec3 leastNormal(0.0f);
    for (int e = 0; e < 3; e++)         // an edge of a
        for (int f = 0; f < 3; f++) {   // an edge of b
            const float length2 = 1.0f - turn[f][e] * turn[f][e];
            if (length2 < 0.00001f) continue;   // they point the same way, the sides already cover that

            const int e1 = (e + 1) % 3, e2 = (e + 2) % 3;
            const int f1 = (f + 1) % 3, f2 = (f + 2) % 3;
            const float room = halfA[e1] * size[f][e2] + halfA[e2] * size[f][e1]
                             + halfB[f1] * size[f2][e] + halfB[f2] * size[f1][e];
            const float distance = placeA[e2] * turn[f][e1] - placeA[e1] * turn[f][e2];
            if (std::abs(distance) >= room) return {};

            const float length = std::sqrt(length2);   // only here, a gap doesn't need it
            const float depth  = (room - std::abs(distance)) / length;
            if (depth >= leastDepth) continue;
            leastDepth = depth;
            leastNormal = glm::vec3(0.0f);
            leastNormal[e1] = -turn[f][e2] / length;
            leastNormal[e2] = turn[f][e1] / length;
            if (distance < 0.0f) leastNormal = -leastNormal;
        }

    // when it's almost the same, a side wins: otherwise it could switch between the two every frame and shake
    if (leastDepth < std::min(depthA[i], depthB[j]) * 0.95f - 0.005f) return { true, a * leastNormal, leastDepth };
    if (depthA[i] <= depthB[j]) return { true, placeA[i] < 0.0f ? -a[i] : a[i], depthA[i] };
    return { true, placeB[j] < 0.0f ? -b[j] : b[j], depthB[j] };
}

// between = from the middle of the plane to the point
static bool pastEdge(glm::vec3 between, const PlaneShape& plane, const ShapePose& at) {
    if (plane.infinite) return false;

    // the two directions of the sheet. x and z for a floor
    const glm::vec3 front = plane.front();
    const glm::vec3 z(0.0f, 0.0f, 1.0f);
    const glm::vec3 first  = std::abs(front.z) > 0.99f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::normalize(glm::cross(front, z));
    const glm::vec3 second = glm::normalize(glm::cross(first, front));

    const glm::vec3 place = between * at.axes;   // seen from the plane, as if its object wasn't turned
    return std::abs(glm::dot(place, first))  > plane.halfExtents.x * glm::length(at.scale * first)
        || std::abs(glm::dot(place, second)) > plane.halfExtents.y * glm::length(at.scale * second);
}

// half = how far the shape sticks out along the plane's front. The normal goes from the shape to the plane
static Contact shapeAndPlane(glm::vec3 position, float half, const PlaneShape& plane, const ShapePose& at) {
    const glm::vec3 between = position - at.position;
    glm::vec3 out      = at.axes * plane.front();
    float     distance = glm::dot(between, out);

    if (distance < 0.0f) {   // its center is behind the plane
        if (plane.oneSided) return {};
        if (!plane.infinite) {   // a wall: back to the side it came from
            out      = -out;
            distance = -distance;
        }   // an infinite one is solid behind: always back to the front, so nothing falls through the ground
    }
    if (distance >= half) return {};

    if (pastEdge(between, plane, at)) return {};   // only looks at the center
    return { true, -out, half - distance };
}

// a box is the space between three pairs of walls. The ray is inside once it's between all three at the same time:
// that starts at the last wall it enters, and ends at the first one it leaves
static RayHit rayAndBox(glm::vec3 from, glm::vec3 direction, glm::vec3 position, const glm::mat3& axes, glm::vec3 half) {
    const glm::vec3 place = (from - position) * axes;   // seen from the box, as if it wasn't turned
    const glm::vec3 way   = direction * axes;
    float enter = -std::numeric_limits<float>::max();
    float leave = std::numeric_limits<float>::max();
    int axis = 0;
    for (int i = 0; i < 3; i++) {
        if (std::abs(way[i]) < 0.000001f) {   // runs along this pair, so it never crosses them
            if (std::abs(place[i]) > half[i]) return {};
            continue;
        }
        const float farWall   = way[i] > 0.0f ? half[i] : -half[i];
        const float nearEnter = (-farWall - place[i]) / way[i];
        if (nearEnter > enter) {
            enter = nearEnter;
            axis  = i;
        }
        leave = std::min(leave, (farWall - place[i]) / way[i]);
    }
    if (enter > leave || enter < 0.0f) return {};   // misses, or starts inside or behind it
    return { true, enter, way[axis] > 0.0f ? -axes[axis] : axes[axis] };
}

static const glm::mat3 notTurned(1.0f);

// ----------------- box

float BoxShape::reach(const ShapePose& me) const {
    const glm::vec3 half = halfExtents * me.scale;
    return half[smallestAxis(half)];
}

Bounds BoxShape::worldBounds(const ShapePose& me) const {
    const glm::vec3 half = glm::abs(halfExtents * me.scale);
    return { me.position - half, me.position + half };
}

RayHit BoxShape::raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const {
    return rayAndBox(from, direction, me.position, notTurned, glm::abs(halfExtents * me.scale));
}

Contact BoxShape::collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideBox(*this, them, me));
}

Contact BoxShape::collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const {
    const glm::vec3 between = them.position - me.position;
    const glm::vec3 depth   = halfExtents * me.scale + other.halfExtents * them.scale - glm::abs(between);
    const int axis = smallestAxis(depth);
    if (depth[axis] <= 0.0f) return {};

    glm::vec3 normal(0.0f);
    normal[axis] = between[axis] < 0.0f ? -1.0f : 1.0f;
    return { true, normal, depth[axis] };
}

Contact BoxShape::collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideBox(*this, them, me));
}

Contact BoxShape::collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const {
    return boxAndSphere(me, notTurned, halfExtents * me.scale, them.position, other.reach(them));
}

Contact BoxShape::collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const {
    const glm::vec3 front = them.axes * other.front();
    return shapeAndPlane(me.position, glm::dot(halfExtents * me.scale, glm::abs(front)), other, them);
}

// ----------------- turned box

float OBBShape::reach(const ShapePose& me) const {
    const glm::vec3 half = halfExtents * me.scale;
    return half[smallestAxis(half)];
}

Bounds OBBShape::worldBounds(const ShapePose& me) const {
    const glm::vec3 size = glm::abs(halfExtents * me.scale);
    const glm::vec3 half = glm::abs(me.axes[0]) * size.x + glm::abs(me.axes[1]) * size.y + glm::abs(me.axes[2]) * size.z;
    return { me.position - half, me.position + half };
}

RayHit OBBShape::raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const {
    return rayAndBox(from, direction, me.position, me.axes, glm::abs(halfExtents * me.scale));
}

Contact OBBShape::collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideOBB(*this, them, me));
}

Contact OBBShape::collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const {
    return turnedBoxes(them.position - me.position, me.axes, halfExtents * me.scale, notTurned, other.halfExtents * them.scale);
}

Contact OBBShape::collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const {
    return turnedBoxes(them.position - me.position, me.axes, halfExtents * me.scale, them.axes, other.halfExtents * them.scale);
}

Contact OBBShape::collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const {
    return boxAndSphere(me, me.axes, halfExtents * me.scale, them.position, other.reach(them));
}

Contact OBBShape::collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const {
    const glm::vec3 front = them.axes * other.front();
    return shapeAndPlane(me.position, glm::dot(halfExtents * me.scale, glm::abs(front * me.axes)), other, them);
}

// ----------------- sphere

float SphereShape::reach(const ShapePose& me) const { return radius * me.scale.x; }

Bounds SphereShape::worldBounds(const ShapePose& me) const {
    const glm::vec3 half(std::abs(reach(me)));
    return { me.position - half, me.position + half };
}

RayHit SphereShape::raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const {
    const glm::vec3 between = me.position - from;
    const float     size    = std::abs(reach(me));
    if (glm::length(between) < size) return {};   // starts inside

    const float ahead = glm::dot(between, direction);   // until the ray is closest to the center
    if (ahead <= 0.0f) return {};                       // it's behind
    const glm::vec3 miss = between - direction * ahead;   // from there to the center
    const float room = size * size - glm::dot(miss, miss);
    if (room <= 0.0f) return {};

    const float distance = std::max(ahead - std::sqrt(room), 0.0f);
    return { true, distance, glm::normalize(direction * distance - between) };
}

Contact SphereShape::collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideSphere(*this, them, me));
}

Contact SphereShape::collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideSphere(*this, them, me));
}

Contact SphereShape::collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collideSphere(*this, them, me));
}

Contact SphereShape::collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const {
    const glm::vec3 between  = them.position - me.position;
    const float     distance = glm::length(between);
    const float     room     = reach(me) + other.reach(them);
    if (distance >= room) return {};
    if (distance < 0.00001f) return { true, glm::vec3(0.0f, -1.0f, 0.0f), room };   // same center, any way out is good
    return { true, between / distance, room - distance };
}

Contact SphereShape::collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const {
    return shapeAndPlane(me.position, reach(me), other, them);
}

// ----------------- plane

float PlaneShape::reach(const ShapePose&) const { return 0.0f; }

Bounds PlaneShape::worldBounds(const ShapePose&) const { return {}; }   // also without infinite: a scene has few planes, and they are cheap to check

RayHit PlaneShape::raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const {
    const glm::vec3 out   = me.axes * front();
    const float     speed = glm::dot(direction, out);   // below 0 = it flies towards the front
    if (std::abs(speed) < 0.000001f) return {};         // runs along the plane
    if (oneSided && speed > 0.0f) return {};            // comes from behind

    const float distance = glm::dot(me.position - from, out) / speed;
    if (distance < 0.0f || pastEdge(from + direction * distance - me.position, *this, me)) return {};
    return { true, distance, speed < 0.0f ? out : -out };
}

Contact PlaneShape::collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collidePlane(*this, them, me));
}

Contact PlaneShape::collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collidePlane(*this, them, me));
}

Contact PlaneShape::collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collidePlane(*this, them, me));
}

Contact PlaneShape::collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const {
    return flip(other.collidePlane(*this, them, me));
}

Contact PlaneShape::collidePlane(const PlaneShape&, const ShapePose&, const ShapePose&) const { return {}; }

glm::vec3 PlaneShape::front() const {
    const float length = glm::length(normal);
    return length > 0.0001f ? normal / length : glm::vec3(0.0f, 1.0f, 0.0f);
}
