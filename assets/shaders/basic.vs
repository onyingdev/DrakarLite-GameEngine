#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;

// many copies in one call: one matrix per copy, gl_InstanceID says which copy this is
layout (std430, binding = 0) readonly buffer Models { mat4 models[]; };
uniform bool instanced;   // off = use model, for a single object

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec2 TexCoords;

void main()
{
    TexCoords = aTexCoords;
    mat4 world = model;
    if (instanced) world = models[gl_InstanceID];
    gl_Position = projection * view * world * vec4(aPos, 1.0);
}