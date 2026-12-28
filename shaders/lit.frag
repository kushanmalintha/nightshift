#version 450 core

// Physically based shading (GGX) from point and spot lights with filtered shadow maps.

const int maxLights = 56; // keep in step with render::maxDrawnLights (lamps and flashlights)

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
layout(binding = 3) uniform sampler2D uNormalMap;
layout(binding = 4) uniform sampler2D uSurface; // roughness, metallic, clear coat

uniform Light uLights[maxLights];
uniform int uLightCount;
uniform vec3 uCameraPosition;
uniform float uAmbient;
uniform float uEmissive;
uniform float uMinRoughness; // a sharper highlight would sparkle without anti-aliasing
uniform float uCoatRoughness;
uniform float uHighlightLimit; // a gloss is never brighter than this share of its lamp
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

// The normal map turned to lie on this surface. The directions of the texture are worked out
// from how position and texture coordinate change across the screen.
vec3 mappedNormal(vec3 flatNormal, vec3 sampled) {
    vec3 dp1 = dFdx(vWorldPosition);
    vec3 dp2 = dFdy(vWorldPosition);
    vec2 duv1 = dFdx(vUv);
    vec2 duv2 = dFdy(vUv);
    vec3 dp2Across = cross(dp2, flatNormal);
    vec3 dp1Across = cross(flatNormal, dp1);
    vec3 tangent = dp2Across * duv1.x + dp1Across * duv2.x;
    vec3 bitangent = dp2Across * duv1.y + dp1Across * duv2.y;
    float longest = max(dot(tangent, tangent), dot(bitangent, bitangent));
    if (longest <= 0.0) {
        return flatNormal; // one texture coordinate all over, as on the guards
    }
    float scale = inversesqrt(longest);
    return normalize(mat3(tangent * scale, bitangent * scale, flatNormal) * sampled);
}

// Widens a highlight where the surface turns within one pixel, which would otherwise sparkle.
float filteredRoughness(float roughness, vec3 normal, float sampledLength) {
    vec3 across = dFdx(normal);
    vec3 down = dFdy(normal);
    float turning = min(dot(across, across) + dot(down, down), 0.18);
    // A distant normal map averages out to a shorter normal where it was rough.
    float spread = clamp((1.0 - sampledLength) / max(sampledLength, 0.001), 0.0, 1.0);
    float alpha = roughness * roughness;
    return sqrt(sqrt(clamp(alpha * alpha + turning + spread, 0.0, 1.0)));
}

// GGX highlight with its visibility term, times pi: the lamps are scaled so that a white
// matt surface facing one shows the lamp's own colour.
float highlight(float roughness, float nDotL, float nDotV, float nDotH) {
    float alpha = roughness * roughness;
    float alpha2 = alpha * alpha;
    float d = nDotH * nDotH * (alpha2 - 1.0) + 1.0;
    float distribution = alpha2 / max(d * d, 0.000001);
    float shadowing = nDotL * sqrt(nDotV * nDotV * (1.0 - alpha2) + alpha2)
                    + nDotV * sqrt(nDotL * nDotL * (1.0 - alpha2) + alpha2);
    return distribution * 0.5 / max(shadowing, 0.0001);
}

vec3 fresnel(vec3 f0, float vDotH) {
    return f0 + (1.0 - f0) * pow(1.0 - vDotH, 5.0);
}

void main() {
    vec4 texel = texture(uAlbedo, vUv); // colour already linear (sRGB texture)
    vec3 albedo = texel.rgb * uTint;
    vec3 surface = texture(uSurface, vUv).rgb;
    float metallic = surface.g;
    vec3 flatNormal = normalize(vNormal);
    vec3 sampled = texture(uNormalMap, vUv).xyz * 2.0 - 1.0;
    vec3 normal = mappedNormal(flatNormal, normalize(sampled));
    float roughness = max(filteredRoughness(surface.r, normal, length(sampled)), uMinRoughness);
    vec3 viewDir = normalize(uCameraPosition - vWorldPosition);
    float nDotV = max(dot(normal, viewDir), 0.0001);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    // The clear coat lies flat over whatever relief is under it.
    float coat = surface.b;
    float nDotVCoat = max(dot(flatNormal, viewDir), 0.0001);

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

        float incidence = max(dot(flatNormal, lightDir), 0.0);
        // Skip the shadow lookups where the light adds nothing.
        if (attenuation <= 0.0 || incidence <= 0.0 || uLights[i].color == vec3(0.0)) {
            continue;
        }
        attenuation *= shadowFactor(i, flatNormal, incidence, distanceToLight);

        vec3 halfway = normalize(lightDir + viewDir);
        float nDotL = max(dot(normal, lightDir), 0.0);
        float vDotH = max(dot(viewDir, halfway), 0.0);
        vec3 reflected = fresnel(f0, vDotH) * nDotL
                       * highlight(roughness, nDotL, nDotV, max(dot(normal, halfway), 0.0));
        vec3 under = albedo * (1.0 - metallic) * nDotL + min(reflected, vec3(uHighlightLimit));

        // What the coat reflects does not reach the layer beneath.
        float coatShare = coat * fresnel(vec3(0.04), vDotH).r;
        float over = coatShare * incidence
                   * highlight(uCoatRoughness, incidence, nDotVCoat,
                               max(dot(flatNormal, halfway), 0.0));

        color += (under * (1.0 - coatShare) + min(over, uHighlightLimit))
               * uLights[i].color * attenuation * 2.0;
    }

    // Alpha below 1 marks a surface that glows by itself, such as a flashlight lens.
    color += albedo * (1.0 - texel.a) * uEmissive;

    // Linear light: the composite pass turns it into the picture.
    fragColor = vec4(color, 1.0);
}
