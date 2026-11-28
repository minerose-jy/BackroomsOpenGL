#version 330 core
in vec3 vWorldPos;
in float vAlpha;

out vec4 FragColor;

const int MAX_LIGHTS = 20;

uniform vec3 uViewPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform int uNumLights;
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightColor[MAX_LIGHTS];
uniform float uLightIntensity[MAX_LIGHTS];

void main() {
    vec2 p = gl_PointCoord - 0.5;
    float r2 = dot(p, p);
    if (r2 > 0.25) discard;

    // Soft circular Gaussian mote sprite
    float disc = exp(-r2 * 18.0);

    // Illuminate dust motes only from nearby active light sources
    vec3 lit = vec3(0.02, 0.02, 0.015);
    for (int i = 0; i < uNumLights; ++i) {
        float inten = uLightIntensity[i];
        if (inten <= 0.001) continue;
        float d = length(uLightPos[i] - vWorldPos);
        if (d > 8.5) continue;
        float atten = 1.0 / (1.0 + 0.35 * d + 0.28 * d * d);
        lit += uLightColor[i] * inten * atten;
    }

    float viewDist = length(uViewPos - vWorldPos);
    float fogFactor = clamp(1.0 - exp(-pow(viewDist * uFogDensity, 2.0)), 0.0, 0.95);
    vec3 col = mix(lit, uFogColor, fogFactor * 0.7);
    float alpha = disc * vAlpha * 0.34 * (1.0 - fogFactor);
    FragColor = vec4(col, alpha);
}
