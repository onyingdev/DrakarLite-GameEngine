#version 460 core
// a complete shader of its own, listed in app/Render/shaders.yaml
#include "assets/shaders/lib/frame.glsl"
#include "assets/shaders/lib/mesh.glsl"

out vec3 cornerPosition;

void main()
{
    vec4 world = objectMatrix() * vec4(aPos, 1.0);
    cornerPosition = world.xyz;
    gl_Position = projection * view * world;
}
