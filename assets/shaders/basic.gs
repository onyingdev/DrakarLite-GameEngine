#version 460 core
// only used by materials with a "geometry:" file
#include "assets/shaders/lib/frame.glsl"

layout (triangles) in;

struct Vertex { vec3 position; vec3 normal; vec2 uv; };   // here in the world

in  Surface { vec3 position; vec3 normal; vec2 uv; } corners[];
out Surface { vec3 position; vec3 normal; vec2 uv; } surface;

void addTriangle(Vertex a, Vertex b, Vertex c)
{
    Vertex triangle[3] = Vertex[3](a, b, c);
    for (int i = 0; i < 3; i++) {
        surface.position = triangle[i].position;
        surface.normal   = triangle[i].normal;
        surface.uv       = triangle[i].uv;
        gl_Position = projection * view * vec4(triangle[i].position, 1.0);
        EmitVertex();
    }
    EndPrimitive();
}

// a material's "geometry:" file: void changeGeometry(Vertex a, Vertex b, Vertex c)
// it calls addTriangle for every triangle it wants to draw. More than 4 needs a #define MAX_TRIANGLES in it
#piece geometry

#ifndef MAX_TRIANGLES
#define MAX_TRIANGLES 4
#endif
layout (triangle_strip, max_vertices = MAX_TRIANGLES * 3) out;

void main()
{
    changeGeometry(Vertex(corners[0].position, corners[0].normal, corners[0].uv),
                   Vertex(corners[1].position, corners[1].normal, corners[1].uv),
                   Vertex(corners[2].position, corners[2].normal, corners[2].uv));
}
