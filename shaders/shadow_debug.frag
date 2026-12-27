#version 450 core

// Shows a shadow map: black is at the light, white is at its range or beyond.

in vec2 vUv;

layout(binding = 1) uniform sampler2DArray uFlatMaps;
layout(binding = 2) uniform samplerCubeArray uCubeMaps;

uniform bool uCube;
uniform int uLayer;
uniform int uFace;

out vec4 fragColor;

// The direction OpenGL maps to the point (s, t) of a cube face.
vec3 faceDirection(int face, vec2 st) {
    if (face == 0) return vec3(1.0, -st.y, -st.x);
    if (face == 1) return vec3(-1.0, -st.y, st.x);
    if (face == 2) return vec3(st.x, 1.0, st.y);
    if (face == 3) return vec3(st.x, -1.0, -st.y);
    if (face == 4) return vec3(st.x, -st.y, 1.0);
    return vec3(-st.x, -st.y, -1.0);
}

void main() {
    float depth = uCube
        ? texture(uCubeMaps, vec4(faceDirection(uFace, vUv * 2.0 - 1.0), uLayer)).r
        : texture(uFlatMaps, vec3(vUv, uLayer)).r;
    fragColor = vec4(vec3(depth), 1.0);
}
