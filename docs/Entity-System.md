# Entity System

WARNING: Entities are still a work in progress. This doc is bound to change.

The engine features an entity system for massive object behaviour control, the entities are store on a pool you can have different pools per entities and its owned by a scene. For bigger games, my recommendation is to have different scene layers, one to load and manage the entities separated from the scene of the game. Keep pools that have to push each other (`Solid`, see below) in the same scene, it doesn't work between scenes.

## Overview

```mermaid
flowchart TD
    scene["Scene"] -->|"owns"| pool["EntityObjects<br/>(the pool)"]

    pool -->|"owns, shared by all entities"| components["Components"]
    pool -->|"owns"| entities["Entities"]

    components --> mesh["Mesh"]
    components --> script["Script<br/>count, speed, maxHealth"]

    entities --> data["Private data, one per entity<br/>position, velocity, health"]

    script -.->|"creates them and hands out starting values"| entities
```

## How to create entities

Right now you can only define a pool of entities on a scene file, they have no dedicated file extension and are not a component, the pool is created on the entities section of a scene and a script creates the entities in it, their behaviour is primarely defined on the scripts.

```yaml
entities:
  - name: sparks
    position: [0, 1, 0]
    reserve: 2000                    # makes room up front, it's not a limit for create()
    components:
      - Mesh: { model: assets/models/Cube/Cube.gltf }   # the look of all of them
      - SparkSpawner: { count: 500 }
```

```cpp
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// your own data, any struct works
struct Lifetime { float left = 0.0f; };   // seconds

// runs once for the whole pool, not once per entity
struct SparkSpawner : Script {
    int count = 100;

    void fields(Fields& f) override { f.add("count", count); }

    void start() override {
        if (!pool()) return;   // it sits on a GameObject or CanvasObject
        Entities& entities = pool()->entities;

        for (int i = 0; i < count; i++) {
            const Entity spark = entities.create();

            Place place;
            place.position.x = i * 0.1f;   // relative to the pool
            place.scale = glm::vec3(0.05f);
            entities.add(spark, place);    // without a Place it isn't drawn

            entities.add(spark, Velocity{ glm::vec3(0.0f, 2.0f, 0.0f) });
            entities.add(spark, Lifetime{ 1.0f + i * 0.01f });
        }
    }

    void tick(float dt) override {
        if (!pool()) return;
        Entities& entities = pool()->entities;

        // every entity that has a Lifetime
        entities.each<Lifetime>([&](Entity spark, Lifetime& life) {
            life.left -= dt;
            if (life.left <= 0.0f) entities.destroy(spark);   // removed at the end of the pool's update
        });
    }
};

REGISTER_COMPONENT(SparkSpawner, "SparkSpawner");
```

Inside `each` you can change data, `destroy` and `sleep`, but not `create`, `add` or `remove`. Give every data struct a name no other script uses, two different structs with the same name can get mixed up.

## Data the engine uses

Add these to an entity and the engine does the rest:

| Data | What it does |
| --- | --- |
| `Place` | Position, rotation and scale, relative to the pool. Needed to be drawn, and by all the others. |
| `Velocity` | Moves it, in units per second. |
| `Spin` | Turns it around an axis, in degrees per second. |
| `Solid` | A circle on the ground, entities with this don't stand inside each other. |
| `SolidBox` | A wall for everyone with a `Solid`. |

Collider, HurtBox and Raycast are for GameObjects, they don't work per entity.
