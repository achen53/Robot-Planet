#version 330

in vec2 texcoord;
out vec4 out_color;

uniform float ring_radius;     // wave.radius
uniform float ring_thickness;  // World units, e.g. 3.0
uniform vec3 ring_color;
uniform float opacity;         // 0 to 1

void main()
{
    // Work in world units so spacing and thickness stay constant.
    vec2 p = (texcoord * 2.0 - 1.0) * ring_radius;
    float distance_from_center = length(p);
    float aa = max(fwidth(distance_from_center), 0.0001);

    float mask = 0.0;
     
    for (int i = 0; i < 10; i++)
    {
        float radius = ring_radius - float(i) * 10.0;

        // Inner rings appear once there is room for them.
        if (radius <= 0.0) continue;

        float inner_radius = max(0.0, radius - ring_thickness);
        float outer_mask = 1.0 - smoothstep(radius - aa, radius, distance_from_center);

        float inner_mask = inner_radius > 0.0 ? smoothstep(
                inner_radius - aa,
                inner_radius + aa,
                distance_from_center
            ) : 1.0;

        mask = max(mask, outer_mask * inner_mask);
    }

    float alpha = mask * clamp(opacity, 0.0, 1.0);

    if (ring_radius <= 0.0 || ring_thickness <= 0.0)
        alpha = 0.0;

    out_color = vec4(ring_color, alpha);
}