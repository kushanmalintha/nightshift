#version 450 core

in vec2 vCorner;
in float vDensity;
in vec3 vWorldPosition;

uniform vec3 uColor; // as shown on screen
uniform vec3 uCameraPosition;

out vec4 fragColor;

void main() {
    // Thins to nothing at the rim, and where the camera is about to pass through.
    float soft = 1.0 - smoothstep(0.2, 1.0, length(vCorner));
    float near = smoothstep(0.2, 1.2, distance(vWorldPosition, uCameraPosition));
    float alpha = vDensity * soft * near;
    if (alpha < 0.004) {
        discard;
    }
    // Every puff is one colour, so the order they are drawn in does not show.
    fragColor = vec4(uColor, alpha);
}
