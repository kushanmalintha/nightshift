#version 450 core

// Halves a level of the bloom chain. The first step, from the scene itself, keeps only what
// is brighter than the threshold.

layout(binding = 0) uniform sampler2D uSource;

uniform bool uFirst;
uniform float uThreshold;
uniform float uSoftKnee; // as a share of the threshold

in vec2 vUv;
out vec4 fragColor;

// What is over the threshold, with a soft start below it.
vec3 bright(vec3 color) {
    float peak = max(color.r, max(color.g, color.b));
    float knee = max(uThreshold * uSoftKnee, 0.0001);
    float soft = clamp(peak - uThreshold + knee, 0.0, 2.0 * knee);
    float over = max(soft * soft / (4.0 * knee), peak - uThreshold);
    return color * (over / max(peak, 0.0001));
}

void main() {
    vec2 texel = 1.0 / vec2(textureSize(uSource, 0));
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    for (int x = -1; x <= 1; x += 2) {
        for (int y = -1; y <= 1; y += 2) {
            vec3 sampled = texture(uSource, vUv + texel * vec2(x, y)).rgb;
            float share = 1.0;
            if (uFirst) {
                sampled = bright(sampled);
                // One very bright pixel must not outweigh its neighbours, or it flickers.
                share = 1.0 / (1.0 + max(sampled.r, max(sampled.g, sampled.b)));
            }
            sum += sampled * share;
            weight += share;
        }
    }
    fragColor = vec4(sum / weight, 1.0);
}
