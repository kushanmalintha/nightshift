#version 450 core

// Static level geometry is already in world space.

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

uniform mat4 uViewProjection;

// The depth-only pass must land on exactly the same depths as the lit pass.
invariant gl_Position;

out vec3 vWorldPosition;
out vec3 vNormal;
out vec2 vUv;

void main() {
    vWorldPosition = aPosition;
    vNormal = aNormal;
    vUv = aUv;
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
