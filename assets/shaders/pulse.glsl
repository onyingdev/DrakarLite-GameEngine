// for a material's "fragment:". Glows on and off
uniform vec3  uGlow;
uniform float uPulseSpeed;

void changeFragment(inout Fragment f)
{
    f.glow = uGlow * (0.5 + 0.5 * sin(time * uPulseSpeed));
}
