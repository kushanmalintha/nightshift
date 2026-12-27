#version 450 core

// Stores the distance from the light as a fraction of its range, so flat and cube maps
// are read the same way.

in vec3 vWorldPosition;

uniform vec3 uLightPosition;
uniform float uRange;

void main() {
    gl_FragDepth = clamp(distance(vWorldPosition, uLightPosition) / uRange, 0.0, 1.0);
}
