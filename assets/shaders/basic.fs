#version 460 core
in vec2 TexCoords;
in vec3 Normal;
out vec4 FragColor;

uniform sampler2D texture_diffuse;

// one sun for everything, like daylight: the same direction everywhere
const vec3  toLight = normalize(vec3(0.4, 1.0, 0.6));   // from the surface towards the sun
const float ambient = 0.35;                             // light in the shade, so it isn't black

void main()
{
    vec4 color = texture(texture_diffuse, TexCoords);

    // 1 = faces the sun, 0 = sideways or turned away
    float sun = max(dot(normalize(Normal), toLight), 0.0);
    float light = ambient + (1.0 - ambient) * sun;

    FragColor = vec4(color.rgb * light, color.a);
}