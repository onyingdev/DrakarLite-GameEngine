// for a material's "fragment:". Glows on and off
uniform vec3  uGlow;
uniform float uPulseSpeed;

void changePixel(inout Pixel p)
{
    p.glow = uGlow * (0.5 + 0.5 * sin(time * uPulseSpeed));
}
