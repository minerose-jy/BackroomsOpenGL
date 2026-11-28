#include "MeshBuilder.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr float PI = 3.14159265359f;

void pushSceneQuad(std::vector<SceneVertex>& out,
                   const glm::vec3& p0, const glm::vec3& p1,
                   const glm::vec3& p2, const glm::vec3& p3,
                   const glm::vec3& normal,
                   const glm::vec2& uv0, const glm::vec2& uv1,
                   const glm::vec2& uv2, const glm::vec2& uv3,
                   float ao0, float ao1, float ao2, float ao3,
                   float matId, float zoneId) {
    glm::vec3 n = glm::normalize(normal);
    // Guarantee CCW winding matches normal
    glm::vec3 crossN = glm::cross(p1 - p0, p2 - p0);
    bool flip = glm::dot(crossN, n) < 0.0f;

    SceneVertex v0{p0, n, uv0, ao0, matId, zoneId};
    SceneVertex v1{p1, n, uv1, ao1, matId, zoneId};
    SceneVertex v2{p2, n, uv2, ao2, matId, zoneId};
    SceneVertex v3{p3, n, uv3, ao3, matId, zoneId};

    if (!flip) {
        out.push_back(v0); out.push_back(v1); out.push_back(v2);
        out.push_back(v0); out.push_back(v2); out.push_back(v3);
    } else {
        out.push_back(v0); out.push_back(v2); out.push_back(v1);
        out.push_back(v0); out.push_back(v3); out.push_back(v2);
    }
}

void pushBox(std::vector<SceneVertex>& out,
             const glm::mat4& xform,
             const glm::vec3& halfExtents,
             float matId, float zoneId,
             float uvScale = 1.0f,
             float baseAO = 0.85f,
             bool unitUV = false) {
    const glm::vec3 corners[8] = {
        {-halfExtents.x, -halfExtents.y, -halfExtents.z},
        { halfExtents.x, -halfExtents.y, -halfExtents.z},
        { halfExtents.x,  halfExtents.y, -halfExtents.z},
        {-halfExtents.x,  halfExtents.y, -halfExtents.z},
        {-halfExtents.x, -halfExtents.y,  halfExtents.z},
        { halfExtents.x, -halfExtents.y,  halfExtents.z},
        { halfExtents.x,  halfExtents.y,  halfExtents.z},
        {-halfExtents.x,  halfExtents.y,  halfExtents.z}
    };

    glm::vec3 w[8];
    for (int i = 0; i < 8; ++i) {
        w[i] = glm::vec3(xform * glm::vec4(corners[i], 1.0f));
    }
    glm::mat3 normMat = glm::mat3(xform);

    struct Face { int a, b, c, d; glm::vec3 n; float su, sv; };
    const Face faces[6] = {
        {4, 5, 6, 7, {0, 0, 1},  halfExtents.x * 2, halfExtents.y * 2},
        {1, 0, 3, 2, {0, 0, -1}, halfExtents.x * 2, halfExtents.y * 2},
        {5, 1, 2, 6, {1, 0, 0},  halfExtents.z * 2, halfExtents.y * 2},
        {0, 4, 7, 3, {-1, 0, 0}, halfExtents.z * 2, halfExtents.y * 2},
        {7, 6, 2, 3, {0, 1, 0},  halfExtents.x * 2, halfExtents.z * 2},
        {0, 1, 5, 4, {0, -1, 0}, halfExtents.x * 2, halfExtents.z * 2}
    };

    for (const auto& f : faces) {
        glm::vec3 wn = glm::normalize(normMat * f.n);
        float u = unitUV ? 1.0f : (f.su * uvScale);
        float v = unitUV ? 1.0f : (f.sv * uvScale);
        float v0 = unitUV ? 0.0f : 0.0f;
        float aoBot = baseAO * 0.78f;
        float aoTop = baseAO;
        pushSceneQuad(out, w[f.a], w[f.b], w[f.c], w[f.d], wn,
                      {0, v0}, {u, v0}, {u, v}, {0, v},
                      aoBot, aoBot, aoTop, aoTop, matId, zoneId);
    }
}

void pushEmissiveQuad(std::vector<EmissiveVertex>& out,
                      const glm::vec3& p0, const glm::vec3& p1,
                      const glm::vec3& p2, const glm::vec3& p3,
                      const glm::vec3& color, float lightIdx, float kind) {
    EmissiveVertex v0{p0, {0.0f, 0.0f}, color, lightIdx, kind};
    EmissiveVertex v1{p1, {1.0f, 0.0f}, color, lightIdx, kind};
    EmissiveVertex v2{p2, {1.0f, 1.0f}, color, lightIdx, kind};
    EmissiveVertex v3{p3, {0.0f, 1.0f}, color, lightIdx, kind};
    out.push_back(v0); out.push_back(v1); out.push_back(v2);
    out.push_back(v0); out.push_back(v2); out.push_back(v3);
}

void cellCornerHeights(const Cell& c, float& yNW, float& yNE, float& ySE, float& ySW) {
    switch (c.kind) {
        case CellKind::Flat:
            yNW = yNE = ySE = ySW = c.baseY;
            break;
        case CellKind::RampN: // rises toward -Z (North)
            yNW = yNE = c.baseY + c.riseY;
            ySW = ySE = c.baseY;
            break;
        case CellKind::RampS: // rises toward +Z (South)
            yNW = yNE = c.baseY;
            ySW = ySE = c.baseY + c.riseY;
            break;
        case CellKind::RampE: // rises toward +X (East)
            yNW = ySW = c.baseY;
            yNE = ySE = c.baseY + c.riseY;
            break;
        case CellKind::RampW: // rises toward -X (West)
            yNW = ySW = c.baseY + c.riseY;
            yNE = ySE = c.baseY;
            break;
        default:
            yNW = yNE = ySE = ySW = 0.0f;
            break;
    }
}
} // namespace

void LevelMeshes::buildFromLevel(const LevelData& level) {
    destroy();

    std::vector<SceneVertex> sceneVerts;
    std::vector<SceneVertex> decalVerts;
    std::vector<EmissiveVertex> emissiveVerts;
    sceneVerts.reserve(45000);
    decalVerts.reserve(256);
    emissiveVerts.reserve(3000);

    const float S = LevelData::CELL_SIZE;
    const float H = LevelData::CEIL_HEIGHT;
    const float baseH = 0.14f;
    const float baseThick = 0.028f;
    const float crownH = 0.065f;
    const float crownThick = 0.022f;

    // 1. Build Floors, Ceilings, Walls, Baseboards, and Crown Trim for every walkable cell
    for (int gz = 0; gz < LevelData::GRID_H; ++gz) {
        for (int gx = 0; gx < LevelData::GRID_W; ++gx) {
            const Cell& c = level.at(gx, gz);
            if (!c.isWalkable()) continue;

            float x0 = gx * S;
            float x1 = x0 + S;
            float z0 = gz * S;
            float z1 = z0 + S;
            float xm = 0.5f * (x0 + x1);
            float zm = 0.5f * (z0 + z1);

            float yNW, yNE, ySE, ySW;
            cellCornerHeights(c, yNW, yNE, ySE, ySW);
            float yM = 0.25f * (yNW + yNE + ySE + ySW);
            float yN = 0.5f * (yNW + yNE);
            float yS = 0.5f * (ySW + ySE);
            float yE = 0.5f * (yNE + ySE);
            float yW = 0.5f * (yNW + ySW);

            float zId = static_cast<float>(c.zone);

            bool wallN = !level.canStepBetween(gx, gz, gx, gz - 1);
            bool wallS = !level.canStepBetween(gx, gz, gx, gz + 1);
            bool wallE = !level.canStepBetween(gx, gz, gx + 1, gz);
            bool wallW = !level.canStepBetween(gx, gz, gx - 1, gz);

            // Compute floor normal (exact on flat and sloped ramps)
            glm::vec3 pNW(x0, yNW, z0), pNE(x1, yNE, z0), pSE(x1, ySE, z1), pSW(x0, ySW, z1);
            glm::vec3 floorN = glm::normalize(glm::cross(pSW - pNW, pNE - pNW));
            if (floorN.y < 0.0f) floorN = -floorN;
            glm::vec3 ceilN = -floorN;

            // Subdivide floor into 2x2 quads for crisp soft contact AO along walls!
            auto aoCorner = [](bool wA, bool wB) -> float {
                if (wA && wB) return 0.52f;
                if (wA || wB) return 0.68f;
                return 0.96f;
            };
            float aoNW = aoCorner(wallN, wallW);
            float aoNE = aoCorner(wallN, wallE);
            float aoSE = aoCorner(wallS, wallE);
            float aoSW = aoCorner(wallS, wallW);
            float aoN  = wallN ? 0.66f : 1.0f;
            float aoS  = wallS ? 0.66f : 1.0f;
            float aoE  = wallE ? 0.66f : 1.0f;
            float aoW  = wallW ? 0.66f : 1.0f;
            float aoM  = 1.0f;

            glm::vec3 pN(xm, yN, z0), pS(xm, yS, z1), pE(x1, yE, zm), pW(x0, yW, zm), pM(xm, yM, zm);
            float uTile = 1.6f; // carpet tile repeat per cell
            float uh = 0.5f * uTile;

            pushSceneQuad(sceneVerts, pNW, pN, pM, pW, floorN, {0, 0}, {uh, 0}, {uh, uh}, {0, uh}, aoNW, aoN, aoM, aoW, 1.0f, zId);
            pushSceneQuad(sceneVerts, pN, pNE, pE, pM, floorN, {uh, 0}, {uTile, 0}, {uTile, uh}, {uh, uh}, aoN, aoNE, aoE, aoM, 1.0f, zId);
            pushSceneQuad(sceneVerts, pM, pE, pSE, pS, floorN, {uh, uh}, {uTile, uh}, {uTile, uTile}, {uh, uTile}, aoM, aoE, aoSE, aoS, 1.0f, zId);
            pushSceneQuad(sceneVerts, pW, pM, pS, pSW, floorN, {0, uh}, {uh, uh}, {uh, uTile}, {0, uTile}, aoW, aoM, aoS, aoSW, 1.0f, zId);

            // Ceiling 2x2 tiles (with optional eerie missing ceiling tile cavity!)
            glm::vec3 cNW = pNW + glm::vec3(0, H, 0), cNE = pNE + glm::vec3(0, H, 0);
            glm::vec3 cSE = pSE + glm::vec3(0, H, 0), cSW = pSW + glm::vec3(0, H, 0);
            glm::vec3 cN  = pN  + glm::vec3(0, H, 0), cS  = pS  + glm::vec3(0, H, 0);
            glm::vec3 cE  = pE  + glm::vec3(0, H, 0), cW  = pW  + glm::vec3(0, H, 0);
            glm::vec3 cM  = pM  + glm::vec3(0, H, 0);

            auto addCeilQuad = [&](const glm::vec3& q0, const glm::vec3& q1, const glm::vec3& q2, const glm::vec3& q3,
                                   const glm::vec2& t0, const glm::vec2& t1, const glm::vec2& t2, const glm::vec2& t3,
                                   float a0, float a1, float a2, float a3, bool missing) {
                if (!missing) {
                    pushSceneQuad(sceneVerts, q0, q1, q2, q3, ceilN, t0, t1, t2, t3, a0, a1, a2, a3, 2.0f, zId);
                } else {
                    // Recessed dark plenum void above missing acoustic ceiling tile!
                    glm::vec3 up(0.0f, 0.55f, 0.0f);
                    pushSceneQuad(sceneVerts, q0 + up, q1 + up, q2 + up, q3 + up, ceilN, t0, t1, t2, t3, 0.25f, 0.25f, 0.25f, 0.25f, 6.0f, zId);
                    glm::vec3 edges[4][2] = {{q0, q1}, {q1, q2}, {q2, q3}, {q3, q0}};
                    for (int e = 0; e < 4; ++e) {
                        glm::vec3 eDir = edges[e][1] - edges[e][0];
                        glm::vec3 inN = glm::normalize(glm::cross(eDir, glm::vec3(0, 1, 0)));
                        pushSceneQuad(sceneVerts, edges[e][0], edges[e][1], edges[e][1] + up, edges[e][0] + up,
                                      inN, {0, 0}, {1, 0}, {1, 0.5f}, {0, 0.5f}, 0.45f, 0.45f, 0.20f, 0.20f, 3.0f, zId);
                    }
                }
            };

            addCeilQuad(cNW, cN, cM, cW, {0, 0}, {0.5f, 0}, {0.5f, 0.5f}, {0, 0.5f}, aoNW, aoN, aoM, aoW, c.missingTile);
            addCeilQuad(cN, cNE, cE, cM, {0.5f, 0}, {1, 0}, {1, 0.5f}, {0.5f, 0.5f}, aoN, aoNE, aoE, aoM, false);
            addCeilQuad(cM, cE, cSE, cS, {0.5f, 0.5f}, {1, 0.5f}, {1, 1}, {0.5f, 1}, aoM, aoE, aoSE, aoS, false);
            addCeilQuad(cW, cM, cS, cSW, {0, 0.5f}, {0.5f, 0.5f}, {0.5f, 1}, {0, 1}, aoW, aoM, aoS, aoSW, false);

            // Helper to emit a complete interior wall with baseboard, wallpaper, and crown molding
            auto addWall = [&](const glm::vec3& b0, const glm::vec3& b1, const glm::vec3& inwardN,
                               bool leftCornerWall, bool rightCornerWall) {
                float aoL = leftCornerWall ? 0.62f : 0.96f;
                float aoR = rightCornerWall ? 0.62f : 0.96f;
                glm::vec3 t0 = b0 + glm::vec3(0, H, 0);
                glm::vec3 t1 = b1 + glm::vec3(0, H, 0);

                // Wallpaper main section (split vertically in middle for smooth bottom/top seam AO!)
                glm::vec3 wBot0 = b0 + glm::vec3(0, baseH, 0);
                glm::vec3 wBot1 = b1 + glm::vec3(0, baseH, 0);
                glm::vec3 wMid0 = b0 + glm::vec3(0, H * 0.5f, 0);
                glm::vec3 wMid1 = b1 + glm::vec3(0, H * 0.5f, 0);
                glm::vec3 wTop0 = t0 - glm::vec3(0, crownH, 0);
                glm::vec3 wTop1 = t1 - glm::vec3(0, crownH, 0);

                float uW = S / 2.2f;
                pushSceneQuad(sceneVerts, wBot0, wBot1, wMid1, wMid0, inwardN,
                              {0, 0.05f}, {uW, 0.05f}, {uW, 0.50f}, {0, 0.50f},
                              aoL * 0.72f, aoR * 0.72f, aoR, aoL, 0.0f, zId);
                pushSceneQuad(sceneVerts, wMid0, wMid1, wTop1, wTop0, inwardN,
                              {0, 0.50f}, {uW, 0.50f}, {uW, 0.98f}, {0, 0.98f},
                              aoL, aoR, aoR * 0.78f, aoL * 0.78f, 0.0f, zId);

                // 3D Protruding Baseboard (front + top ledge)
                glm::vec3 offB = inwardN * baseThick;
                pushSceneQuad(sceneVerts, b0 + offB, b1 + offB, wBot1 + offB, wBot0 + offB, inwardN,
                              {0, 0}, {uW, 0}, {uW, 0.25f}, {0, 0.25f},
                              aoL * 0.65f, aoR * 0.65f, aoR * 0.90f, aoL * 0.90f, 3.0f, zId);
                pushSceneQuad(sceneVerts, wBot0, wBot1, wBot1 + offB, wBot0 + offB, {0, 1, 0},
                              {0, 0}, {uW, 0}, {uW, 0.08f}, {0, 0.08f},
                              aoL * 0.80f, aoR * 0.80f, aoR * 0.95f, aoL * 0.95f, 3.0f, zId);

                // 3D Protruding Crown Trim (front + bottom ledge)
                glm::vec3 offC = inwardN * crownThick;
                pushSceneQuad(sceneVerts, wTop0 + offC, wTop1 + offC, t1 + offC, t0 + offC, inwardN,
                              {0, 0}, {uW, 0}, {uW, 0.15f}, {0, 0.15f},
                              aoL * 0.85f, aoR * 0.85f, aoR * 0.68f, aoL * 0.68f, 3.0f, zId);
                pushSceneQuad(sceneVerts, wTop0 + offC, wTop1 + offC, wTop1, wTop0, {0, -1, 0},
                              {0, 0}, {uW, 0}, {uW, 0.08f}, {0, 0.08f},
                              aoL * 0.85f, aoR * 0.85f, aoR * 0.75f, aoL * 0.75f, 3.0f, zId);
            };

            if (wallN) addWall(pNW, pNE, {0, 0, 1}, wallW, wallE);
            if (wallS) addWall(pSE, pSW, {0, 0, -1}, wallE, wallW);
            if (wallE) addWall(pNE, pSE, {-1, 0, 0}, wallN, wallS);
            if (wallW) addWall(pSW, pNW, {1, 0, 0}, wallS, wallN);
        }
    }

    // 2. Build Recessed Ceiling Fluorescent Light Fixtures (Housing + Glowing/Dead Diffuser)
    for (size_t i = 0; i < level.lights.size(); ++i) {
        const SceneLight& L = level.lights[i];
        if (!L.isCeilingPanel) continue;

        glm::mat4 m(1.0f);
        m = glm::translate(m, L.pos);
        m = glm::rotate(m, L.panelYaw, glm::vec3(0, 1, 0));
        m = glm::rotate(m, L.slopePitch, glm::vec3(1, 0, 0));

        // Slim dark metallic bezel housing
        pushBox(sceneVerts, glm::translate(m, glm::vec3(0.0f, 0.025f, 0.0f)),
                glm::vec3(0.32f, 0.025f, 0.66f), 3.0f, 0.0f, 1.0f, 0.75f);

        // Glowing (or dead) acrylic panel facing downward
        float hw = 0.28f;
        float hl = 0.62f;
        glm::vec3 q0 = glm::vec3(m * glm::vec4(-hw, -0.002f, -hl, 1.0f));
        glm::vec3 q1 = glm::vec3(m * glm::vec4( hw, -0.002f, -hl, 1.0f));
        glm::vec3 q2 = glm::vec3(m * glm::vec4( hw, -0.002f,  hl, 1.0f));
        glm::vec3 q3 = glm::vec3(m * glm::vec4(-hw, -0.002f,  hl, 1.0f));

        float kind = (L.mode == LightMode::Dead) ? 3.0f : 0.0f;
        pushEmissiveQuad(emissiveVerts, q0, q1, q2, q3, L.color, static_cast<float>(i), kind);
    }

    // 3. Build Procedural Uncanny Props (Pillars, Doors, Exit Sign, Folding Chair, Pipes, Breaker Box, Vents, Puddles)
    for (const SceneProp& prop : level.props) {
        float zId = static_cast<float>(prop.zone);
        glm::mat4 baseM(1.0f);
        baseM = glm::translate(baseM, prop.pos);
        baseM = glm::rotate(baseM, prop.yaw, glm::vec3(0, 1, 0));

        if (prop.kind == PropKind::Pillar) {
            float halfW = prop.scale.x * 0.5f;
            float pH = prop.scale.y;
            // Wallpapered main column shaft (exact single-height UV so no mid-pillar damp seam!)
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0, pH * 0.5f, 0)),
                    glm::vec3(halfW, pH * 0.5f - baseH, halfW), 0.0f, zId, 1.0f, 0.90f, true);
            // Bottom baseboard plinth
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0, baseH * 0.5f, 0)),
                    glm::vec3(halfW + 0.025f, baseH * 0.5f, halfW + 0.025f), 3.0f, zId, 1.0f, 0.72f);
            // Top crown collar
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0, pH - crownH * 0.5f, 0)),
                    glm::vec3(halfW + 0.022f, crownH * 0.5f, halfW + 0.022f), 3.0f, zId, 1.0f, 0.76f);
        } else if (prop.kind == PropKind::ClosedDoor) {
            float dw = 0.96f, dh = 2.15f;
            // Outer metal doorframe posts + header
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(-dw * 0.5f - 0.045f, dh * 0.5f, 0.04f)),
                    glm::vec3(0.045f, dh * 0.5f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(dw * 0.5f + 0.045f, dh * 0.5f, 0.04f)),
                    glm::vec3(0.045f, dh * 0.5f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, dh + 0.045f, 0.04f)),
                    glm::vec3(dw * 0.5f + 0.09f, 0.045f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            // Door leaf with exact [0,1]x[0,1] centered recessed panels
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, dh * 0.5f, 0.02f)),
                    glm::vec3(dw * 0.5f, dh * 0.5f, 0.025f), 4.0f, zId, 1.0f, 0.90f, true);
            // Metallic lever handle
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(dw * 0.36f, 1.02f, 0.08f)),
                    glm::vec3(0.075f, 0.018f, 0.022f), 3.0f, zId, 1.0f, 0.95f);
        } else if (prop.kind == PropKind::AjarDoor) {
            float dw = 0.96f, dh = 2.15f;
            // Frame
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(-dw * 0.5f - 0.045f, dh * 0.5f, 0.04f)),
                    glm::vec3(0.045f, dh * 0.5f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(dw * 0.5f + 0.045f, dh * 0.5f, 0.04f)),
                    glm::vec3(0.045f, dh * 0.5f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, dh + 0.045f, 0.04f)),
                    glm::vec3(dw * 0.5f + 0.09f, 0.045f, 0.06f), 3.0f, zId, 1.0f, 0.78f);
            // Pitch black void backing inside doorframe
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, dh * 0.5f, 0.008f)),
                    glm::vec3(dw * 0.5f, dh * 0.5f, 0.008f), 6.0f, zId, 1.0f, 0.2f);
            // Eerie faint cold vertical light sliver along open side of frame
            glm::vec3 s0 = glm::vec3(baseM * glm::vec4(dw * 0.24f, 0.04f, 0.024f, 1.0f));
            glm::vec3 s1 = glm::vec3(baseM * glm::vec4(dw * 0.48f, 0.04f, 0.024f, 1.0f));
            glm::vec3 s2 = glm::vec3(baseM * glm::vec4(dw * 0.48f, dh - 0.03f, 0.024f, 1.0f));
            glm::vec3 s3 = glm::vec3(baseM * glm::vec4(dw * 0.24f, dh - 0.03f, 0.024f, 1.0f));
            pushEmissiveQuad(emissiveVerts, s0, s1, s2, s3, glm::vec3(0.52f, 0.84f, 1.00f), -1.0f, 2.0f);

            // Slightly ajar door leaf hinged on left post swung -28 deg OUTWARD into corridor (+Z)
            glm::mat4 hinge = glm::translate(baseM, glm::vec3(-dw * 0.5f, 0.0f, 0.055f));
            hinge = glm::rotate(hinge, -0.48f, glm::vec3(0, 1, 0));
            pushBox(sceneVerts, glm::translate(hinge, glm::vec3(dw * 0.5f, dh * 0.5f, 0.0f)),
                    glm::vec3(dw * 0.5f, dh * 0.5f, 0.025f), 4.0f, zId, 1.0f, 0.88f, true);
            pushBox(sceneVerts, glm::translate(hinge, glm::vec3(dw * 0.84f, 1.02f, 0.05f)),
                    glm::vec3(0.075f, 0.018f, 0.022f), 3.0f, zId, 1.0f, 0.95f);
        } else if (prop.kind == PropKind::ExitSign) {
            // Metal housing box
            pushBox(sceneVerts, baseM, glm::vec3(0.28f, 0.14f, 0.045f), 3.0f, zId, 1.0f, 0.85f);
            // Glowing green EXIT sign face
            glm::vec3 q0 = glm::vec3(baseM * glm::vec4(-0.26f, -0.12f, 0.048f, 1.0f));
            glm::vec3 q1 = glm::vec3(baseM * glm::vec4( 0.26f, -0.12f, 0.048f, 1.0f));
            glm::vec3 q2 = glm::vec3(baseM * glm::vec4( 0.26f,  0.12f, 0.048f, 1.0f));
            glm::vec3 q3 = glm::vec3(baseM * glm::vec4(-0.26f,  0.12f, 0.048f, 1.0f));
            pushEmissiveQuad(emissiveVerts, q0, q1, q2, q3, glm::vec3(0.22f, 1.00f, 0.45f), -1.0f, 1.0f);
        } else if (prop.kind == PropKind::Chair) {
            // Uncanny solitary metal folding chair
            // Seat pan
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, 0.45f, 0.0f)),
                    glm::vec3(0.21f, 0.018f, 0.21f), 3.0f, zId, 1.0f, 0.88f);
            // Backrest
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, 0.78f, -0.19f)),
                    glm::vec3(0.21f, 0.12f, 0.016f), 3.0f, zId, 1.0f, 0.90f);
            // 4 legs & rear uprights
            const float lx[2] = {-0.185f, 0.185f};
            for (float x : lx) {
                pushBox(sceneVerts, glm::translate(baseM, glm::vec3(x, 0.225f, 0.18f)),
                        glm::vec3(0.015f, 0.225f, 0.015f), 3.0f, zId, 1.0f, 0.80f);
                pushBox(sceneVerts, glm::translate(baseM, glm::vec3(x, 0.44f, -0.19f)),
                        glm::vec3(0.015f, 0.44f, 0.015f), 3.0f, zId, 1.0f, 0.80f);
            }
        } else if (prop.kind == PropKind::BreakerBox) {
            // Wall-mounted electrical utility cabinet + vertical ceiling conduit pipe
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, 0.0f, 0.06f)),
                    glm::vec3(0.22f, 0.30f, 0.06f), 3.0f, zId, 1.0f, 0.84f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, 0.92f, 0.03f)),
                    glm::vec3(0.022f, 0.62f, 0.022f), 3.0f, zId, 1.0f, 0.80f);
        } else if (prop.kind == PropKind::PipeRun) {
            // Twin overhead industrial utility pipes running along corridor ceiling
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(-1.18f, 0.0f, 0.0f)),
                    glm::vec3(0.042f, 0.042f, S * 0.5f), 3.0f, zId, 1.0f, 0.78f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(-1.04f, 0.03f, 0.0f)),
                    glm::vec3(0.030f, 0.030f, S * 0.5f), 3.0f, zId, 1.0f, 0.78f);
        } else if (prop.kind == PropKind::VentGrille) {
            // Recessed ceiling air-return grille
            pushBox(sceneVerts, baseM, glm::vec3(0.28f, 0.015f, 0.28f), 3.0f, zId, 1.0f, 0.70f);
            pushBox(sceneVerts, glm::translate(baseM, glm::vec3(0.0f, -0.016f, 0.0f)),
                    glm::vec3(0.23f, 0.005f, 0.23f), 6.0f, zId, 1.0f, 0.35f);
        } else if (prop.kind == PropKind::Puddle) {
            // Smooth organic 28-gon shallow water puddle on sunken damp floor (matId = 5)
            const int SEG = 28;
            glm::vec3 center = prop.pos;
            glm::vec3 up(0, 1, 0);
            for (int k = 0; k < SEG; ++k) {
                float a0 = (static_cast<float>(k) / SEG) * 2.0f * PI + prop.yaw;
                float a1 = (static_cast<float>(k + 1) / SEG) * 2.0f * PI + prop.yaw;
                float r0 = 0.42f + 0.11f * std::sin(a0 * 3.0f + prop.pos.x) + 0.05f * std::cos(a0 * 5.0f + prop.pos.z);
                float r1 = 0.42f + 0.11f * std::sin(a1 * 3.0f + prop.pos.x) + 0.05f * std::cos(a1 * 5.0f + prop.pos.z);
                glm::vec3 p0 = center + glm::vec3(std::cos(a0) * r0 * prop.scale.x, 0.0f, std::sin(a0) * r0 * prop.scale.z);
                glm::vec3 p1 = center + glm::vec3(std::cos(a1) * r1 * prop.scale.x, 0.0f, std::sin(a1) * r1 * prop.scale.z);
                sceneVerts.push_back({center, up, {0.5f, 0.5f}, 0.95f, 5.0f, zId});
                sceneVerts.push_back({p1, up, {1.0f, 0.5f}, 0.72f, 5.0f, zId});
                sceneVerts.push_back({p0, up, {0.5f, 1.0f}, 0.72f, 5.0f, zId});
            }
        } else if (prop.kind == PropKind::TallyDecal) {
            float hw = prop.scale.x * 0.5f;
            float hh = prop.scale.y * 0.5f;
            glm::vec3 p0 = glm::vec3(baseM * glm::vec4(-hw, -hh, 0.015f, 1.0f));
            glm::vec3 p1 = glm::vec3(baseM * glm::vec4( hw, -hh, 0.015f, 1.0f));
            glm::vec3 p2 = glm::vec3(baseM * glm::vec4( hw,  hh, 0.015f, 1.0f));
            glm::vec3 p3 = glm::vec3(baseM * glm::vec4(-hw,  hh, 0.015f, 1.0f));
            glm::vec3 n = glm::normalize(glm::mat3(baseM) * glm::vec3(0, 0, 1));
            pushSceneQuad(decalVerts, p0, p1, p2, p3, n,
                          {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
                          0.95f, 0.95f, 0.95f, 0.95f, 7.0f, zId);
        }
    }

    // Upload Scene VAO/VBO
    sceneVertexCount = static_cast<GLsizei>(sceneVerts.size());
    glGenVertexArrays(1, &sceneVAO);
    glGenBuffers(1, &sceneVBO);
    glBindVertexArray(sceneVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sceneVBO);
    glBufferData(GL_ARRAY_BUFFER, sceneVerts.size() * sizeof(SceneVertex), sceneVerts.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, ao));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, matId));
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, zoneId));

    // Upload Emissive VAO/VBO
    emissiveVertexCount = static_cast<GLsizei>(emissiveVerts.size());
    glGenVertexArrays(1, &emissiveVAO);
    glGenBuffers(1, &emissiveVBO);
    glBindVertexArray(emissiveVAO);
    glBindBuffer(GL_ARRAY_BUFFER, emissiveVBO);
    glBufferData(GL_ARRAY_BUFFER, emissiveVerts.size() * sizeof(EmissiveVertex), emissiveVerts.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, uv));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, color));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, lightIndex));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, kind));

    // Upload Decal VAO/VBO (procedural charcoal wall markings)
    decalVertexCount = static_cast<GLsizei>(decalVerts.size());
    if (decalVertexCount > 0) {
        glGenVertexArrays(1, &decalVAO);
        glGenBuffers(1, &decalVBO);
        glBindVertexArray(decalVAO);
        glBindBuffer(GL_ARRAY_BUFFER, decalVBO);
        glBufferData(GL_ARRAY_BUFFER, decalVerts.size() * sizeof(SceneVertex), decalVerts.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, pos));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, uv));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, ao));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, matId));
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (void*)offsetof(SceneVertex, zoneId));
    }

    // Prepare dynamic Glowstick VAO/VBO
    glGenVertexArrays(1, &glowstickVAO);
    glGenBuffers(1, &glowstickVBO);
    glBindVertexArray(glowstickVAO);
    glBindBuffer(GL_ARRAY_BUFFER, glowstickVBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, uv));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, color));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, lightIndex));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(EmissiveVertex), (void*)offsetof(EmissiveVertex, kind));

    glBindVertexArray(0);
}

void LevelMeshes::rebuildGlowsticks(const std::vector<Glowstick>& sticks) {
    std::vector<EmissiveVertex> verts;
    verts.reserve(sticks.size() * 64);

    const int SIDES = 6;
    const float halfLen = 0.13f;
    const float rad = 0.017f;

    for (const auto& s : sticks) {
        glm::mat4 m(1.0f);
        m = glm::translate(m, s.pos + glm::vec3(0.0f, rad + 0.004f, 0.0f));
        m = glm::rotate(m, s.yaw, glm::vec3(0, 1, 0));

        for (int i = 0; i < SIDES; ++i) {
            float a0 = (static_cast<float>(i) / SIDES) * 2.0f * PI;
            float a1 = (static_cast<float>(i + 1) / SIDES) * 2.0f * PI;
            glm::vec3 p0 = glm::vec3(m * glm::vec4(-halfLen, std::sin(a0) * rad, std::cos(a0) * rad, 1.0f));
            glm::vec3 p1 = glm::vec3(m * glm::vec4( halfLen, std::sin(a0) * rad, std::cos(a0) * rad, 1.0f));
            glm::vec3 p2 = glm::vec3(m * glm::vec4( halfLen, std::sin(a1) * rad, std::cos(a1) * rad, 1.0f));
            glm::vec3 p3 = glm::vec3(m * glm::vec4(-halfLen, std::sin(a1) * rad, std::cos(a1) * rad, 1.0f));
            pushEmissiveQuad(verts, p0, p1, p2, p3, s.color, -1.0f, 4.0f);
        }
    }

    glowstickVertexCount = static_cast<GLsizei>(verts.size());
    if (glowstickVAO != 0) {
        glBindVertexArray(glowstickVAO);
        glBindBuffer(GL_ARRAY_BUFFER, glowstickVBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(EmissiveVertex), verts.data(), GL_DYNAMIC_DRAW);
        glBindVertexArray(0);
    }
}

void LevelMeshes::drawScene() const {
    if (sceneVAO == 0 || sceneVertexCount == 0) return;
    glBindVertexArray(sceneVAO);
    glDrawArrays(GL_TRIANGLES, 0, sceneVertexCount);
    glBindVertexArray(0);
}

void LevelMeshes::drawDecals() const {
    if (decalVAO == 0 || decalVertexCount == 0) return;
    glBindVertexArray(decalVAO);
    glDrawArrays(GL_TRIANGLES, 0, decalVertexCount);
    glBindVertexArray(0);
}

void LevelMeshes::drawEmissive() const {
    if (emissiveVAO == 0 || emissiveVertexCount == 0) return;
    glBindVertexArray(emissiveVAO);
    glDrawArrays(GL_TRIANGLES, 0, emissiveVertexCount);
    glBindVertexArray(0);
}

void LevelMeshes::drawGlowsticks() const {
    if (glowstickVAO == 0 || glowstickVertexCount == 0) return;
    glBindVertexArray(glowstickVAO);
    glDrawArrays(GL_TRIANGLES, 0, glowstickVertexCount);
    glBindVertexArray(0);
}

void LevelMeshes::destroy() {
    if (sceneVBO) glDeleteBuffers(1, &sceneVBO);
    if (sceneVAO) glDeleteVertexArrays(1, &sceneVAO);
    if (decalVBO) glDeleteBuffers(1, &decalVBO);
    if (decalVAO) glDeleteVertexArrays(1, &decalVAO);
    if (emissiveVBO) glDeleteBuffers(1, &emissiveVBO);
    if (emissiveVAO) glDeleteVertexArrays(1, &emissiveVAO);
    if (glowstickVBO) glDeleteBuffers(1, &glowstickVBO);
    if (glowstickVAO) glDeleteVertexArrays(1, &glowstickVAO);
    sceneVBO = sceneVAO = decalVBO = decalVAO = 0;
    emissiveVBO = emissiveVAO = glowstickVBO = glowstickVAO = 0;
    sceneVertexCount = decalVertexCount = emissiveVertexCount = glowstickVertexCount = 0;
}
