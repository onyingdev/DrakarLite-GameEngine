# Minecraft village Entity System DEMO

This demo provides a demo of entity system on the engine, still needs some work and optimisation, performance with 10.000 zombie entities on ryzen 5600x runs smoothly at 120+ fps, each zombie has a path finding system, health and attack behaviour.
The demo includes a crude building system. You can modify amount of entities on /assets/scenes/demos/MC-village-demo.scn, modify the count number for each, the count won't exceed the number on reserve, keep that in mind.

## Usage

Use the release build, it runs much better. Run everything from the root of the project, the engine looks for `assets` and `app` there.

Windows (MinGW):
```powershell
cmake -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j
.\build-release\DrakarLite.exe
```

Linux:
```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j
./build-release/DrakarLite
```

The demo opens by default. To open another scene, change this line in `app/Config/settings.yaml` (you can also load it from engine, creating new scene not implemented yet):
```yaml
scene: assets/scenes/demos/MC-village-demo.scn
```

Press the play button in the toolbar to start the demo. Place your golems and barriers, then press Space to send the first wave.
You win a wave when all zombies are dead, and lose when all villagers are.

## Controls

| Key | Action |
| --- | --- |
| Space | Start a wave. During a wave: stop it and reset everything |
| Left click | Place an iron golem, or a barrier when barrier mode is on |
| B | Barrier mode on/off (20 barriers, zombies can break them) |
| N | Permanent barrier mode on/off (5 barriers, unbreakable) |
| R | Rotate the next barrier |
| Arrow keys, or right click + drag | Move the camera |
| Middle click + drag | Turn the camera |
| Mouse wheel | Zoom |
| F11 | Windowed / borderless |

Play, stop and pause are buttons in the toolbar at the top. To quit, use File > Quit or the X in the top right corner.

The keys can be changed in `app/Config/input.yaml` (demo and camera) and `app/Config/engine_input.yaml` (engine).
