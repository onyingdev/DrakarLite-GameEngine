#pragma once

#include <limits>
#include <memory>
#include <glm/glm.hpp>

// only the maths: does one shape touch another, which way is out, and where does a ray hit. Knows no objects, so it can become its own library later
// the shapes work like the ones in the original engine: each has its own type, with only the values it needs
// no weight, friction or pushing. The big version is planned in docs/physics-proposal.md

enum class ShapeKind { Box, OBB, Sphere, Plane };

// where a shape is right now. The shape itself doesn't know, so it only holds what it looks like
struct ShapePose {
    glm::vec3 position{0.0f};   // of the shape's center
    glm::mat3 axes{1.0f};       // its own x, y and z directions, each with length 1
    glm::vec3 scale{1.0f};      // multiplies its size
};

// what a.collide(b) found out
struct Contact {
    bool      hit = false;
    glm::vec3 normal{0.0f};         // from a towards b, length 1. a gets out by moving the other way
    float     penetration = 0.0f;   // how deep they are inside each other
};

// what a.raycast() found out
struct RayHit {
    bool      hit = false;
    float     distance = 0.0f;   // from the start of the ray
    glm::vec3 normal{0.0f};      // of the side that was hit, back towards the start. Length 1
};

// the box around a shape that never turns. Comparing two of these is very cheap, so it's the first question
// without touching bounds the shapes can't touch either
struct Bounds {
    glm::vec3 min{ -std::numeric_limits<float>::infinity() };   // as big as the world, which is right for a plane
    glm::vec3 max{ std::numeric_limits<float>::infinity() };

    bool touches(const Bounds& other) const {
        return min.x <= other.max.x && max.x >= other.min.x
            && min.y <= other.max.y && max.y >= other.min.y
            && min.z <= other.max.z && max.z >= other.min.z;
    }
};

struct BoxShape;
struct OBBShape;
struct SphereShape;
struct PlaneShape;

struct ColliderShape {
    glm::vec3 center{0.0f};   // moves the shape away from the middle of its object

    virtual ~ColliderShape() = default;
    virtual ShapeKind kind() const = 0;
    virtual std::unique_ptr<ColliderShape> copy() const = 0;

    // from the center to its closest side
    virtual float reach(const ShapePose& me) const = 0;
    virtual Bounds worldBounds(const ShapePose& me) const = 0;

    // where a ray enters the shape. direction needs length 1
    // a shape the ray starts in doesn't count, so nobody hits their own body from the inside
    virtual RayHit raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const = 0;

    // works with any two shapes. It asks the other one, which knows its own type, for the right function below
    virtual Contact collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const = 0;

    // one for each type. A new shape adds a line here, the compiler then points at every shape that has to handle it
    virtual Contact collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const = 0;
    virtual Contact collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const = 0;
    virtual Contact collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const = 0;
    virtual Contact collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const = 0;
};

// a box that never turns (AABB). The cheapest one
struct BoxShape : ColliderShape {
    glm::vec3 halfExtents;   // from the center to each side

    explicit BoxShape(glm::vec3 halfExtents = glm::vec3(0.5f)) : halfExtents(halfExtents) {}

    ShapeKind kind() const override { return ShapeKind::Box; }
    std::unique_ptr<ColliderShape> copy() const override { return std::make_unique<BoxShape>(*this); }
    float reach(const ShapePose& me) const override;
    Bounds worldBounds(const ShapePose& me) const override;
    RayHit raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const override;
    Contact collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const override;
};

// a box that turns with its object
struct OBBShape : ColliderShape {
    glm::vec3 halfExtents;

    explicit OBBShape(glm::vec3 halfExtents = glm::vec3(0.5f)) : halfExtents(halfExtents) {}

    ShapeKind kind() const override { return ShapeKind::OBB; }
    std::unique_ptr<ColliderShape> copy() const override { return std::make_unique<OBBShape>(*this); }
    float reach(const ShapePose& me) const override;
    Bounds worldBounds(const ShapePose& me) const override;
    RayHit raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const override;
    Contact collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const override;
};

// always round: only the x of the scale counts
struct SphereShape : ColliderShape {
    float radius;

    explicit SphereShape(float radius = 0.5f) : radius(radius) {}

    ShapeKind kind() const override { return ShapeKind::Sphere; }
    std::unique_ptr<ColliderShape> copy() const override { return std::make_unique<SphereShape>(*this); }
    float reach(const ShapePose& me) const override;
    Bounds worldBounds(const ShapePose& me) const override;
    RayHit raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const override;
    Contact collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const override;
};

// a flat sheet without thickness. Turns with its object
struct PlaneShape : ColliderShape {
    glm::vec3 normal;               // where its front looks, before the object turns it. Any length
    bool      infinite;             // no edges, like the ground
    glm::vec2 halfExtents{5.0f};    // when it isn't infinite. x and z for a floor, x and y when the normal is z, y and z when it's x
    bool      oneSided = true;      // only the front stops things, from behind they pass

    explicit PlaneShape(glm::vec3 normal = glm::vec3(0.0f, 1.0f, 0.0f), bool infinite = true) : normal(normal), infinite(infinite) {}

    ShapeKind kind() const override { return ShapeKind::Plane; }
    std::unique_ptr<ColliderShape> copy() const override { return std::make_unique<PlaneShape>(*this); }
    float reach(const ShapePose& me) const override;
    Bounds worldBounds(const ShapePose& me) const override;
    RayHit raycast(glm::vec3 from, glm::vec3 direction, const ShapePose& me) const override;
    Contact collide(const ColliderShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideBox(const BoxShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideOBB(const OBBShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collideSphere(const SphereShape& other, const ShapePose& me, const ShapePose& them) const override;
    Contact collidePlane(const PlaneShape& other, const ShapePose& me, const ShapePose& them) const override;   // two planes never touch

    // the normal with length 1, still before the object turns it. Straight up if someone set it to zero
    glm::vec3 front() const;
};
