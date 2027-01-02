// for a material's "vertex:". Bends to the side like grass: the bottom stays, the top moves the most
uniform float uSwaySpeed;
uniform float uSwayAmount;
uniform float uBottom;   // the height that stays in place, in the model's own space

void changeVertex(inout Vertex v)
{
    float height = max(v.position.y - uBottom, 0.0);
    vec3  place  = objectMatrix()[3].xyz;
    v.position.x += sin(time * uSwaySpeed + place.x + place.z) * uSwayAmount * height;
}
