# Input 

Input is an engine manager controlled by InputManager, has an agnostic input device interface scalable for any device/hardware, but you will have to add new devices to the window's `createInputDevices()`.

## How to bind

There is mainly 2 input yaml files, engine_input.yaml for editor and game dev systems and input.yaml used for gameplay and scripts. If gameplay and editor bind the same key, both answer: the editor groups are in the `alwaysOn` list of engine_input.yaml, so no group can block them.

To bind create another input section, you can make groups to bind same keys.
WARNING: Groups are stacked and only answers the one on top, this is to avoid double input, like one press that starts the game and also makes the player jump, if you want to open another scene or menu you should build a transition (on one of the scripts) that opens and closes the group to avoid conflicts.

The keys can be the same, but each action needs its own name:

```yaml
actions:
  Gameplay:
    Jump: Space
  MainMenu:
    MenuStart: Space
```

```cpp
// main menu script
void start() override {
    input().open("Gameplay");   // first, so the menu ends up on top of it
    input().open("MainMenu");   // Gameplay stops answering
}

void tick(float dt) override {
    if (input().pressed("MenuStart")) input().close("MainMenu");   // Gameplay answers again
}
```

Don't close `Gameplay` yourself: the engine opens it again every frame while playing, and then it ends up on top of the menu.

A group stays open when you change scene with `world().open(...)`. Close `MainMenu` before that, or Gameplay stays blocked in the new scene.

A key that is still down when the menu closes counts for `held` and `value` in Gameplay right away, but not for `pressed` or `consume`. Use those two for anything that shares a key with a menu.

Scripts always refers to actions.

```cpp
void tick(float dt) override {
    const float move = input().value("MoveRight") - input().value("MoveLeft");   // -1 left, 1 right
    object()->transform.position.x += move * speed * dt;

    if (input().pressed("Jump")) jump();   // only the frame it goes down. held = as long as it is down
}
```

## Registering a new device

Currently the engine supports GLFW: mouse, keyboard and gamepad. To register a new one depends on the hardware, porting the engine to a console might not have GLFW or if we wanted to swap from it we could do it too, the easiest way would be to do a simple adapter for existing devices, else you have to create a new window and context. The new window also has to be created in `Engine::createWindow`, which always makes a `GLFWWindow` now.

```mermaid
classDiagram
    class IInputDevice {
        <<interface>>
        update()
        value(control)
        has(control)
        isDistance(control)
        connected()
    }
    class IWindow {
        <<interface>>
        createInputDevices()
    }
    class InputManager {
        devices
        actions
        update(time)
    }

    IInputDevice <|.. GLFWKeyboard
    IInputDevice <|.. GLFWMouse
    IInputDevice <|.. GLFWGamepad
    IInputDevice <|.. NewDevice : your adapter
    IWindow <|.. GLFWWindow
    IWindow <|.. NewWindow : only without GLFW

    IWindow ..> IInputDevice : creates
    InputManager "1" *-- "*" IInputDevice : owns
```