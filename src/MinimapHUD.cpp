#include "MinimapHUD.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace {
constexpr float PI = 3.14159265359f;

// Compact 5x7 procedural bitmap font (pure code, zero external assets)
const uint8_t* glyph5x7(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    static const uint8_t BLANK[7] = {0,0,0,0,0,0,0};
    switch (c) {
        case '0': { static const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g; }
        case '1': { static const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case '2': { static const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g; }
        case '3': { static const uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g; }
        case '4': { static const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g; }
        case '5': { static const uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g; }
        case '6': { static const uint8_t g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g; }
        case '7': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g; }
        case '8': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g; }
        case '9': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g; }
        case 'A': { static const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'B': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g; }
        case 'C': { static const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g; }
        case 'D': { static const uint8_t g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g; }
        case 'E': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g; }
        case 'F': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g; }
        case 'G': { static const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}; return g; }
        case 'H': { static const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'I': { static const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case 'J': { static const uint8_t g[7]={0x07,0x02,0x02,0x02,0x02,0x12,0x0C}; return g; }
        case 'K': { static const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g; }
        case 'L': { static const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g; }
        case 'M': { static const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g; }
        case 'N': { static const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g; }
        case 'O': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'P': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g; }
        case 'Q': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g; }
        case 'R': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g; }
        case 'S': { static const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g; }
        case 'T': { static const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case 'U': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'V': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g; }
        case 'W': { static const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g; }
        case 'X': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g; }
        case 'Y': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g; }
        case 'Z': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g; }
        case ':': { static const uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g; }
        case '.': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g; }
        case ',': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; return g; }
        case '-': { static const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g; }
        case '+': { static const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g; }
        case '/': { static const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g; }
        case '|': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case '(': { static const uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g; }
        case ')': { static const uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g; }
        case '[': { static const uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g; }
        case ']': { static const uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g; }
        case '_': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; return g; }
        default: return BLANK;
    }
}
} // namespace

void MinimapHUD::init() {
    auto setupVAO = [](GLuint& vao, GLuint& vbo) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, pos));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, color));
        glBindVertexArray(0);
    };
    setupVAO(mapVAO, mapVBO);
    setupVAO(dynVAO, dynVBO);
    setupVAO(hudVAO, hudVBO);
}

void MinimapHUD::appendQuad(std::vector<MinimapVertex>& out, float x0, float y0, float x1, float y1, const glm::vec4& c) {
    out.push_back({{x0, y0}, c});
    out.push_back({{x1, y0}, c});
    out.push_back({{x1, y1}, c});
    out.push_back({{x0, y0}, c});
    out.push_back({{x1, y1}, c});
    out.push_back({{x0, y1}, c});
}

void MinimapHUD::appendText(std::vector<MinimapVertex>& out, float x, float y, float pixelSize,
                            const std::string& text, const glm::vec4& color) {
    float cursorX = x;
    for (char ch : text) {
        const uint8_t* g = glyph5x7(ch);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = g[row];
            for (int col = 0; col < 5; ++col) {
                if (bits & (1u << (4 - col))) {
                    float px = cursorX + col * pixelSize;
                    float py = y + row * pixelSize;
                    appendQuad(out, px, py, px + pixelSize, py + pixelSize, color);
                }
            }
        }
        cursorX += 6.0f * pixelSize;
    }
}

void MinimapHUD::rebuildMapGeometry(const LevelData& level) {
    int minGX = LevelData::GRID_W, maxGX = 0;
    int minGZ = LevelData::GRID_H, maxGZ = 0;
    for (int gz = 0; gz < LevelData::GRID_H; ++gz) {
        for (int gx = 0; gx < LevelData::GRID_W; ++gx) {
            if (level.isWalkable(gx, gz)) {
                minGX = std::min(minGX, gx);
                maxGX = std::max(maxGX, gx);
                minGZ = std::min(minGZ, gz);
                maxGZ = std::max(maxGZ, gz);
            }
        }
    }
    // Pad by 1.5 cells and make square so aspect ratio is never distorted
    float wCells = static_cast<float>(maxGX - minGX + 1);
    float hCells = static_cast<float>(maxGZ - minGZ + 1);
    float span = std::max(wCells, hCells) + 2.5f;
    float midX = 0.5f * (minGX + maxGX + 1) * LevelData::CELL_SIZE;
    float midZ = 0.5f * (minGZ + maxGZ + 1) * LevelData::CELL_SIZE;
    float halfWorld = 0.5f * span * LevelData::CELL_SIZE;

    minWorldX = midX - halfWorld;
    maxWorldX = midX + halfWorld;
    minWorldZ = midZ - halfWorld;
    maxWorldZ = midZ + halfWorld;

    auto toNDC = [&](float wx, float wz) -> glm::vec2 {
        float nx = ((wx - minWorldX) / (maxWorldX - minWorldX)) * 1.84f - 0.92f;
        // North (-Z) is UP (+Y in NDC)
        float ny = 0.92f - ((wz - minWorldZ) / (maxWorldZ - minWorldZ)) * 1.84f;
        return {nx, ny};
    };

    std::vector<MinimapVertex> verts;
    verts.reserve(8000);

    // Dark translucent frame & border
    appendQuad(verts, -1.0f, -1.0f, 1.0f, 1.0f, {0.04f, 0.045f, 0.04f, 0.80f});
    glm::vec4 borderCol(0.76f, 0.69f, 0.42f, 0.85f);
    float bw = 0.022f;
    appendQuad(verts, -1.0f,  1.0f - bw,  1.0f,  1.0f, borderCol);
    appendQuad(verts, -1.0f, -1.0f,       1.0f, -1.0f + bw, borderCol);
    appendQuad(verts, -1.0f, -1.0f,      -1.0f + bw, 1.0f, borderCol);
    appendQuad(verts,  1.0f - bw, -1.0f,  1.0f,  1.0f, borderCol);

    // Draw walkable cells color-coded by elevation / zone / ramps
    for (int gz = 0; gz < LevelData::GRID_H; ++gz) {
        for (int gx = 0; gx < LevelData::GRID_W; ++gx) {
            const Cell& c = level.at(gx, gz);
            if (!c.isWalkable()) continue;

            glm::vec2 p0 = toNDC(gx * LevelData::CELL_SIZE, (gz + 1) * LevelData::CELL_SIZE);
            glm::vec2 p1 = toNDC((gx + 1) * LevelData::CELL_SIZE, gz * LevelData::CELL_SIZE);

            glm::vec4 col(0.68f, 0.62f, 0.38f, 0.95f); // Classic yellow Level 0
            if (c.isRamp()) {
                col = (c.level > 0) ? glm::vec4(0.95f, 0.66f, 0.25f, 0.98f)
                                    : glm::vec4(0.32f, 0.72f, 0.82f, 0.98f);
            } else if (c.zone == ZoneType::DampSunken) {
                col = glm::vec4(0.24f, 0.46f, 0.44f, 0.95f);
            } else if (c.zone == ZoneType::ColdUpper) {
                col = glm::vec4(0.46f, 0.70f, 0.72f, 0.95f);
            } else if (c.zone == ZoneType::DimAnomaly) {
                col = glm::vec4(0.42f, 0.36f, 0.24f, 0.95f);
            }

            // Slight inset so cell walls/partitions read cleanly
            float pad = 0.004f;
            appendQuad(verts, p0.x + pad, p0.y + pad, p1.x - pad, p1.y - pad, col);

            // Draw crisp wall edges where adjacent cell is NOT steppable
            glm::vec4 wallCol(0.92f, 0.88f, 0.70f, 0.95f);
            float wt = 0.008f;
            if (!level.canStepBetween(gx, gz, gx, gz - 1)) appendQuad(verts, p0.x, p1.y - wt, p1.x, p1.y, wallCol);
            if (!level.canStepBetween(gx, gz, gx, gz + 1)) appendQuad(verts, p0.x, p0.y, p1.x, p0.y + wt, wallCol);
            if (!level.canStepBetween(gx, gz, gx + 1, gz)) appendQuad(verts, p1.x - wt, p0.y, p1.x, p1.y, wallCol);
            if (!level.canStepBetween(gx, gz, gx - 1, gz)) appendQuad(verts, p0.x, p0.y, p0.x + wt, p1.y, wallCol);
        }
    }

    // Draw small markers for lights and EXIT sign
    for (const SceneLight& L : level.lights) {
        glm::vec2 c = toNDC(L.pos.x, L.pos.z);
        float r = (L.mode == LightMode::ExitGreen) ? 0.022f : 0.011f;
        glm::vec4 lc;
        if (L.mode == LightMode::Dead) lc = {0.15f, 0.15f, 0.15f, 0.85f};
        else if (L.mode == LightMode::ExitGreen) lc = {0.15f, 1.0f, 0.42f, 1.0f};
        else if (L.mode == LightMode::AjarSlit) lc = {0.50f, 0.85f, 1.0f, 1.0f};
        else lc = {1.0f, 0.96f, 0.75f, 0.85f};
        appendQuad(verts, c.x - r, c.y - r, c.x + r, c.y + r, lc);
    }

    mapVertexCount = static_cast<GLsizei>(verts.size());
    glBindVertexArray(mapVAO);
    glBindBuffer(GL_ARRAY_BUFFER, mapVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(MinimapVertex), verts.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
}

void MinimapHUD::renderMinimap(const Shader& minimapShader,
                               int fbWidth, int fbHeight,
                               const LevelData& level,
                               const glm::vec3& playerPos,
                               float playerYawDeg,
                               bool fogOfWar,
                               const std::vector<uint8_t>& explored,
                               const std::vector<glm::vec2>& trail,
                               const std::vector<Glowstick>& glowsticks) {
    int mapSize = std::clamp(std::min(fbWidth, fbHeight) / 3, 170, 250);
    int margin = 18;
    int vx = fbWidth - mapSize - margin;
    int vy = fbHeight - mapSize - margin;

    auto toNDC = [&](float wx, float wz) -> glm::vec2 {
        float nx = ((wx - minWorldX) / (maxWorldX - minWorldX)) * 1.84f - 0.92f;
        float ny = 0.92f - ((wz - minWorldZ) / (maxWorldZ - minWorldZ)) * 1.84f;
        return {nx, ny};
    };

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glViewport(vx, vy, mapSize, mapSize);
    minimapShader.use();

    std::vector<MinimapVertex> dyn;
    dyn.reserve(4096);

    if (!fogOfWar) {
        // Draw prebuilt complete map overview
        glBindVertexArray(mapVAO);
        glDrawArrays(GL_TRIANGLES, 0, mapVertexCount);
    } else {
        // Fog-of-War exploration mode: reveal only explored cells dynamically
        appendQuad(dyn, -1.0f, -1.0f, 1.0f, 1.0f, {0.03f, 0.035f, 0.03f, 0.84f});
        glm::vec4 borderCol(0.76f, 0.69f, 0.42f, 0.85f);
        float bw = 0.022f;
        appendQuad(dyn, -1.0f,  1.0f - bw,  1.0f,  1.0f, borderCol);
        appendQuad(dyn, -1.0f, -1.0f,       1.0f, -1.0f + bw, borderCol);
        appendQuad(dyn, -1.0f, -1.0f,      -1.0f + bw, 1.0f, borderCol);
        appendQuad(dyn,  1.0f - bw, -1.0f,  1.0f,  1.0f, borderCol);

        for (int gz = 0; gz < LevelData::GRID_H; ++gz) {
            for (int gx = 0; gx < LevelData::GRID_W; ++gx) {
                int idx = gz * LevelData::GRID_W + gx;
                if (idx >= static_cast<int>(explored.size()) || !explored[idx]) continue;
                const Cell& c = level.at(gx, gz);
                if (!c.isWalkable()) continue;

                glm::vec2 p0 = toNDC(gx * LevelData::CELL_SIZE, (gz + 1) * LevelData::CELL_SIZE);
                glm::vec2 p1 = toNDC((gx + 1) * LevelData::CELL_SIZE, gz * LevelData::CELL_SIZE);
                glm::vec4 col(0.68f, 0.62f, 0.38f, 0.95f);
                if (c.isRamp()) {
                    col = (c.level > 0) ? glm::vec4(0.95f, 0.66f, 0.25f, 0.98f)
                                        : glm::vec4(0.32f, 0.72f, 0.82f, 0.98f);
                } else if (c.zone == ZoneType::DampSunken) {
                    col = glm::vec4(0.24f, 0.46f, 0.44f, 0.95f);
                } else if (c.zone == ZoneType::ColdUpper) {
                    col = glm::vec4(0.46f, 0.70f, 0.72f, 0.95f);
                } else if (c.zone == ZoneType::DimAnomaly) {
                    col = glm::vec4(0.42f, 0.36f, 0.24f, 0.95f);
                }
                float pad = 0.004f;
                appendQuad(dyn, p0.x + pad, p0.y + pad, p1.x - pad, p1.y - pad, col);
                glm::vec4 wallCol(0.92f, 0.88f, 0.70f, 0.95f);
                float wt = 0.008f;
                if (!level.canStepBetween(gx, gz, gx, gz - 1)) appendQuad(dyn, p0.x, p1.y - wt, p1.x, p1.y, wallCol);
                if (!level.canStepBetween(gx, gz, gx, gz + 1)) appendQuad(dyn, p0.x, p0.y, p1.x, p0.y + wt, wallCol);
                if (!level.canStepBetween(gx, gz, gx + 1, gz)) appendQuad(dyn, p1.x - wt, p0.y, p1.x, p1.y, wallCol);
                if (!level.canStepBetween(gx, gz, gx - 1, gz)) appendQuad(dyn, p0.x, p0.y, p0.x + wt, p1.y, wallCol);
            }
        }
    }

    // Draw subtle breadcrumb trail of explored footsteps
    for (size_t i = 0; i < trail.size(); ++i) {
        glm::vec2 tc = toNDC(trail[i].x, trail[i].y);
        float ageAlpha = 0.22f + 0.50f * (static_cast<float>(i + 1) / std::max<size_t>(trail.size(), 1));
        float r = 0.009f;
        appendQuad(dyn, tc.x - r, tc.y - r, tc.x + r, tc.y + r, {1.0f, 0.88f, 0.35f, ageAlpha});
    }

    // Draw dropped chemical glowstick markers
    for (const auto& gs : glowsticks) {
        glm::vec2 gc = toNDC(gs.pos.x, gs.pos.z);
        float r = 0.022f;
        appendQuad(dyn, gc.x - r, gc.y - r, gc.x + r, gc.y + r, {gs.color.r, gs.color.g, gs.color.b, 1.0f});
    }

    // Build & draw live player FOV cone + directional arrow
    glm::vec2 pNDC = toNDC(playerPos.x, playerPos.z);
    float px = pNDC.x, py = pNDC.y;

    float yawRad = glm::radians(playerYawDeg);
    glm::vec2 dir(std::cos(yawRad), -std::sin(yawRad));
    glm::vec2 right(-dir.y, dir.x);

    float fovHalf = glm::radians(30.0f);
    float coneLen = 0.22f;
    glm::vec2 leftRay(dir.x * std::cos(fovHalf) - dir.y * std::sin(fovHalf),
                      dir.x * std::sin(fovHalf) + dir.y * std::cos(fovHalf));
    glm::vec2 rightRay(dir.x * std::cos(-fovHalf) - dir.y * std::sin(-fovHalf),
                       dir.x * std::sin(-fovHalf) + dir.y * std::cos(-fovHalf));
    dyn.push_back({{px, py}, {1.0f, 0.92f, 0.45f, 0.45f}});
    dyn.push_back({{px + leftRay.x * coneLen, py + leftRay.y * coneLen}, {1.0f, 0.92f, 0.45f, 0.04f}});
    dyn.push_back({{px + rightRay.x * coneLen, py + rightRay.y * coneLen}, {1.0f, 0.92f, 0.45f, 0.04f}});

    glm::vec2 tip = glm::vec2(px, py) + dir * 0.065f;
    glm::vec2 tailL = glm::vec2(px, py) - dir * 0.040f - right * 0.040f;
    glm::vec2 tailR = glm::vec2(px, py) - dir * 0.040f + right * 0.040f;
    dyn.push_back({tip,   {1.0f, 0.22f, 0.18f, 1.0f}});
    dyn.push_back({tailL, {1.0f, 0.35f, 0.28f, 1.0f}});
    dyn.push_back({tailR, {1.0f, 0.35f, 0.28f, 1.0f}});
    appendQuad(dyn, px - 0.016f, py - 0.016f, px + 0.016f, py + 0.016f, {1.0f, 1.0f, 1.0f, 1.0f});

    glBindVertexArray(dynVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dynVBO);
    glBufferData(GL_ARRAY_BUFFER, dyn.size() * sizeof(MinimapVertex), dyn.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(dyn.size()));

    glBindVertexArray(0);
    glViewport(0, 0, fbWidth, fbHeight);
    glEnable(GL_DEPTH_TEST);
}

void MinimapHUD::renderHUD(const Shader& hudShader,
                           int fbWidth, int fbHeight,
                           float fps,
                           const glm::vec3& playerPos,
                           const char* zoneName,
                           unsigned int seed,
                           const LevelStats& stats,
                           const char* modeLabel,
                           int glowsticksLeft,
                           bool fogOfWar,
                           const std::string& inspectPrompt,
                           const std::string& fieldLog,
                           float fieldLogAlpha,
                           bool showHelp) {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0, 0, fbWidth, fbHeight);

    std::vector<MinimapVertex> verts;
    verts.reserve(16000);

    float px = 2.0f;
    float panelW = 435.0f;
    float panelH = 112.0f;
    float x0 = 16.0f, y0 = 16.0f;

    // Top-left translucent telemetry card
    appendQuad(verts, x0, y0, x0 + panelW, y0 + panelH, {0.03f, 0.035f, 0.03f, 0.66f});
    appendQuad(verts, x0, y0, x0 + panelW, y0 + 2.0f, {0.78f, 0.72f, 0.44f, 0.85f});
    appendQuad(verts, x0 + 10.0f, y0 + 11.0f, x0 + 20.0f, y0 + 21.0f, {0.92f, 0.18f, 0.16f, 0.95f});

    char line1[128], line2[128], line3[128], line4[128], line5[128];
    std::snprintf(line1, sizeof(line1), "REC  FPS: %5.1f | SEED: %u", fps, seed % 1000000u);
    std::snprintf(line2, sizeof(line2), "POS: (%.2f, %.2f, %.2f)", playerPos.x, playerPos.y, playerPos.z);
    std::snprintf(line3, sizeof(line3), "%s", zoneName);
    std::snprintf(line4, sizeof(line4), "CORR:%d TURN:%d BR:%d RAMPS:%d",
                  stats.corridorCount, stats.cornerCount, stats.branchCount,
                  stats.upRampCount + stats.downRampCount);
    std::snprintf(line5, sizeof(line5), "MODE:%s | STICKS:%d/6", modeLabel, glowsticksLeft);

    glm::vec4 textBright(0.95f, 0.93f, 0.80f, 0.96f);
    glm::vec4 textSub(0.75f, 0.80f, 0.68f, 0.90f);
    appendText(verts, x0 + 28.0f, y0 + 10.0f, px, line1, textBright);
    appendText(verts, x0 + 10.0f, y0 + 30.0f, px, line2, textBright);
    appendText(verts, x0 + 10.0f, y0 + 50.0f, px, line3, {0.95f, 0.86f, 0.50f, 0.95f});
    appendText(verts, x0 + 10.0f, y0 + 70.0f, px, line4, textSub);
    appendText(verts, x0 + 10.0f, y0 + 90.0f, px, line5, {0.66f, 0.88f, 0.82f, 0.94f});

    // Caption directly below the top-right minimap
    int mapSize = std::clamp(std::min(fbWidth, fbHeight) / 3, 170, 250);
    float mapLeft = static_cast<float>(fbWidth - mapSize - 18);
    float mapBottom = static_cast<float>(18 + mapSize + 6);
    appendQuad(verts, mapLeft, mapBottom, mapLeft + mapSize, mapBottom + 20.0f, {0.03f, 0.035f, 0.03f, 0.66f});
    appendText(verts, mapLeft + 10.0f, mapBottom + 5.0f, 1.45f,
               fogOfWar ? "MINIMAP:FOW   N-UP  (M:ALL)" : "MINIMAP:ALL   N-UP  (M:FOW)", textSub);

    // Subtle center crosshair dot
    float cx = fbWidth * 0.5f;
    float cy = fbHeight * 0.5f;
    appendQuad(verts, cx - 1.5f, cy - 1.5f, cx + 1.5f, cy + 1.5f, {0.95f, 0.93f, 0.78f, 0.55f});

    // Interactive inspect prompt near center-bottom
    if (!inspectPrompt.empty()) {
        float ps = 2.0f;
        float tw = inspectPrompt.size() * 6.0f * ps;
        float bx = (fbWidth - tw) * 0.5f - 12.0f;
        float by = fbHeight - 108.0f;
        appendQuad(verts, bx, by, bx + tw + 24.0f, by + 26.0f, {0.04f, 0.05f, 0.04f, 0.78f});
        appendQuad(verts, bx, by, bx + tw + 24.0f, by + 2.0f, {0.42f, 0.92f, 0.62f, 0.90f});
        appendText(verts, bx + 12.0f, by + 6.0f, ps, inspectPrompt, {0.82f, 1.0f, 0.86f, 0.98f});
    }

    // Eerie Field-Log observation toast banner
    if (!fieldLog.empty() && fieldLogAlpha > 0.02f) {
        float ps = 2.0f;
        float tw = fieldLog.size() * 6.0f * ps;
        float bx = (fbWidth - tw) * 0.5f - 14.0f;
        float by = fbHeight - 74.0f;
        appendQuad(verts, bx, by, bx + tw + 28.0f, by + 26.0f, {0.03f, 0.035f, 0.03f, 0.76f * fieldLogAlpha});
        appendText(verts, bx + 14.0f, by + 6.0f, ps, fieldLog, {0.96f, 0.90f, 0.66f, 0.96f * fieldLogAlpha});
    }

    // Bottom-left control legend (toggleable with H)
    if (showHelp) {
        float by = static_cast<float>(fbHeight) - 34.0f;
        const std::string help = "WASD  SHIFT  F:TORCH  G:STICK  E:INSPECT  M:MAP  B:BLOOM  1-4:MODE  R:NEW";
        float ps = 1.65f;
        float barW = help.size() * 6.0f * ps + 18.0f;
        appendQuad(verts, 16.0f, by, 16.0f + barW, by + 22.0f, {0.03f, 0.035f, 0.03f, 0.58f});
        appendText(verts, 24.0f, by + 5.0f, ps, help, {0.82f, 0.80f, 0.70f, 0.88f});
    }

    hudShader.use();
    hudShader.setVec2("uScreenSize", static_cast<float>(fbWidth), static_cast<float>(fbHeight));

    glBindVertexArray(hudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(MinimapVertex), verts.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void MinimapHUD::destroy() {
    if (mapVBO) glDeleteBuffers(1, &mapVBO);
    if (mapVAO) glDeleteVertexArrays(1, &mapVAO);
    if (dynVBO) glDeleteBuffers(1, &dynVBO);
    if (dynVAO) glDeleteVertexArrays(1, &dynVAO);
    if (hudVBO) glDeleteBuffers(1, &hudVBO);
    if (hudVAO) glDeleteVertexArrays(1, &hudVAO);
    mapVBO = mapVAO = dynVBO = dynVAO = hudVBO = hudVAO = 0;
}
