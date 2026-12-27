#version 450 core

// Blinn-Phong lighting from one point light.

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vUv;

layout(binding = 0) uniform sampler2D uAlbedo;

uniform vec3 uCameraPosition;
uniform vec3 uLightPosition;
uniform vec3 uLightColor;
uniform float uAmbient;
uniform float uSpecular;
uniform float uShininess;

out vec4 fragColor;

void main() {
    vec3 albedo = texture(uAlbedo, vUv).rgb; // already linear (sRGB texture)
    vec3 normal = normalize(vNormal);

    vec3 toLight = uLightPosition - vWorldPosition;
    float distanceToLight = length(toLight);
    vec3 lightDir = toLight / distanceToLight;
    vec3 viewDir = normalize(uCameraPosition - vWorldPosition);
    vec3 halfway = normalize(lightDir + viewDir);

    float attenuation = 1.0 / (1.0 + 0.09 * distanceToLight * distanceToLight);
    float diffuse = max(dot(normal, lightDir), 0.0);
    float specular = diffuse > 0.0 ? pow(max(dot(normal, halfway), 0.0), uShininess) : 0.0;

    vec3 color = albedo * uAmbient
               + (albedo * diffuse + vec3(uSpecular * specular)) * uLightColor * attenuation * 2.0;

    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
