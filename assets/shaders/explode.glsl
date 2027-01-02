// for a material's "geometry:". Moves every triangle away from the surface
uniform float uExplode;   // how far

void changeGeometry(Vertex a, Vertex b, Vertex c)
{
    vec3 away = normalize(a.normal + b.normal + c.normal) * uExplode * (0.5 + 0.5 * sin(time));
    a.position += away;
    b.position += away;
    c.position += away;
    addTriangle(a, b, c);
}
