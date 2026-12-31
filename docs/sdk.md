# SDK

The SDK is the engine as ready-made libraries, plus a small project to start a game in. A game made with it doesn't compile the engine, only its own scripts.

## Making it

On Windows, in the engine's folder:

```powershell
cmake -B build-sdk -G "MinGW Makefiles" -DDRAKAR_SDK=ON
cmake --build build-sdk -j
cmake --install build-sdk                                  # makes dist/DrakarLiteSDK
cpack --config build-sdk/CPackConfig.cmake -B build-sdk    # optional: the same as a .zip
```

On Linux it's the same without `-G "MinGW Makefiles"`, and the archive is a `.tar.gz`. An SDK only works on the system it was made on, so Windows and Linux each need their own. On Linux, make it on the oldest version you want to support.

`cmake --install` replaces files but never deletes any. Delete `dist/DrakarLiteSDK` first after removing files from the engine.

## What is inside

```
DrakarLiteSDK/
    CMakeLists.txt    builds the game
    app/              settings and keys
    assets/           scenes, models, shaders and scripts
    sdk/              the engine. For a newer one, replace this folder
        bin/          the libraries the game runs with
        lib/          Windows only: what the game links with
        include/      all headers of the engine, and glm, ImGui, GLFW and glad
        docs/
        licenses/     of the libraries inside the engine
        main.cpp      starts the engine
        DrakarSDK.cmake
```

Everything outside `sdk/` belongs to the game. `Testing` isn't part of the SDK.

## Making a game

Needs CMake 3.25 and GCC, at least the version the SDK was made with. On Windows that is the UCRT64 one from MSYS2, Visual Studio's compiler doesn't work.

```powershell
cmake -B build -G "MinGW Makefiles"
cmake --build build -j
.\build\MyGame.exe
```

Start it from the game's folder, not from inside `build`: it looks for `app/` and `assets/` in the folder you are in. That way the editor saves to your real files.

A new `.cpp` in `assets/scripts` is found by itself. How to write one is in [scripts.md](scripts.md).

To give the game to players:

```powershell
cmake --install build --prefix dist
```

`dist/` has everything the game needs, and works on a computer without GCC. The editor is still in it, there is no version of the engine without it yet.

## Optimisation

| What | Why |
| --- | --- |
| `-O3` | Used when no build type is given. |
| `-march=x86-64-v3` | Uses the newer processor instructions (AVX2), for Intel from about 2013 and AMD from about 2015. On an older one the game doesn't start. `-DDRAKAR_CPU=x86-64-v2` makes an SDK for those too. |
| `-fno-math-errno`, `-fno-trapping-math` | Faster maths with the same results. |
| One big file | The engine code that runs every frame is compiled together, so the compiler can inline from one file into another. |
| LTO | The same for the scripts, in the game. Not for the engine: on Windows the game would crash when it starts. |

The game gets the same options from `DrakarSDK.cmake`. It needs them, because the entity loops and glm are in headers and are compiled in the game.
