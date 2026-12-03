#version 330

in vec2 in_position;

out vec2 v_localPos;

uniform mat3 transform;
uniform mat3 projection;

void main()
{
    v_localPos = in_position * 2.0;

    vec3 pos = projection * transform * vec3(in_position, 1.0);

    gl_Position = vec4(pos.xy, 0.0, 1.0);
}