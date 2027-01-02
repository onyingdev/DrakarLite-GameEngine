#version 460 core
#include "assets/shaders/lib/frame.glsl"

in vec3 worldPosition;
out vec4 FragColor;

uniform vec3 uColor;

void main()
{
    float stripes = 0.6 + 0.4 * sin(worldPosition.y * 20.0 - time * 5.0);
    FragColor = vec4(pow(uColor * stripes, vec3(1.0 / gamma)), 1.0);
}
