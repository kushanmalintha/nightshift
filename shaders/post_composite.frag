#version 450 core

// The scene in linear light to the picture on screen. The same maths is in render/color.cpp.

layout(binding = 0) uniform sampler2D uScene;
layout(binding = 1) uniform sampler2D uDepth;
layout(binding = 2) uniform sampler2D uBloom;

uniform float uKnee;
uniform float uBloomStrength;
uniform float uSaturation;
uniform float uContrast;
uniform vec3 uShadowTint;
uniform vec3 uHighlightTint;

in vec2 vUv;
out vec4 fragColor;

float luminance(vec3 color) {
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

// Unchanged up to the knee, so that dark and middle tones are as the lamps left them.
vec3 toneMap(vec3 linear) {
    float peak = max(linear.r, max(linear.g, linear.b));
    if (peak <= uKnee) {
        return linear;
    }
    float room = 1.0 - uKnee;
    float rolled = uKnee + room * (1.0 - exp(-(peak - uKnee) / room));
    return linear * (rolled / peak);
}

vec3 grade(vec3 shown) {
    float along = smoothstep(0.0, 1.0, luminance(shown));
    vec3 color = shown * mix(uShadowTint, uHighlightTint, along);
    color = clamp(mix(vec3(luminance(color)), color, uSaturation), 0.0, 1.0);
    vec3 curve = color * color * (3.0 - 2.0 * color);
    color += (curve - color) * (uContrast - 1.0);
    return clamp(color, 0.0, 1.0);
}

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    vec3 linear = texelFetch(uScene, at, 0).rgb;
    if (uBloomStrength > 0.0) {
        linear += texture(uBloom, vUv).rgb * uBloomStrength;
    }
    fragColor = vec4(grade(pow(toneMap(linear), vec3(1.0 / 2.2))), 1.0);
    gl_FragDepth = texelFetch(uDepth, at, 0).r;
}
