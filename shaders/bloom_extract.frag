#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform float uThreshold;

void main() {
    vec3 col = texture(uSceneTex, vUV).rgb;
    float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    // Soft knee extraction so fluorescent panels & EXIT glow bloom smoothly without harsh aliasing
    float knee = 0.25;
    float soft = clamp((lum - uThreshold + knee) / (2.0 * knee), 0.0, 1.0);
    soft = soft * soft;
    float contrib = max(lum - uThreshold, 0.0) + soft * knee * 0.5;
    vec3 bright = col * (contrib / max(lum, 0.0001));
    FragColor = vec4(bright, 1.0);
}
