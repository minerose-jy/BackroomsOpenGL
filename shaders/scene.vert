#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aAO;
layout (location = 4) in float aMatId;
layout (location = 5) in float aZoneId;

uniform mat4 uView;
uniform mat4 uProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out float vAO;
out float vMatId;
out float vZoneId;

void main() {
    vWorldPos = aPos;
    vNormal = normalize(aNormal);
    vUV = aUV;
    vAO = aAO;
    vMatId = aMatId;
    vZoneId = aZoneId;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
