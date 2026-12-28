#version 450 core

// Spreads a level of the bloom chain over the next larger one, which it is added to.

layout(binding = 0) uniform sampler2D uSource;

in vec2 vUv;
out vec4 fragColor;

void main() {
    vec2 texel = 1.0 / vec2(textureSize(uSource, 0));
    vec3 sum = vec3(0.0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float weight = (2.0 - abs(float(x))) * (2.0 - abs(float(y))) / 16.0;
            sum += texture(uSource, vUv + texel * vec2(x, y)).rgb * weight;
        }
    }
    fragColor = vec4(sum, 1.0);
}
