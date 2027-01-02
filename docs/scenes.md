# Scene

A scene holds GameObjects and CanvasObjects, and calls their `start` and `update`. It is loaded from a `.scn` file.

Any object can also hold another scene. That nested scene starts, updates and draws together with the object.

## Overview

```mermaid
flowchart TD
    files["SceneFiles"] -->|"loads from .scn"| scene["Scene"]
    engine["Engine::frame()"] -->|"update"| world["World"]
    world -->|"start, update"| scene

    scene -->|"start, update"| game["GameObjects"]
    scene -->|"start, update"| canvas["CanvasObjects"]

    engine -.->|"draw"| game
    engine -.->|"draws their content"| canvas

    game --> components["Components and scripts"]
    canvas --> components
    game -->|"can hold"| nested["Nested scene"]
    canvas -->|"can hold"| nested
```

Dotted arrows are drawing. A scene has no `draw`, so the engine goes through its objects and draws them.

## Functions

| Function | What it does |
| --- | --- |
| `start()` | Starts every object. |
| `update(dt)` | Updates every object. |
| `makeLive()` | Returns a separate copy to play with, so Stop can go back to the original. |
| `find(name)` | The first GameObject with that name, or null. Looks in children, but not in nested scenes or canvas objects. |
| `spawn(file)` | Makes a new GameObject while playing. Check scripts.md |
| `flush()` | Adds the spawned objects and deletes the destroyed ones. The world calls it at the end of every frame. |
| `findScene(name)` | This scene or the first one nested in it with that name, or null. Check scripts.md |

## Saving

**File > Save** or Ctrl+S writes every scene and object file that changed in the editor. It saves the original and not the playing copy, so what happens while playing is never saved.

- Only values that differ from the default are written.
- Comment lines at the top of a file stay. Other comments are lost when that file is saved.
- A file isn't saved if it was changed outside the engine, or if a part of it couldn't be read. The terminal says which one.

## Several scenes at once

The world has one main scene, and every other scene of the game is nested inside it (the tools scene is separate). All of them start, update and draw together. This works for several levels in one world, or for a 2D level where each layer is a scene:

```yaml
name: world
objects:
  - name: background                 # a layer
    position: [0, 0, -10]            # further back
    scene: assets/scenes/background.scn
  - name: gameplay
    scene: assets/scenes/level1.scn
  - name: foreground
    position: [0, 0, 2]              # in front
    scene: assets/scenes/foreground.scn
```

The main scene can also hold what has to survive a level change, like the player or the music.

## Planned

Not in the engine yet:

| Feature | Needed for |
| --- | --- |
| Load and unload a nested scene while playing | Changing levels, or loading areas as the player walks. |
| Show, hide or pause one scene | Switching a layer off, or freezing one level. |
| Layer order | See-through 2D sprites, where position `z` alone isn't reliable. |
