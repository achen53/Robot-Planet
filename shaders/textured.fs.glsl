#version 330

// From vertex shader
in vec2 texcoord;

// Application data
uniform sampler2D sampler0;
uniform vec3 fcolor;

// Normal sprites remain fully opaque by default.
uniform float sprite_opacity = 1.0;

// Normal sprites use (1, 1), while floors repeat across the map.
uniform vec2 uv_repeat;

// Output color
layout(location = 0) out vec4 color;

void main()
{
    color = vec4(fcolor, sprite_opacity) *
        texture(sampler0, texcoord * uv_repeat);
}