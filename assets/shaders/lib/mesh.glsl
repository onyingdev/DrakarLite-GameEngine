// what a vertex shader gets from the model and its object
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

layout (std430, binding = 0) readonly buffer Models { mat4 models[]; };
uniform bool instanced;   // off = use model, for a single object
uniform mat4 model;

// from the model's own space to the world. objectMatrix()[3].xyz is the object's position
mat4 objectMatrix()
{
    if (instanced) return models[gl_InstanceID];
    return model;
}
