# Physics Engine API

Draft, not in the engine yet.

## Library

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
        +float friction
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
    class Grid {
        <<internal>>
        +nearby(box) shapes
    }
    class Collision {
        <<internal>>
        +check(Shape a, Shape b) Contact
    }
    class Contact {
        <<internal>>
        +vec3 direction
        +float depth
        +vector~vec3~ points
    }
    class Shape {
        <<abstract>>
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
    class Solver {
        <<internal>>
        +solve(contacts, bodies, dt)
    }

    PhysicsWorld *-- WorldSettings
    WorldSettings o-- "0..1" GravityRule : asked for every dynamic body
    PhysicsWorld *-- Grid : finds pairs that are close
    PhysicsWorld *-- Collision : checks each pair exactly
    PhysicsWorld "1" *-- "many" Shape : makes from ShapeSettings
    Collision ..> Shape : asks farthest and face
    Collision ..> Contact : gives back
    Solver ..> Contact : pushes along direction, by depth
    Shape <|-- AABB
    Shape <|-- OBB
    Shape <|-- Sphere
    Shape <|-- Ball
    Shape <|-- Plane
    PhysicsWorld *-- Solver : pushes them apart
    PhysicsWorld ..> Touch : gives back
    PhysicsWorld ..> RayHit : gives back
    PhysicsWorld ..> BodySettings : makes a body from
    PhysicsWorld ..> ShapeSettings : makes a shape from
    PhysicsWorld ..> BodyMotion
    BodySettings *-- BodyPlace
    BodySettings --> BodyType
    ShapeSettings --> ShapeKind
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
        +vec3 startVelocity
        -BodyId body
        +velocity() vec3
        +setVelocity(velocity)
        +addForce(force)
        +addImpulse(impulse)
        +addTorque(torque)
    }
    class Collider {
        +string shape
        +vec3 halfSize
        +float radius
        +vec3 center
        +vec3 rotation
        +float friction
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
        Note over World: asks the gravity rule for each dynamic body
        World-->>Manager: places of dynamic bodies
        Manager->>Scene: writes them into the transforms
        World-->>Manager: touches()
        Manager->>Scene: touchStarted, touchEnded
    end
    Engine->>Engine: draw
```
