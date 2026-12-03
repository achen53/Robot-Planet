#version 330

in vec2 v_localPos;

out vec4 fragColor;

uniform float opacity;
uniform vec3 particleColor;
uniform float edge_softness;

void main()
{
    float dist = length(v_localPos);

    // Soft smoke keeps its old edge; jam droplets use an almost solid edge.
    float softness = clamp(edge_softness, 0.001, 1.0);
    float alpha = 1.0 - smoothstep(1.0 - softness, 1.0, dist);
    alpha *= opacity;

    fragColor = vec4(particleColor, alpha);
}
