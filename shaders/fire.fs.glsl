#version 330 core

in vec2 texcoord;
out vec4 fragColor;

uniform float fade;

void main() {
    float radius = length(texcoord * 2.0 - 1.0);
    float disc = 1.0 - smoothstep(0.98, 1.0, radius);
    float rim = smoothstep(0.94, 0.98, radius);
    float alpha = disc * (0.45 + 0.4 * rim) * fade;
    fragColor = vec4(1.0, 0.45, 0.06, alpha);
}
