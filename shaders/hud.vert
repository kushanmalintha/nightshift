#version 450 core

// 2D shapes given in pixels from the top left.

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec4 aColor;

uniform vec2 uScreen; // size in pixels

out vec4 vColor;

void main() {
    vColor = aColor;
    vec2 ndc = aPosition / uScreen * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
