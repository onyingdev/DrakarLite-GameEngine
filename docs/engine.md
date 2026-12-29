# Engine

The engine is the central hub. It owns the managers (files, input, scenes), the world, the editor, the window and the renderer. This is where the main loop lives `frame()` , updates and draw commands are called.

Scripts and editor code reach the managers via engine instance, for example `Engine::instance().files()`. Scripts have shortcuts for the two most common ones: `input()` and `world()`. Components can use the instance as well.

## Overview

```mermaid
flowchart TD
    main["main.cpp"] -->|"creates, init(), run()"| engine["Engine"]

    engine --> files["FileManager<br/>files()"]
    engine --> input["InputManager<br/>input()"]
    engine --> scenes["SceneFiles<br/>scenes()"]
    engine --> world["World<br/>world()"]
    engine --> editor["Editor<br/>editor()"]
    engine --> window["IWindow<br/>window()"]
    engine --> renderer["IRenderer<br/>renderer()"]

    world --> scene["Scenes<br/>root, live, tools"]
    scene --> objects["Objects"]
    objects --> components["Components"]
    objects --> scripts["Scripts"]
    editor --> panels["Panels"]

    scripts -.->|"Engine::instance()"| engine
    panels -.->|"Engine::instance()"| engine
```

## Integration

Anything that many parts of the engine or game need to reach should generally be owned by the engine. Ex: a sound manager would load and play sounds for any script, with one place to control volume and how many play at once. `SceneFiles` already works this way: it loads each object, scene and model once and shares it.

To add a manager:
1. Add it as a member in `engine.h`, below anything it depends on, with an access function like `input()`.
2. Set it up in `init()`.
3. If it needs to run every frame, call its update from `frame()`.

Something that only needs to run constantly, without being used by others, can be an `EngineScript`. Check scripts.md