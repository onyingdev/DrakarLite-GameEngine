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
| `start()` | From `Component`. Runs once at the start of the script or at the start of the engine. Optional. |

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
