#version 450 core

// Soft puffs of smoke: flat squares turned to face the camera.

layout(location = 0) in vec3 aCentre;
layout(location = 1) in vec2 aCorner; // -1 to 1 across the square
layout(location = 2) in vec2 aSizeAndDensity;

uniform mat4 uViewProjection;
uniform vec3 uRight; // of the camera
uniform vec3 uUp;

out vec2 vCorner;
out float vDensity;
out vec3 vWorldPosition;

void main() {
    vec3 position = aCentre + (uRight * aCorner.x + uUp * aCorner.y) * aSizeAndDensity.x;
    vCorner = aCorner;
    vDensity = aSizeAndDensity.y;
    vWorldPosition = position;
    gl_Position = uViewProjection * vec4(position, 1.0);
}
