// the same for every shader, sent once per camera. Has to match FrameValues in Material.h
// don't use these names for your own values
layout (std140, binding = 0) uniform Frame {
    mat4  view;
    mat4  projection;
    vec3  cameraPosition;
    float time;      // seconds since the engine started
    vec3  toLight;   // towards the sun, any length
    float ambient;   // light in the shade, so it isn't black
    float gamma;
};
