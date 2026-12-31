# DrakarLite-GameEngine
Game Engine Demo project

This project is a lightweight game/graphics engine build on C++. Aims to be a quick and lightweight framework for testing game plugin development for its bigger cousin.
Also serves as an engine review.

Features (planned same as Drakar Engine):
- Modular engine core OK
- Game Components OK
- Scenes OK
- Forward and Deferred Rendering
- Clustered shading
- Modular Graphics API layer OK
- Modular Physics API layer
- Basic ImGUI for UI
- Simple Virtual File System (less complex than the original)
- Data Driven Objects

Graphics:
- Image based lighting
- Torrence BRDF

Other features (notes):
- 2D renderer
- Editor UI
- AssetManager and TextureManager
- VFS (filemanager)
- Sound and Physics (FMOD, FracturePhysics Engine)
- Runtime compilation

Compilation, execute on root:
```powershell
cmake -B build
cmake --build build -j
```

Release build (runs faster!):
```powershell
cmake -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j
```

SDK, the ready-made engine to make games in their own folder (see [docs/sdk.md](docs/sdk.md)):
```powershell
cmake -B build-sdk -G "MinGW Makefiles" -DDRAKAR_SDK=ON
cmake --build build-sdk -j
cmake --install build-sdk
```

Clean rebuild:
```powershell
Remove-Item -Recurse -Force build
cmake -B build -G "MinGW Makefiles"
cmake --build build -j
```



AI usage:
- Debugging
- Partial code review
- Language helper and assistance
- All architectural decisions has been made by hand and documented
