#version 330 core
layout (location = 0) in vec3 aSeedPos; // normalized seed offset in [0, 1]^3
layout (location = 1) in float aPhase;

uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uCamPos;
uniform float uTime;

out vec3 vWorldPos;
out float vAlpha;

void main() {
    // Wrap dust motes smoothly in a 16m x 3.2m x 16m local volume centered around camera
    vec3 span = vec3(16.0, 3.2, 16.0);
    vec3 drift = vec3(
        sin(uTime * 0.22 + aPhase * 6.2831) * 0.35 + uTime * 0.04,
        sin(uTime * 0.31 + aPhase * 12.566) * 0.22 - uTime * 0.03,
        cos(uTime * 0.19 + aPhase * 9.4247) * 0.35
    );
    vec3 rel = mod(aSeedPos * span + drift - uCamPos + span * 0.5, span) - span * 0.5;
    vec3 worldPos = uCamPos + rel;
    vWorldPos = worldPos;

    float dist = length(worldPos - uCamPos);
    // Fade smoothly near camera and at outer volume boundary
    float nearFade = smoothstep(0.55, 1.6, dist);
    float farFade = smoothstep(8.2, 4.2, dist);
    vAlpha = nearFade * farFade * (0.45 + 0.55 * sin(uTime * 0.9 + aPhase * 25.0) * 0.5 + 0.25);

    vec4 clip = uProj * uView * vec4(worldPos, 1.0);
    gl_Position = clip;
    float pSize = clamp(24.0 / max(dist, 0.8), 1.8, 6.5);
    gl_PointSize = pSize;
}
