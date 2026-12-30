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
        find(name)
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
| `object()` | The game object the script sits on. Null on a canvas object. |
| `find(name)` | The first game object with that name in the main scene, or null. It always searches there, even if the script is in a nested scene or the tools scene. This will change, see Planned. |
| `input()` | The input manager. |
| `world()` | The world, to start, stop or pause the game. Future functions may add more complexity. |

`update(dt)` is called by the engine and can't be overridden in a script. It calls `tick(dt)` when `enabled` is true and `canRun()` allows it. Set `enabled` to false to pause a single script.

## Planned

Not in the engine yet. `find(name)` will be removed from scripts, because its name doesn't say which scene it searches. These replace it:

| Call | Searches |
| --- | --- |
| `scene().find("door")` | The scene the script is in. |
| `findScene("garage")->find("door")` | Another scene, by name. `findScene` returns null if there is no scene with that name, so check it first. |
| `world().active().find("door")` | The main scene, from anywhere. This one already works today. |

```cpp
// an object in the script's own scene
GameObject* door = scene().find("door");

// an object in another scene
if (Scene* garage = findScene("garage")) {
    GameObject* car = garage->find("shownCar");
}
```

`scene()` is the scene the script is in. `object()->scene` is something else: the scene its object holds.

When `find` is removed, two scripts have to change: `FollowScript` to `scene().find(target)`, and `MouseTurn` to `world().active().find(target)`, because it turns an object in the game.
