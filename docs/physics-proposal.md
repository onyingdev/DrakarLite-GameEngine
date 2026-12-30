# Physics Engine API, proposal

Draft, not in the engine yet. The same design as physics.md, with contact manifolds, static and dynamic friction, an integrator, warm starting, CCD and sleeping.

## Library, what users see

```mermaid
classDiagram
    direction TB
    class PhysicsWorld {
        +WorldSettings settings
        +addBody(BodySettings) BodyId
        +removeBody(BodyId)
        +setBody(BodyId, BodySettings)
        +addShape(BodyId, ShapeSettings) ShapeId
        +removeShape(ShapeId)
        +setShape(ShapeId, ShapeSettings)
        +place(BodyId) BodyPlace
        +setPlace(BodyId, BodyPlace)
        +motion(BodyId) BodyMotion
        +setMotion(BodyId, BodyMotion)
        +addForce(BodyId, force, point)
        +addImpulse(BodyId, impulse, point)
        +addTorque(BodyId, torque)
        +wake(BodyId)
        +asleep(BodyId) bool
        +step(dt)
        +touches() vector~Touch~
        +raycast(origin, direction, distance, mask) RayHit
        +raycastAll(origin, direction, distance, mask) vector~RayHit~
        +overlapSphere(center, radius, mask) vector~ShapeId~
    }
    class WorldSettings {
        <<struct>>
        +GravityRule gravity
        +int solverRounds
        +bool warmStarting
        +float sleepSpeed
        +float sleepDelay
        +function parallelFor
        +function log
    }
    class GravityRule {
        <<function>>
        position to vec3
        default returns 0, -9.81, 0
        null means no gravity
    }
    class BodySettings {
        <<struct>>
        +BodyType type
        +BodyPlace place
        +float mass
        +float gravityScale
        +float drag
        +float angularDrag
        +bool fast
        +bool canSleep
        +uint64 userData
    }
    class ShapeSettings {
        <<struct>>
        +ShapeKind kind
        +vec3 halfSize
        +float radius
        +vec3 normal
        +vec3 center
        +quat rotation
        +float staticFriction
        +float dynamicFriction
        +float rollingFriction
        +float bounce
        +uint32 layer
        +uint32 mask
        +bool sensor
        +uint64 userData
    }
    class BodyPlace {
        <<struct>>
        +vec3 position
        +quat rotation
    }
    class BodyMotion {
        <<struct>>
        +vec3 velocity
        +vec3 angularVelocity
    }
    class BodyType {
        <<enumeration>>
        Static
        Kinematic
        Dynamic
    }
    class ShapeKind {
        <<enumeration>>
        AABB
        OBB
        Sphere
        Ball
        Plane
    }
    class Touch {
        <<struct>>
        +ShapeId a
        +ShapeId b
        +bool started
        +vec3 point
        +vec3 normal
        +float impulse
    }
    class RayHit {
        <<struct>>
        +ShapeId shape
        +float distance
        +vec3 point
        +vec3 normal
    }

    PhysicsWorld *-- WorldSettings
    WorldSettings o-- "0..1" GravityRule : asked for every awake dynamic body
    PhysicsWorld ..> Touch : gives back
    PhysicsWorld ..> RayHit : gives back
    PhysicsWorld ..> BodySettings : makes a body from
    PhysicsWorld ..> ShapeSettings : makes a shape from
    PhysicsWorld ..> BodyMotion
    BodySettings *-- BodyPlace
    BodySettings --> BodyType
    ShapeSettings --> ShapeKind
```

## Library, inside

```mermaid
classDiagram
    direction TB
    class PhysicsWorld {
        +step(dt)
    }
    class Body {
        <<internal>>
        +BodySettings settings
        +BodyPlace place
        +BodyMotion motion
        +vec3 force
        +vec3 torque
        +float inverseMass
        +mat3 inverseInertia
        +float stillTime
        +bool asleep
    }
    class Shape {
        <<abstract>>
        +ShapeSettings settings
        +BodyPlace place
        +farthest(direction)* vec3
        +face(direction)* vector~vec3~
        +bounds()* Box
        +inertia(mass)* mat3
        +raycast(origin, direction)* RayHit
    }
    class AABB {
        +vec3 halfSize
    }
    class OBB {
        +vec3 halfSize
    }
    class Sphere {
        +float radius
    }
    class Ball {
        +float radius
    }
    class Plane {
        +vec3 normal
    }
    class Grid {
        <<internal>>
        +nearby(box) shapes
    }
    class Collision {
        <<internal>>
        +check(Shape a, Shape b) ContactManifold
    }
    class ContactManifold {
        <<internal>>
        +ShapeId a
        +ShapeId b
        +vec3 normal
        +vector~ContactPoint~ points, 4 at most
    }
    class ContactPoint {
        <<internal>>
        +vec3 position
        +float depth
        +uint32 feature
        +float normalImpulse
        +vec2 frictionImpulse
    }
    class ContactCache {
        <<internal>>
        +vector~ContactManifold~ lastStep
        +fill(manifolds)
        +store(manifolds)
    }
    class Integrator {
        <<internal>>
        +moveSpeeds(bodies, gravity, dt)
        +movePlaces(bodies, dt)
    }
    class Solver {
        <<internal>>
        +warmStart(island)
        +solveSpeeds(island, rounds)
        +solveOverlap(island)
    }
    class FrictionSolver {
        <<internal>>
        +solve(ContactManifold)
        +solveRolling(ContactManifold)
    }
    class CCD {
        <<internal>>
        +timeOfImpact(Body, dt) float
    }
    class SleepManager {
        <<internal>>
        +buildIslands(bodies, manifolds) vector~Island~
        +update(islands, dt)
        +wake(Body)
        +wakeAll()
    }
    class Island {
        <<internal>>
        +bodies
        +manifolds
    }

    PhysicsWorld "1" *-- "many" Body
    PhysicsWorld *-- Grid : finds shapes that are close
    PhysicsWorld *-- Collision : checks each pair exactly
    PhysicsWorld *-- ContactCache : remembers the last step
    PhysicsWorld *-- SleepManager : groups bodies, puts them to sleep
    PhysicsWorld *-- Integrator : changes speeds and places
    PhysicsWorld *-- Solver : stops bodies going into each other
    PhysicsWorld *-- CCD : stops fast bodies at the first hit

    Body "1" *-- "many" Shape
    Shape <|-- AABB
    Shape <|-- OBB
    Shape <|-- Sphere
    Shape <|-- Ball
    Shape <|-- Plane

    Collision ..> Shape : asks farthest and face
    Collision ..> ContactManifold : gives back
    ContactManifold "1" *-- "1..4" ContactPoint
    ContactCache o-- ContactManifold : impulses of the last step
    Solver *-- FrictionSolver : in every round, after the normal impulse
    Solver ..> Island : solves one at a time
    SleepManager ..> Island : makes
    Island o-- Body
    Island o-- ContactManifold
    Integrator ..> Body : moves
    CCD ..> Shape : asks farthest
```

## Rules

| Part | Rule |
| --- | --- |
| `Integrator` | Semi-implicit Euler: `speed += (gravity * gravityScale + force / mass) * dt`, solve, then `position += speed * dt` with the new speed. |
| `FrictionSolver` | Holds while the needed impulse is at most `staticFriction * normalImpulse`. Above that it slides, with `dynamicFriction * normalImpulse`. |
| `ContactCache` | A point is the same as last step when both shapes and its `feature` (which corner or edge) match. It then starts with its old impulses. |
| `CCD` | Only for bodies with `fast` on. They move up to the first hit, and the next step solves that contact. |
| `SleepManager` | An island sleeps when all its bodies stay below `sleepSpeed` for `sleepDelay`. It wakes as a whole on a touch from an awake body, a force, a moved or removed neighbour, or a new gravity rule. |

## One step

```mermaid
sequenceDiagram
    participant World as PhysicsWorld
    participant Detect as Grid and Collision
    participant Cache as ContactCache
    participant Sleep as SleepManager
    participant Move as Integrator
    participant Solver as Solver and FrictionSolver
    participant CCD

    World->>Detect: which shapes touch?
    Detect-->>World: ContactManifolds
    World->>Cache: fill in the impulses of the last step
    World->>Sleep: build islands, wake the touched ones
    Sleep-->>World: awake islands
    World->>Move: moveSpeeds, gravity and forces
    World->>Solver: warmStart
    loop solverRounds
        World->>Solver: solveSpeeds, normal impulse then friction
    end
    World->>Cache: store the impulses
    World->>CCD: how far can fast bodies go?
    World->>Move: movePlaces
    World->>Solver: solveOverlap, without adding speed
    World->>Sleep: count still time, put islands to sleep
    World->>World: collect touches
```

## Engine side

```mermaid
classDiagram
    direction LR
    class Engine {
        +physics() PhysicsManager
    }
    class PhysicsManager {
        -unique_ptr~PhysicsWorld~ m_world
        -float m_timeLeft
        +update(Scene live, dt)
        +setGravity(GravityRule)
        +gravityAt(position) vec3
        +add(RigidBody)
        +add(Collider)
        +remove(RigidBody)
        +remove(Collider)
        +raycast(origin, direction, distance, mask) ObjectHit
        +overlapSphere(center, radius, mask) vector~GameObject_ptr~
    }
    class ObjectHit {
        <<struct>>
        +GameObject_ptr object
        +float distance
        +vec3 point
        +vec3 normal
    }
    class Component {
        <<struct>>
        +Object_ptr owner
        +fixedUpdate(dt)
        +touchStarted(Collider other)
        +touchEnded(Collider other)
    }
    class RigidBody {
        +float mass
        +bool kinematic
        +float gravityScale
        +float drag
        +float angularDrag
        +bool fast
        +bool canSleep
        +vec3 startVelocity
        -BodyId body
        +velocity() vec3
        +setVelocity(velocity)
        +addForce(force)
        +addImpulse(impulse)
        +addTorque(torque)
        +wake()
        +asleep() bool
    }
    class Collider {
        +string shape
        +vec3 halfSize
        +float radius
        +vec3 center
        +vec3 rotation
        +float staticFriction
        +float dynamicFriction
        +float rollingFriction
        +float bounce
        +int layer
        +int mask
        +bool sensor
        -ShapeId id
    }
    class PhysicsWorld {
        <<library>>
    }

    Engine *-- PhysicsManager
    PhysicsManager *-- PhysicsWorld
    PhysicsManager ..> ObjectHit : gives back
    Component <|-- RigidBody
    Component <|-- Collider
    RigidBody --> PhysicsManager : registers with
    Collider --> PhysicsManager : registers with
```

## One frame

```mermaid
sequenceDiagram
    participant Engine
    participant Scene as Live scene
    participant Manager as PhysicsManager
    participant World as PhysicsWorld

    Engine->>Scene: update(dt)
    Engine->>Manager: update(live, dt), not when paused
    loop every 1/60 s that has passed
        Manager->>Scene: fixedUpdate(1/60)
        Manager->>World: places of objects the game moved
        Manager->>World: step(1/60)
        Note over World: asks the gravity rule for each awake dynamic body
        World-->>Manager: places of awake dynamic bodies
        Manager->>Scene: writes them into the transforms
        World-->>Manager: touches()
        Manager->>Scene: touchStarted, touchEnded
    end
    Engine->>Engine: draw
```
