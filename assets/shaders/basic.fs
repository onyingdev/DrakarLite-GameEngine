#version 460 core
#include "assets/shaders/lib/frame.glsl"

in Surface { vec3 position; vec3 normal; vec2 uv; } surface;
out vec4 FragColor;

layout (binding = 0) uniform sampler2D texture_diffuse;

struct Fragment {
    vec3 position;   // in the world
    vec3 normal;     // which way it faces, length 1
    vec2 uv;
    vec3 color;      // starts as the texture's color
    vec3 glow;       // added after the light, so it also shows in the dark
};

// a material's "fragment:" file: void changeFragment(inout Fragment f)
#piece fragment

void main()
{
    vec4 picture = texture(texture_diffuse, surface.uv);
    Fragment f = Fragment(surface.position, normalize(surface.normal), surface.uv, picture.rgb, vec3(0.0));
#ifdef FRAGMENT_PIECE
    changeFragment(f);
#endif

#ifdef SHADING_UNLIT
    float light = 1.0;
#else
    float sun = max(dot(f.normal, normalize(toLight)), 0.0);
#ifdef SHADING_TOON
    sun = ceil(sun * 3.0) / 3.0;
#endif
    float light = ambient + (1.0 - ambient) * sun;
#endif

    FragColor = vec4(pow(f.color * light + f.glow, vec3(1.0 / gamma)), picture.a);
}
