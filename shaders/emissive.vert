#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aUV;
layout (location = 2) in vec3 aColor;
layout (location = 3) in float aLightIdx;
layout (location = 4) in float aKind;

uniform mat4 uView;
uniform mat4 uProj;

out vec3 vWorldPos;
out vec2 vUV;
out vec3 vColor;
out float vLightIdx;
out float vKind;

void main() {
    vWorldPos = aPos;
    vUV = aUV;
    vColor = aColor;
    vLightIdx = aLightIdx;
    vKind = aKind;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
