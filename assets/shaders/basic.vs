#version 460 core
#include "assets/shaders/lib/frame.glsl"
#include "assets/shaders/lib/mesh.glsl"

struct Vertex { vec3 position; vec3 normal; vec2 uv; };   // here in the model's own space

out Surface { vec3 position; vec3 normal; vec2 uv; } surface;

// a material's "vertex:" file: void changeVertex(inout Vertex v)
#piece vertex

void main()
{
    Vertex v = Vertex(aPos, aNormal, aTexCoords);
#ifdef VERTEX_PIECE
    changeVertex(v);
#endif

    mat4 world = objectMatrix();
    surface.position = vec3(world * vec4(v.position, 1.0));
    surface.normal   = transpose(inverse(mat3(world))) * v.normal;
    surface.uv       = v.uv;
    gl_Position = projection * view * vec4(surface.position, 1.0);
}
