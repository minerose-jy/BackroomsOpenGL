#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform int uHorizontal;

const float WEIGHTS[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

void main() {
    vec2 texel = 1.0 / vec2(textureSize(uInputTex, 0));
    vec3 result = texture(uInputTex, vUV).rgb * WEIGHTS[0];
    vec2 stepDir = (uHorizontal != 0) ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
    for (int i = 1; i < 5; ++i) {
        vec2 off = stepDir * float(i) * 1.35;
        result += texture(uInputTex, clamp(vUV + off, 0.0, 1.0)).rgb * WEIGHTS[i];
        result += texture(uInputTex, clamp(vUV - off, 0.0, 1.0)).rgb * WEIGHTS[i];
    }
    FragColor = vec4(result, 1.0);
}
