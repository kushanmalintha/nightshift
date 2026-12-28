#version 450 core

// Blinn-Phong lighting from point and spot lights with filtered shadow maps.

const int maxLights = 52; // keep in step with render::maxDrawnLights (lamps and flashlights)

struct Light {
    vec3 position;
    vec3 direction;
    vec3 color; // already multiplied by intensity and on/off/flicker level
    float range;
    float cosOuter;
    float cosInner;
    int shadowKind; // 0 none, 1 flat map, 2 cube map
    int shadowLayer;
    float texelAtOneMetre;
    mat4 shadowMatrix;
};

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vUv;

layout(binding = 0) uniform sampler2D uAlbedo;
layout(binding = 1) uniform sampler2DArrayShadow uFlatShadows;
layout(binding = 2) uniform samplerCubeArrayShadow uCubeShadows;

uniform Light uLights[maxLights];
uniform int uLightCount;
uniform vec3 uCameraPosition;
uniform float uAmbient;
uniform float uSpecular;
uniform float uShininess;
uniform float uEmissive;
uniform vec3 uTint; // of the surface: the colour of a glowing box, otherwise white
uniform float uFalloff; // same formula as world::lightFalloff
uniform float uDepthBias;
uniform float uNormalOffsetTexels;
uniform float uPcfRadiusTexels;

out vec4 fragColor;

// How much of light i reaches this fragment: 0 in shadow, 1 fully lit.
float shadowFactor(int i, vec3 normal, float cosIncidence, float distanceToLight) {
    int kind = uLights[i].shadowKind;
    if (kind == 0) {
        return 1.0;
    }

    // Look up slightly above the surface, further when the light grazes it (stops acne).
    float texel = uLights[i].texelAtOneMetre * distanceToLight;
    vec3 position = vWorldPosition
        + normal * texel * uNormalOffsetTexels * (1.0 + 2.0 * (1.0 - cosIncidence));
    vec3 fromLight = position - uLights[i].position;
    float reference = (length(fromLight) - uDepthBias) / uLights[i].range;
    float layer = float(uLights[i].shadowLayer);

    float lit = 0.0;
    if (kind == 1) {
        vec4 clip = uLights[i].shadowMatrix * vec4(position, 1.0);
        if (clip.w <= 0.0) {
            return 1.0;
        }
        vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
        float spread = uPcfRadiusTexels / float(textureSize(uFlatShadows, 0).x);
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                lit += texture(uFlatShadows, vec4(uv + vec2(x, y) * spread, layer, reference));
            }
        }
    } else {
        // Two directions across the line to the light, to spread the samples over.
        vec3 axis = normalize(fromLight);
        vec3 side = normalize(cross(axis, abs(axis.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        vec3 up = cross(side, axis);
        float spread = texel * uPcfRadiusTexels;
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                vec3 direction = fromLight + (side * float(x) + up * float(y)) * spread;
                lit += texture(uCubeShadows, vec4(direction, layer), reference);
            }
        }
    }
    return lit / 9.0;
}

void main() {
    vec4 texel = texture(uAlbedo, vUv); // colour already linear (sRGB texture)
    vec3 albedo = texel.rgb * uTint;
    vec3 normal = normalize(vNormal);
    vec3 viewDir = normalize(uCameraPosition - vWorldPosition);

    // Unlit areas lean cool blue-grey (docs/GDD.md section 14).
    vec3 color = albedo * uAmbient * vec3(0.75, 0.9, 1.25);
    for (int i = 0; i < uLightCount; ++i) {
        vec3 toLight = uLights[i].position - vWorldPosition;
        float distanceToLight = length(toLight);
        vec3 lightDir = toLight / max(distanceToLight, 0.0001);

        // Fades to exactly zero at the light's range.
        float window = clamp(1.0 - pow(distanceToLight / uLights[i].range, 4.0), 0.0, 1.0);
        float attenuation = window * window / (1.0 + uFalloff * distanceToLight * distanceToLight);
        attenuation *= smoothstep(uLights[i].cosOuter, uLights[i].cosInner,
                                  dot(-lightDir, uLights[i].direction));

        float diffuse = max(dot(normal, lightDir), 0.0);
        // Skip the shadow lookups where the light adds nothing.
        if (attenuation <= 0.0 || diffuse <= 0.0 || uLights[i].color == vec3(0.0)) {
            continue;
        }
        attenuation *= shadowFactor(i, normal, diffuse, distanceToLight);

        vec3 halfway = normalize(lightDir + viewDir);
        float specular = pow(max(dot(normal, halfway), 0.0), uShininess);

        color += (albedo * diffuse + vec3(uSpecular * specular))
               * uLights[i].color * attenuation * 2.0;
    }

    // Alpha below 1 marks a surface that glows by itself, such as a flashlight lens.
    color += albedo * (1.0 - texel.a) * uEmissive;

    // Linear light: the composite pass turns it into the picture.
    fragColor = vec4(color, 1.0);
}
