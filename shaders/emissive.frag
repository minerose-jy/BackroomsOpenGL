#version 330 core
in vec3 vWorldPos;
in vec2 vUV;
in vec3 vColor;
in float vLightIdx;
in float vKind;

out vec4 FragColor;

uniform vec3 uViewPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uPanelFlicker[128];
uniform sampler2D uTexExitSign;

void main() {
    int kind = int(vKind + 0.5);
    int idx = int(vLightIdx + 0.5);
    float liveMul = (idx >= 0 && idx < 128) ? uPanelFlicker[idx] : 1.0;

    vec3 emitColor = vColor;

    if (kind == 0) {
        // Recessed fluorescent ceiling fixture with procedural acrylic diffuser grid & twin tube cores
        vec2 p = vUV;
        float borderX = smoothstep(0.0, 0.06, p.x) * smoothstep(1.0, 0.94, p.x);
        float borderY = smoothstep(0.0, 0.08, p.y) * smoothstep(1.0, 0.92, p.y);
        float bezel = borderX * borderY;

        // Twin glowing fluorescent tubes inside panel
        float tube1 = exp(-pow((p.x - 0.33) / 0.14, 2.0));
        float tube2 = exp(-pow((p.x - 0.67) / 0.14, 2.0));
        float tubeCore = clamp(0.58 + 0.65 * (tube1 + tube2), 0.4, 1.45);

        // Subtle prismatic plastic diffuser micro-grid
        float gridX = 0.94 + 0.06 * sin(p.x * 62.8318);
        float gridY = 0.94 + 0.06 * sin(p.y * 94.2477);
        float louver = gridX * gridY;

        vec3 frameCol = vec3(0.09, 0.09, 0.08);
        vec3 glassCol = vColor * tubeCore * louver * (1.85 * liveMul);
        emitColor = mix(frameCol, glassCol, bezel);
    } else if (kind == 1) {
        // Procedurally generated glowing EXIT sign texture
        vec4 s = texture(uTexExitSign, vUV);
        emitColor = mix(vec3(0.03, 0.06, 0.04), s.rgb * 2.1, s.a);
    } else if (kind == 2) {
        // Soft eerie light slit leaking through a slightly ajar door
        float vertFade = smoothstep(0.0, 0.18, vUV.y) * smoothstep(1.0, 0.82, vUV.y);
        float horizFade = exp(-pow((vUV.x - 0.5) * 2.2, 2.0));
        emitColor = vColor * (1.55 * vertFade * horizFade * liveMul);
    } else if (kind == 4) {
        // Dropped chemical glowstick capsule (bright HDR core for soft optical bloom)
        float capDark = smoothstep(0.0, 0.10, vUV.x) * smoothstep(1.0, 0.90, vUV.x);
        float tubeGlow = 0.85 + 0.35 * sin(vUV.y * 3.14159);
        emitColor = mix(vec3(0.08), vColor * 2.45 * tubeGlow, capDark);
    } else {
        // Dead burned-out fluorescent glass panel
        vec2 p = vUV;
        float bezel = smoothstep(0.0, 0.06, p.x) * smoothstep(1.0, 0.94, p.x) *
                      smoothstep(0.0, 0.08, p.y) * smoothstep(1.0, 0.92, p.y);
        float darkTube = 1.0 - 0.25 * (exp(-pow((p.x - 0.33) / 0.12, 2.0)) + exp(-pow((p.x - 0.67) / 0.12, 2.0)));
        emitColor = mix(vec3(0.06, 0.06, 0.055), vec3(0.11, 0.115, 0.095) * darkTube, bezel);
    }

    float viewDist = length(uViewPos - vWorldPos);
    float fogFactor = clamp(1.0 - exp(-pow(viewDist * uFogDensity, 2.0)), 0.0, 0.97);
    vec3 finalColor = mix(emitColor, uFogColor, fogFactor);
    FragColor = vec4(finalColor, 1.0);
}
