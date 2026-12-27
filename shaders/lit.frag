#version 450 core

// Blinn-Phong lighting from point and spot lights, without shadows.

const int maxLights = 16; // keep in step with render::maxLights

struct Light {
    vec3 position;
    vec3 direction;
    vec3 color; // already multiplied by intensity
    float range;
    float cosOuter;
    float cosInner;
};

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vUv;

layout(binding = 0) uniform sampler2D uAlbedo;

uniform Light uLights[maxLights];
uniform int uLightCount;
uniform vec3 uCameraPosition;
uniform float uAmbient;
uniform float uSpecular;
uniform float uShininess;

out vec4 fragColor;

void main() {
    vec3 albedo = texture(uAlbedo, vUv).rgb; // already linear (sRGB texture)
    vec3 normal = normalize(vNormal);
    vec3 viewDir = normalize(uCameraPosition - vWorldPosition);

    // Unlit areas lean cool blue-grey (docs/GDD.md section 14).
    vec3 color = albedo * uAmbient * vec3(0.75, 0.9, 1.25);
    for (int i = 0; i < uLightCount; ++i) {
        Light light = uLights[i];
        vec3 toLight = light.position - vWorldPosition;
        float distanceToLight = length(toLight);
        vec3 lightDir = toLight / max(distanceToLight, 0.0001);

        // Fades to exactly zero at the light's range.
        float window = clamp(1.0 - pow(distanceToLight / light.range, 4.0), 0.0, 1.0);
        float attenuation = window * window / (1.0 + 0.2 * distanceToLight * distanceToLight);
        attenuation *= smoothstep(light.cosOuter, light.cosInner, dot(-lightDir, light.direction));

        float diffuse = max(dot(normal, lightDir), 0.0);
        vec3 halfway = normalize(lightDir + viewDir);
        float specular = diffuse > 0.0 ? pow(max(dot(normal, halfway), 0.0), uShininess) : 0.0;

        color += (albedo * diffuse + vec3(uSpecular * specular)) * light.color * attenuation * 2.0;
    }

    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
