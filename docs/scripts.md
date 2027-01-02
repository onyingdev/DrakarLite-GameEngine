# Scripting

There are 2 distinct scripts on the engine, both extended from BaseScript, both are components and can be attached multiple scripts per object.

## Script

The regular scripts applies only during gameplay, the engine has this hardcoded.

## EngineScript

EngineScripts works the same way a regular gameplay script works, the difference is that its aimed for objects build for editor itself like the camera navigation which is a game object. Future version will exclude engine scripts from release build.

## Overview


```mermaid
classDiagram
    class Component {
        owner
        copy
        fields(f)
        start()
        update(dt)
        onDestroy()
        draw(world, shader)
    }
    class ScriptBase {
        enabled
        tick(dt)
        canRun()
        update(dt)
        object()
        pool()
        scene()
        findScene(name)
        input()
        world()
    }
    class Script {
        canRun() only while playing
    }
    class EngineScript {
        canRun() always
    }

    Component <|-- ScriptBase
    ScriptBase <|-- Script
    ScriptBase <|-- EngineScript
    Script <|-- PlayerScript
    Script <|-- FollowScript
    EngineScript <|-- PlayControls
    EngineScript <|-- ViewportCamera
    EngineScript <|-- MouseTurn
```

### Functions

| Function | What it does |
| --- | --- |
| `tick(dt)` | Write the code in here, whatever is inside gets called every frame. |
| `canRun()` | Says whether the script may run. Usually you don't have to touch this one, but you can override the rule if needed, check ViewportCamera. |
| `copy` | From `Component`. Each time we press Play the engine copies the scripts, so the game changes the copy and Stop can go back to the original. This is automatic, you never write or call it. |
| `fields(f)` | From `Component`. Lists the values a scene or object file may set. The inspector shows the same list. Optional. |
| `start()` | From `Component`. Runs once at the start of the script or at the start of the engine, or when its object is spawned. Optional. |
| `onDestroy()` | From `Component`. Runs just before its object is deleted with `destroy()`, for example to play a sound. Not when the game stops. Optional. |

| Function | Returns |
| --- | --- |
| `object()` | The game object the script sits on. Null on a canvas object or EntityObjects. |
| `pool()` | The EntityObjects the script sits on, to reach its entities. Null on the other object types, so check it first. |
| `scene()` | The scene the script is in. |
| `findScene(name)` | The main scene or one nested in it, by name, or null. |
| `input()` | The input manager. |
| `world()` | The world, to start, stop or pause the game. Future functions may add more complexity. |

`update(dt)` is called by the engine and can't be overridden in a script. It calls `tick(dt)` when `enabled` is true and `canRun()` allows it. Set `enabled` to false to pause a single script.

## Finding objects

| Call | Searches |
| --- | --- |
| `scene().find("door")` | The scene the script is in. |
| `findScene("garage")->find("door")` | Another scene, by name. `findScene` returns null if there is no scene with that name, so check it first. |
| `world().active().find("door")` | The main scene, from anywhere. An `EngineScript` needs this one to reach the game, because its own scene is the tools scene. |

```cpp
// an object in the script's own scene
GameObject* door = scene().find("door");

// an object in another scene
if (Scene* garage = findScene("garage")) {
    GameObject* car = garage->find("shownCar");
}
```

All of them return the first match. If the same scene is placed twice, `findScene` always gives the first one.

`scene()` is the scene the script is in. `object()->scene` is something else: the scene its object holds.

## Changing how an object looks

A script can change the values of its material, for example `mesh->values["uExplode"] = 0.5f;`. Check materials.md

## Creating and deleting objects

| Call | What it does |
| --- | --- |
| `scene().spawn("assets/objects/bullet.gobj")` | Makes a new object from a file and returns it. Null if the file can't be loaded. |
| `scene().spawn(*other)` | Makes a copy of another object, as it is right now. |
| `object()->destroy()` | Deletes the object, with its children and nested scene. Works on any game object, not only the script's own. |

```cpp
// shoot
if (GameObject* bullet = scene().spawn("assets/objects/bullet.gobj")) {
    bullet->transform.position = object()->transform.position;
}

// the bullet's script: gone when it hits something
void onTriggerEnter(HurtBoxComponent& other) override {
    object()->destroy();
}
```

Both wait until the end of the frame, so they are safe anywhere in a script:

- A spawned object can be changed right away, but `find` only sees it after this frame. Its `start()` runs at the end of the frame, so it sees the values you set. Its first `tick` is in the next frame.
- A destroyed object stays until the end of the frame, so it can still be updated or touched once more. Calling `destroy()` twice does no harm.
- Stop throws away everything that was spawned, and brings back everything that was destroyed.

This is only for game objects. Entities have their own `create` and `destroy`, in `pool()->entities`.

### Remembering another object

A normal pointer doesn't know when its object is deleted, and using it after that crashes. Use a `Ref` for everything you keep longer than one function. It becomes null by itself:

```cpp
struct TurretScript : Script {
    Ref<GameObject> target;          // also works for components: Ref<PlayerScript>

    void start() override { target = scene().find("player"); }

    void tick(float dt) override {
        if (!target) return;         // never found, or deleted
        const glm::vec3 way = target->transform.position - object()->transform.position;
    }
};
```

A component on the script's own object is fine as a normal pointer, they are deleted together.
