// for a material's "fragment:". Makes holes where the noise image is dark
uniform sampler2D uNoise;
uniform float uDissolve;   // 0 = whole, 1 = gone

void changeFragment(inout Fragment f)
{
    if (texture(uNoise, f.uv).r < uDissolve) discard;
}
