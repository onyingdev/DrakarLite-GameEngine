#version 460 core
// draws only the edges of every triangle
layout (triangles) in;
layout (line_strip, max_vertices = 4) out;

in  vec3 cornerPosition[];
out vec3 worldPosition;

void main()
{
    for (int i = 0; i < 4; i++) {
        worldPosition = cornerPosition[i % 3];
        gl_Position   = gl_in[i % 3].gl_Position;
        EmitVertex();
    }
    EndPrimitive();
}
