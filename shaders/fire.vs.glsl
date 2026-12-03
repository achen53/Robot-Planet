#version 330 core
in vec3 in_position;
in vec2 in_texcoord;
uniform mat3 transform;
uniform mat3 projection;
out vec2 texcoord;

void main() {
    texcoord = in_texcoord;
    vec3 position = projection * transform * vec3(in_position.xy, 1.0);
    gl_Position = vec4(position.xy, in_position.z, 1.0);
}
