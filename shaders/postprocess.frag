#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform float uTime;
uniform int uEnableVhsEffect;
uniform int uEnableBloom;
uniform float uBloomStrength;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 centered = vUV - 0.5;
    float radialSq = dot(centered, centered);

    vec3 col;
    if (uEnableVhsEffect != 0) {
        vec2 chromaOffset = centered * (0.0022 * radialSq * 4.0);
        col.r = texture(uSceneTex, clamp(vUV + chromaOffset, 0.0, 1.0)).r;
        col.g = texture(uSceneTex, vUV).g;
        col.b = texture(uSceneTex, clamp(vUV - chromaOffset, 0.0, 1.0)).b;
    } else {
        col = texture(uSceneTex, vUV).rgb;
    }

    // Additive multi-pass HDR Bloom halation around fluorescent lights, EXIT sign, and glowsticks
    if (uEnableBloom != 0) {
        vec3 bloom = texture(uBloomTex, vUV).rgb;
        col += bloom * uBloomStrength;
    }

    // Exposure & ACES filmic tone mapping
    col *= 1.16;
    col = acesToneMap(col);

    // Gamma correction
    col = pow(max(col, vec3(0.0)), vec3(1.0 / 2.2));

    if (uEnableVhsEffect != 0) {
        float vig = smoothstep(0.88, 0.24, length(centered));
        col *= mix(0.68, 1.0, vig);

        float grain = (hash12(gl_FragCoord.xy + fract(uTime * 0.37) * 100.0) - 0.5) * 0.020;
        col += vec3(grain);

        float scan = 0.992 + 0.008 * sin(gl_FragCoord.y * 1.5707);
        col *= scan;
    }

    FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
