#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec4 aColor;

uniform vec2 uScreenSize;

out vec4 vColor;

void main() {
    vColor = aColor;
    // Pixel coordinates (top-left origin) -> NDC
    float ndcX = (aPos.x / max(uScreenSize.x, 1.0)) * 2.0 - 1.0;
    float ndcY = 1.0 - (aPos.y / max(uScreenSize.y, 1.0)) * 2.0;
    gl_Position = vec4(ndcX, ndcY, 0.0, 1.0);
}
