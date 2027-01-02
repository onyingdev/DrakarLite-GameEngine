# Materials and shaders

The engine makes use of a material system to render the lighting and shader effects, by default it uses a primitive shader `lit`. They are applied per each mesh component. A mesh without a material uses `lit` as it is. For a look of your own, create a `.mat` file and name it in the mesh:

```yaml
- Mesh: { model: assets/models/MC-golem/golem.glb, material: assets/materials/sway.mat }
```
```yaml
  - name: hologram
    position: [4.5, 0, 0]
    components:
      - Mesh: { model: assets/models/MC-villager/villager.glb, material: assets/materials/hologram.mat }
```

It works the same on a GameObject, a CanvasObject and EntityObjects.

The scene `assets/scenes/materials.scn` shows one object for each example below.

## The .mat file

```yaml
vertex: assets/shaders/sway.glsl         # moves the points
geometry: assets/shaders/explode.glsl    # changes or adds triangles
fragment: assets/shaders/pulse.glsl      # the color of a pixel
shading: toon                            # lambert (default), toon or unlit
values:
  uSwaySpeed: 1.5
  uSwayAmount: 0.15
  uBottom: 0
  uExplode: 0.5
  uGlow: [0.6, 0.15, 0]
  uPulseSpeed: 3
```

Every line is optional. The three files are small pieces that the engine puts in its own shader, so the light and gamma keep working.
The file extension doesn't matter. We use `.glsl` for these pieces, and `.vs`, `.gs` and `.fs` for complete shaders. The three pieces run first, then `shading` decides how the result is lit.

| Line | The function to write in the file | Example |
| --- | --- | --- |
| `vertex` | `void changeVertex(inout Vertex v)` | `sway.glsl` |
| `geometry` | `void changeGeometry(Vertex a, Vertex b, Vertex c)` | `explode.glsl` |
| `fragment` | `void changeFragment(inout Fragment f)` | `pulse.glsl` |

You simply write the sections of vertex, fragment or geometry inside those functions.

| Type | What is in it |
| --- | --- |
| `Vertex` | `position`, `normal`, `uv`. In the model's own space for `vertex`, in the world for `geometry`. |
| `Fragment` | `position` and `normal` in the world, `uv`, `color` (starts as the texture's color) and `glow` (added after the light). |

- **`geometry` only draws what it's told to:** call `addTriangle(a, b, c)` for every triangle, and none to hide it. More than 4 needs a `#define MAX_TRIANGLES 8` in the file, with your own number.
- **`geometry` is slow on many copies:** it runs for every triangle of every copy. Use `vertex` for crowds when you can.
- **`fragment` can leave pixels out** with `discard`, to make holes.

### Shading

| Value | Look |
| --- | --- |
| `lambert` | Normal light. |
| `toon` | The light in 3 steps, like a cartoon, this is more of test usage. |
| `unlit` | No light or shade, only the color. |

### Values

Every name under `values` sets the `uniform` with that name. Your shader has to declare it too, like `uniform float uSwaySpeed;`. Give every uniform a value here, the engine doesn't fill in the ones you leave out.

| In the file | In the shader |
| --- | --- |
| `1.5` | `uniform float` |
| `true` or `false` | `uniform bool` |
| `[1, 0.5]`, `[1, 0.5, 0]`, `[1, 0.5, 0, 1]` | `uniform vec2`, `vec3`, `vec4` |

There is no `int`, use a `float`.

The three pieces can always use these: `time` (seconds since the engine started), `cameraPosition`, `view`, `projection`, `toLight`, `ambient` and `gamma`. Don't use those names for your own values. A `vertex` piece also has `objectMatrix()`, and `objectMatrix()[3].xyz` is the object's position. The names `model`, `instanced` and `texture_diffuse` (the model's own texture) are taken too.

### Textures

Every name under `textures` is an image for a `sampler2D` in your shader. The example is `dissolve.mat`:

```yaml
fragment: assets/shaders/dissolve.glsl
values:
  uDissolve: 0.5
textures:
  uNoise: assets/textures/noise.png
```
```glsl
uniform sampler2D uNoise;
uniform float uDissolve;

void changeFragment(inout Fragment f)
{
    if (texture(uNoise, f.uv).r < uDissolve) discard;
}
```

- PNG, JPG, BMP and TGA work. Each image is loaded once, however many materials use it.
- The image repeats when `uv` goes past 1, so `f.uv * 4.0` shows it 4 times in each direction.
- The numbers arrive exactly as they are in the file, which is right for noise and masks. For a picture with colors, write `f.color = pow(texture(uPicture, f.uv).rgb, vec3(gamma));`, or it looks too bright.
- An image that can't be loaded is pink, and the terminal says why.
- A complete shader can use them too. Slot 0 is the model's texture, the engine picks the others, so don't write a `binding` for yours.
- A script can't change a texture, only values.

## Changing a value from a script

```cpp
#include "Components/MeshComponent.h"

void tick(float) override {
    auto* mesh = owner->getComponent<MeshComponent>();
    if (mesh) mesh->values["uExplode"] = 0.5f;
}
```

- `owner` is the object the script is on. It works on every object type, `object()` is null on a CanvasObject and EntityObjects.
- It only changes this object, the others keep the value from the file.
- The name must be under `values` in the `.mat` file, or nothing happens.
- Write `0.5f` and not `0.5`, and `glm::vec3(1.0f, 0.0f, 0.0f)` for a list of 3.
- All entities in a pool share the same values.

## A complete shader of your own

First give it a name in `app/Render/shaders.yaml`:

```yaml
hologram:
  vertex: assets/shaders/hologram.vs
  geometry: assets/shaders/hologram.gs   # optional
  fragment: assets/shaders/hologram.fs
```

Then use that name in a material:

```yaml
shader: hologram
values:
  uColor: [0.2, 0.9, 1]
```
This overrides the engines default lit shading and uses you material vertex and fragment shader. Useful if you want built your own light shader, else use one of the engines shader preset.

- These files have their own `#version 460 core` and `main`.
- `#include "assets/shaders/lib/frame.glsl"` gives you the camera, sun and `time`. Without it those names aren't there.
- `#include "assets/shaders/lib/mesh.glsl"` in the vertex shader gives you the points and `objectMatrix()`. Use that one, then it works for entities too.
- The texture is `layout (binding = 0) uniform sampler2D`, with any name.
- Textures are in light colors, not screen colors, so end with `pow(color, vec3(1.0 / gamma))`.
- `vertex`, `geometry`, `fragment` and `shading` in the `.mat` are only for `lit`.

Note that `shaders.yaml` can also replace the `lit` shader itself. That one MUST work, or the engine doesn't start.

## When something is wrong

The terminal shows the message from the graphics driver. It names files by number, and the line above it says which number is which file:

```
[GLShader] fragment, 0 = assets/shaders/basic.fs, 1 = assets/shaders/lib/frame.glsl, 2 = assets/shaders/pulse.glsl:
2(7) : error C1503: undefined variable "uGlw"
```

Here it's line 7 of `pulse.glsl`. The mesh is drawn with the normal shader until it's fixed.

Files are only read once, so a change needs a restart.

## Not in the engine yet

| Feature | Why not |
| --- | --- |
| A different texture per object | Textures belong to the `.mat`, make a second one for now. |
| Realistic shading (roughness and metal) | Models only load their color texture for now. |
| Shadows | The engine has none. They should run `changeVertex` too, so the shadow moves along. |
| Reloading while running | Later. |
