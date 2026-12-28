#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;

// one matrix per copy, all sent at once. gl_InstanceID says which copy this is
layout (std430, binding = 0) readonly buffer Models { mat4 models[]; };

uniform mat4 view;
uniform mat4 projection;

out vec2 TexCoords;

void main()
{
    TexCoords = aTexCoords;
    gl_Position = projection * view * models[gl_InstanceID] * vec4(aPos, 1.0);
}
