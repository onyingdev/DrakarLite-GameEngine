#version 460 core
in vec2 TexCoords;
in vec3 Normal;
out vec4 FragColor;

uniform sampler2D texture_diffuse;

// one sun for everything, like daylight: the same direction everywhere. The engine sets these from render.yaml
uniform vec3  toLight = vec3(0.4, 1.0, 0.6);   // from the surface towards the sun
uniform float ambient = 0.35;                  // light in the shade, so it isn't black
uniform float gamma   = 2.2;

void main()
{
    vec4 color = texture(texture_diffuse, TexCoords);

    // 1 = faces the sun, 0 = sideways or turned away
    float sun = max(dot(normalize(Normal), normalize(toLight)), 0.0);
    float light = ambient + (1.0 - ambient) * sun;

    // the texture's colors were converted for the light maths, this converts them back for the screen
    FragColor = vec4(pow(color.rgb * light, vec3(1.0 / gamma)), color.a);
}