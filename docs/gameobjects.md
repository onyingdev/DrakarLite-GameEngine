# GameObjects

A GameObject is one thing in the 3D world: a car, a wall, a camera. By itself it is only a name and a place (position, rotation, scale). What it looks like and what it does comes from the components and scripts you put on it.

It can also hold child objects, which move along with it, and one nested scene.

## Overview

```mermaid
classDiagram
    class Object {
        name
        components
        scene
        inScene
        addComponent()
        getComponent()
    }
    class GameObject {
        transform
        children
        source
        parent
        worldMatrix()
        makeLive()
        start()
        update(dt)
        draw(parentWorld, shader)
        destroy()
    }
    class Transform3D {
        position
        rotation
        scale
        matrix()
        forward()
        right()
        up()
    }
    class Component {
        owner
        start()
        update(dt)
        draw(world, shader)
        onDestroy()
    }

    Object <|-- GameObject
    Object <|-- CanvasObject
    Object <|-- EntityObjects
    Component <|-- MeshComponent
    Component <|-- ScriptBase

    Scene "1" *-- "*" GameObject : owns
    Object "1" *-- "*" Component : owns
    GameObject "1" *-- "1" Transform3D : built in
    GameObject "1" *-- "*" GameObject : children
    GameObject "*" o-- "0..1" GameObject : source, shared .gobj
    Object "*" o-- "0..1" Scene : nested scene
```

CanvasObject is the version placed on the window, and EntityObjects is for thousands of similar things, check Entity-System.md.

## Placing one in a scene

Objects are written in a `.scn` file, under `objects`. Everything except the name has a default, so write only what you need:

```yaml
objects:
  - name: ramp
    position: [2, 0, -12]
    rotation: [26, 0, 0]             # degrees
    components:
      - Mesh: { model: assets/models/Cube/Cube.gltf }
    children:
      - name: lamp
        position: [0, 1.5, 0]        # relative to the ramp
```

## Reusing one

Like Unity's prefab system, we can use the same object many times, put it in its own `.gobj` file and point to it with `object`:

```yaml
objects:
  - name: carA
    object: assets/objects/car.gobj
    position: [-2, 0, 0]
  - name: carB
    object: assets/objects/car.gobj
    position: [2, 0, 0]
    components:
      - Player                       # only carB has this one
```

Change `car.gobj` and both cars change. Components and children written in the scene are added to the ones from the file. Transform always comes from the scene, and so does the name, unless you leave it out.

WARNING: Known limitation, a premade GameObject is shared data, meaning every time we start a scene they start with the values written on the .gobj (except for name and transform). Playing never changes the file, but editing a shared value on the inspector while stopped changes every object that uses it. To reuse the same object but keeping variants, leave the component that changes out of the .gobj and write it on each object directly on the scene file. Writing it on both adds it twice, it doesn't replace the value.

## Using one in a script

```cpp
void tick(float dt) override {
    object()->transform.position += object()->transform.forward() * speed * dt;

    if (auto* health = object()->getComponent<HealthComponent>()) {
        if (health->health <= 0.0f) object()->destroy();
    }
}
```

| Member | What it does |
| --- | --- |
| `transform` | Position, rotation in degrees and scale, relative to the parent. No rotation looks towards -Z. |
| `getComponent<T>()` | The first component of that type on this object, or null. Doesn't look in children. |
| `addComponent<T>()` | Adds a component and returns it. Its `start()` isn't called if the object has already started. |
| `worldMatrix()` | Where it is in the world, parents included. The position is `glm::vec3(worldMatrix()[3])`. Only correct while playing. |
| `parent` | The object it is placed under, or null. Only set while playing. |
| `destroy()` | Deletes it at the end of the frame, with its children and nested scene. Only while playing. |

To find, spawn or remember objects, check scripts.md.

## Play and Stop

Play copies every object with `makeLive()` and runs the copies. Stop throws the copies away, so the original is never changed by playing. Models and materials are not copied, all copies share them.

Each frame an object updates its components first, then its nested scene, then its children.
