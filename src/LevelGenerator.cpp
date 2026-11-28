#include "LevelGenerator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <queue>
#include <random>

namespace {
constexpr int DX[4] = {0, 0, 1, -1}; // 0=N(-Z), 1=S(+Z), 2=E(+X), 3=W(-X)
constexpr int DZ[4] = {-1, 1, 0, 0};
constexpr int OPP[4] = {1, 0, 3, 2};

float dirToYawDeg(int dir) {
    // OpenGL camera convention: yaw 0 -> +X, -90 -> -Z, +90 -> +Z, 180 -> -X
    switch (dir) {
        case 0: return -90.0f; // North (-Z)
        case 1: return 90.0f;  // South (+Z)
        case 2: return 0.0f;   // East (+X)
        case 3: return 180.0f; // West (-X)
        default: return -90.0f;
    }
}

float dirToPropYawRad(int dir) {
    // Facing direction in radians around +Y
    switch (dir) {
        case 0: return 3.14159265f;       // facing -Z
        case 1: return 0.0f;              // facing +Z
        case 2: return 1.57079632f;       // facing +X
        case 3: return -1.57079632f;      // facing -X
        default: return 0.0f;
    }
}

CellKind rampKindRisingToward(int dir) {
    switch (dir) {
        case 0: return CellKind::RampN;
        case 1: return CellKind::RampS;
        case 2: return CellKind::RampE;
        case 3: return CellKind::RampW;
        default: return CellKind::Flat;
    }
}
} // namespace

LevelData::LevelData() : grid(GRID_W * GRID_H) {}

bool LevelData::inBounds(int gx, int gz) const {
    return gx >= 0 && gx < GRID_W && gz >= 0 && gz < GRID_H;
}

const Cell& LevelData::at(int gx, int gz) const {
    static const Cell solidCell{};
    if (!inBounds(gx, gz)) return solidCell;
    return grid[gz * GRID_W + gx];
}

Cell& LevelData::atMut(int gx, int gz) {
    return grid[gz * GRID_W + gx];
}

bool LevelData::isWalkable(int gx, int gz) const {
    return inBounds(gx, gz) && at(gx, gz).isWalkable();
}

float LevelData::edgeHeight(int gx, int gz, int dir) const {
    const Cell& c = at(gx, gz);
    if (!c.isWalkable()) return -9999.0f;
    switch (c.kind) {
        case CellKind::Flat:
            return c.baseY;
        case CellKind::RampN: // rises toward -Z (0)
            if (dir == 0) return c.baseY + c.riseY;
            if (dir == 1) return c.baseY;
            return -9999.0f;
        case CellKind::RampS: // rises toward +Z (1)
            if (dir == 1) return c.baseY + c.riseY;
            if (dir == 0) return c.baseY;
            return -9999.0f;
        case CellKind::RampE: // rises toward +X (2)
            if (dir == 2) return c.baseY + c.riseY;
            if (dir == 3) return c.baseY;
            return -9999.0f;
        case CellKind::RampW: // rises toward -X (3)
            if (dir == 3) return c.baseY + c.riseY;
            if (dir == 2) return c.baseY;
            return -9999.0f;
        default:
            return -9999.0f;
    }
}

bool LevelData::canStepBetween(int gx1, int gz1, int gx2, int gz2) const {
    if (!isWalkable(gx1, gz1) || !isWalkable(gx2, gz2)) return false;
    int dx = gx2 - gx1;
    int dz = gz2 - gz1;
    int dir = -1;
    for (int d = 0; d < 4; ++d) {
        if (DX[d] == dx && DZ[d] == dz) {
            dir = d;
            break;
        }
    }
    if (dir < 0) return false;
    float h1 = edgeHeight(gx1, gz1, dir);
    float h2 = edgeHeight(gx2, gz2, OPP[dir]);
    if (h1 < -9000.0f || h2 < -9000.0f) return false;
    return std::fabs(h1 - h2) < 0.02f;
}

float LevelData::getFloorHeightAt(float x, float z) const {
    int gx = static_cast<int>(std::floor(x / CELL_SIZE));
    int gz = static_cast<int>(std::floor(z / CELL_SIZE));
    const Cell& c = at(gx, gz);
    if (!c.isWalkable()) return 0.0f;

    float lx = std::clamp((x - gx * CELL_SIZE) / CELL_SIZE, 0.0f, 1.0f);
    float lz = std::clamp((z - gz * CELL_SIZE) / CELL_SIZE, 0.0f, 1.0f);
    switch (c.kind) {
        case CellKind::Flat:  return c.baseY;
        case CellKind::RampN: return c.baseY + c.riseY * (1.0f - lz);
        case CellKind::RampS: return c.baseY + c.riseY * lz;
        case CellKind::RampE: return c.baseY + c.riseY * lx;
        case CellKind::RampW: return c.baseY + c.riseY * (1.0f - lx);
        default:              return 0.0f;
    }
}

float LevelData::getCeilHeightAt(float x, float z) const {
    return getFloorHeightAt(x, z) + CEIL_HEIGHT;
}

ZoneType LevelData::getZoneAt(float x, float z) const {
    int gx = static_cast<int>(std::floor(x / CELL_SIZE));
    int gz = static_cast<int>(std::floor(z / CELL_SIZE));
    const Cell& c = at(gx, gz);
    return c.isWalkable() ? c.zone : ZoneType::ClassicYellow;
}

glm::vec3 LevelData::cellCenter(int gx, int gz) const {
    float cx = (gx + 0.5f) * CELL_SIZE;
    float cz = (gz + 0.5f) * CELL_SIZE;
    float cy = getFloorHeightAt(cx, cz);
    return glm::vec3(cx, cy, cz);
}

const char* LevelData::zoneName(ZoneType z) const {
    switch (z) {
        case ZoneType::ClassicYellow: return "LEVEL 0 - YELLOW CORRIDORS";
        case ZoneType::DampSunken:    return "SUB-LEVEL -1 - DAMP SUMP";
        case ZoneType::ColdUpper:     return "UPPER WING +1 - COLD OFFICE";
        case ZoneType::DimAnomaly:    return "SECTOR 0-B - DIM ANOMALY";
        default:                      return "BACKROOMS";
    }
}

void LevelData::generate(unsigned int seedOverride) {
    unsigned int baseSeed = seedOverride;
    if (baseSeed == 0) {
        std::random_device rd;
        auto now = static_cast<unsigned int>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        baseSeed = rd() ^ (now * 2654435761u);
        if (baseSeed == 0) baseSeed = 1337u;
    }

    for (unsigned int attempt = 0; attempt < 256; ++attempt) {
        unsigned int candidate = baseSeed + attempt * 9973u;
        if (tryGenerateWithSeed(candidate)) {
            seed = candidate;
            buildColliders();
            populateLightsAndProps(seed);
            buildTourViewpoints();
            std::cout << "[LevelGenerator] Generated seed=" << seed
                      << " | cells=" << stats.walkableCells
                      << " | corridors=" << stats.corridorCount
                      << " | corners=" << stats.cornerCount
                      << " | branches=" << stats.branchCount
                      << " | upRamps=" << stats.upRampCount
                      << " | downRamps=" << stats.downRampCount
                      << " | lights=" << stats.activeLights
                      << " (dead=" << stats.deadLights << ")" << std::endl;
            return;
        }
    }

    // Fallback deterministic seed guaranteed to succeed
    tryGenerateWithSeed(424242u);
    seed = 424242u;
    buildColliders();
    populateLightsAndProps(seed);
    buildTourViewpoints();
}

bool LevelData::tryGenerateWithSeed(unsigned int s) {
    std::mt19937 rng(s);
    grid.assign(GRID_W * GRID_H, Cell{});
    lights.clear();
    props.clear();
    inspectables.clear();
    inspectables.clear();
    colliders.clear();
    tourViewpoints.clear();
    stats = LevelStats{};

    auto canCarveFlatCell = [&](int gx, int gz, int fromX, int fromZ) -> bool {
        if (gx <= 1 || gx >= GRID_W - 2 || gz <= 1 || gz >= GRID_H - 2) return false;
        if (at(gx, gz).isWalkable()) return false;
        // Keep 1-cell solid wall buffer from any existing walkable cell except the parent cell
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                int nx = gx + ox;
                int nz = gz + oz;
                if (nx == fromX && nz == fromZ) continue;
                if (ox != 0 && oz != 0) {
                    // Diagonal neighbor: allow if it's adjacent to parent cell (same lobby/junction)
                    if (std::abs(nx - fromX) + std::abs(nz - fromZ) == 1) continue;
                }
                if (at(nx, nz).isWalkable()) return false;
            }
        }
        return true;
    };

    auto carveFlat = [&](int gx, int gz, int level, float y, ZoneType zone, bool lobby = false) {
        Cell& c = atMut(gx, gz);
        c.kind = CellKind::Flat;
        c.level = level;
        c.baseY = y;
        c.riseY = 0.0f;
        c.zone = zone;
        c.isLobby = lobby;
    };

    // Helper: carve a corridor run of length len starting from (sx, sz) in direction dir
    auto carveCorridor = [&](int sx, int sz, int dir, int len, int level, float y, ZoneType zone,
                             std::vector<std::pair<int, int>>& carved) -> int {
        int cx = sx, cz = sz;
        int steps = 0;
        for (int i = 0; i < len; ++i) {
            int nx = cx + DX[dir];
            int nz = cz + DZ[dir];
            if (!canCarveFlatCell(nx, nz, cx, cz)) break;
            carveFlat(nx, nz, level, y, zone, false);
            carved.push_back({nx, nz});
            cx = nx;
            cz = nz;
            ++steps;
        }
        return steps;
    };

    // 1. Central Starting Lobby (3x3) on Level 0
    int cx0 = GRID_W / 2;
    int cz0 = GRID_H / 2;
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            carveFlat(cx0 + dx, cz0 + dz, 0, 0.0f, ZoneType::ClassicYellow, true);
        }
    }

    // Spawn near south-west of lobby looking across lobby toward an exit corridor
    std::vector<std::pair<int, int>> level0Cells;
    std::vector<int> dirs = {0, 1, 2, 3};
    std::shuffle(dirs.begin(), dirs.end(), rng);

    // 2. Carve 4 radiating corridors out of the Lobby
    int mainExitDir = dirs[0];
    for (int d : dirs) {
        int sx = cx0 + DX[d];
        int sz = cz0 + DZ[d];
        int len = std::uniform_int_distribution<int>(4, 6)(rng);
        carveCorridor(sx, sz, d, len, 0, 0.0f, ZoneType::ClassicYellow, level0Cells);
    }

    // 3. Expand Level 0 with turns, branches, and corridors
    for (int iter = 0; iter < 55 && level0Cells.size() < 68; ++iter) {
        if (level0Cells.empty()) break;
        int idx = std::uniform_int_distribution<int>(0, static_cast<int>(level0Cells.size()) - 1)(rng);
        auto [sx, sz] = level0Cells[idx];
        std::vector<int> tryDirs = {0, 1, 2, 3};
        std::shuffle(tryDirs.begin(), tryDirs.end(), rng);
        for (int d : tryDirs) {
            int len = std::uniform_int_distribution<int>(3, 6)(rng);
            int made = carveCorridor(sx, sz, d, len, 0, 0.0f, ZoneType::ClassicYellow, level0Cells);
            if (made >= 2) {
                // Occasionally add an immediate 90-degree turn at the end
                auto [ex, ez] = level0Cells.back();
                int perp1 = (d < 2) ? 2 : 0;
                int perp2 = (d < 2) ? 3 : 1;
                int turnDir = (rng() % 2 == 0) ? perp1 : perp2;
                int turnLen = std::uniform_int_distribution<int>(2, 4)(rng);
                carveCorridor(ex, ez, turnDir, turnLen, 0, 0.0f, ZoneType::ClassicYellow, level0Cells);
                break;
            }
        }
    }

    // Helper to place a 2-cell ramp + landing + wing at targetLevel (-1 or +1)
    auto placeRampAndWing = [&](int targetLevel, ZoneType wingZone) -> bool {
        std::vector<std::tuple<int, int, int>> candidates;
        for (auto [gx, gz] : level0Cells) {
            if (at(gx, gz).isLobby) continue;
            for (int d = 0; d < 4; ++d) {
                int r1x = gx + DX[d], r1z = gz + DZ[d];
                int r2x = gx + DX[d] * 2, r2z = gz + DZ[d] * 2;
                int lx = gx + DX[d] * 3, lz = gz + DZ[d] * 3;
                if (lx <= 2 || lx >= GRID_W - 3 || lz <= 2 || lz >= GRID_H - 3) continue;
                // Check ramp cells and their side buffers are completely solid
                bool ok = true;
                int perpX = (d < 2) ? 1 : 0;
                int perpZ = (d < 2) ? 0 : 1;
                for (int step = 1; step <= 3; ++step) {
                    int px = gx + DX[d] * step;
                    int pz = gz + DZ[d] * step;
                    if (at(px, pz).isWalkable()) { ok = false; break; }
                    if (at(px + perpX, pz + perpZ).isWalkable()) { ok = false; break; }
                    if (at(px - perpX, pz - perpZ).isWalkable()) { ok = false; break; }
                }
                // Landing cell also needs forward cell solid so it doesn't collide unexpectedly
                if (ok && at(lx + DX[d], lz + DZ[d]).isWalkable()) ok = false;
                if (ok) candidates.emplace_back(gx, gz, d);
            }
        }
        if (candidates.empty()) return false;
        std::shuffle(candidates.begin(), candidates.end(), rng);

        for (auto [gx, gz, d] : candidates) {
            int r1x = gx + DX[d], r1z = gz + DZ[d];
            int r2x = gx + DX[d] * 2, r2z = gz + DZ[d] * 2;
            int lx = gx + DX[d] * 3, lz = gz + DZ[d] * 3;

            Cell& r1 = atMut(r1x, r1z);
            Cell& r2 = atMut(r2x, r2z);
            if (targetLevel > 0) {
                // Upward ramp going in direction d: rises toward d
                r1.kind = rampKindRisingToward(d);
                r1.baseY = 0.0f;
                r1.riseY = RAMP_CELL_RISE;
                r1.level = 1;
                r1.zone = wingZone;

                r2.kind = rampKindRisingToward(d);
                r2.baseY = RAMP_CELL_RISE;
                r2.riseY = RAMP_CELL_RISE;
                r2.level = 1;
                r2.zone = wingZone;
            } else {
                // Downward ramp going in direction d: rises toward OPP[d]
                r1.kind = rampKindRisingToward(OPP[d]);
                r1.baseY = -RAMP_CELL_RISE;
                r1.riseY = RAMP_CELL_RISE;
                r1.level = -1;
                r1.zone = wingZone;

                r2.kind = rampKindRisingToward(OPP[d]);
                r2.baseY = -LEVEL_STEP;
                r2.riseY = RAMP_CELL_RISE;
                r2.level = -1;
                r2.zone = wingZone;
            }

            float targetY = targetLevel * LEVEL_STEP;
            carveFlat(lx, lz, targetLevel, targetY, wingZone, false);

            std::vector<std::pair<int, int>> wingCells;
            wingCells.push_back({lx, lz});

            // Carve at least 2-4 corridors in the new wing
            int perp1 = (d < 2) ? 2 : 0;
            int perp2 = (d < 2) ? 3 : 1;
            std::vector<int> wingDirs = {d, perp1, perp2};
            std::shuffle(wingDirs.begin(), wingDirs.end(), rng);
            for (int wd : wingDirs) {
                int len = std::uniform_int_distribution<int>(3, 5)(rng);
                carveCorridor(lx, lz, wd, len, targetLevel, targetY, wingZone, wingCells);
            }
            for (int iter = 0; iter < 24 && wingCells.size() < 24; ++iter) {
                int idx = std::uniform_int_distribution<int>(0, static_cast<int>(wingCells.size()) - 1)(rng);
                auto [wx, wz] = wingCells[idx];
                std::vector<int> tryD = {0, 1, 2, 3};
                std::shuffle(tryD.begin(), tryD.end(), rng);
                for (int wd : tryD) {
                    int len = std::uniform_int_distribution<int>(2, 5)(rng);
                    if (carveCorridor(wx, wz, wd, len, targetLevel, targetY, wingZone, wingCells) >= 2) {
                        break;
                    }
                }
            }

            // Ensure the wing has meaningful size (>= 7 walkable cells beyond ramp)
            if (wingCells.size() >= 7) {
                // In sunken zone, mark several cells with shallow reflective puddles
                if (targetLevel < 0) {
                    for (size_t i = 1; i < wingCells.size(); ++i) {
                        if (rng() % 3 == 0) {
                            atMut(wingCells[i].first, wingCells[i].second).hasPuddle = true;
                        }
                    }
                }
                return true;
            }

            // Undo if wing was too cramped and try next candidate
            r1 = Cell{};
            r2 = Cell{};
            for (auto [wx, wz] : wingCells) {
                atMut(wx, wz) = Cell{};
            }
        }
        return false;
    };

    // 4. Guaranteed Downward Ramp -> Damp Sunken Zone (-1)
    if (!placeRampAndWing(-1, ZoneType::DampSunken)) return false;

    // 5. Guaranteed Upward Ramp -> Cold Upper Wing (+1)
    if (!placeRampAndWing(+1, ZoneType::ColdUpper)) return false;

    // 6. Pick a distinct Level 0 branch/corridor tip to mark as DimAnomaly (mild-horror dark wing)
    std::vector<std::pair<int, int>> deadEndsL0;
    for (auto [gx, gz] : level0Cells) {
        if (at(gx, gz).isLobby) continue;
        int deg = 0;
        for (int d = 0; d < 4; ++d) {
            if (canStepBetween(gx, gz, gx + DX[d], gz + DZ[d])) ++deg;
        }
        if (deg == 1) deadEndsL0.push_back({gx, gz});
    }
    if (!deadEndsL0.empty()) {
        std::shuffle(deadEndsL0.begin(), deadEndsL0.end(), rng);
        auto [dx, dz] = deadEndsL0[0];
        // Walk back up to 5 cells from this dead end to paint a moody dim anomaly corridor
        int cx = dx, cz = dz;
        int prevX = -1, prevZ = -1;
        for (int step = 0; step < 5; ++step) {
            if (at(cx, cz).isLobby || at(cx, cz).isRamp()) break;
            atMut(cx, cz).zone = ZoneType::DimAnomaly;
            int nextX = -1, nextZ = -1, openCount = 0;
            for (int d = 0; d < 4; ++d) {
                int nx = cx + DX[d], nz = cz + DZ[d];
                if (canStepBetween(cx, cz, nx, nz)) {
                    ++openCount;
                    if (nx != prevX || nz != prevZ) {
                        nextX = nx;
                        nextZ = nz;
                    }
                }
            }
            if (step > 0 && openCount >= 3) break;
            if (nextX < 0) break;
            prevX = cx;
            prevZ = cz;
            cx = nextX;
            cz = nextZ;
        }
    }

    // 7. Sprinkle occasional missing acoustic ceiling tiles in non-ramp cells
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            Cell& c = atMut(gx, gz);
            if (c.kind == CellKind::Flat && !c.isLobby && (rng() % 11 == 0)) {
                c.missingTile = true;
            }
        }
    }

    // Spawn at lobby center looking directly down the main corridor
    spawnPos = cellCenter(cx0, cz0);
    spawnPos.y += EYE_HEIGHT;
    spawnYaw = dirToYawDeg(mainExitDir);

    return validateConnectivityAndMetrics();
}

bool LevelData::validateConnectivityAndMetrics() {
    int totalWalkable = 0;
    int startGX = static_cast<int>(std::floor(spawnPos.x / CELL_SIZE));
    int startGZ = static_cast<int>(std::floor(spawnPos.z / CELL_SIZE));
    if (!isWalkable(startGX, startGZ)) return false;

    for (int gz = 0; gz < GRID_H; ++gz) {
        for (int gx = 0; gx < GRID_W; ++gx) {
            if (isWalkable(gx, gz)) ++totalWalkable;
        }
    }

    // BFS flood-fill using exact walkable edge matching
    std::vector<bool> visited(GRID_W * GRID_H, false);
    std::queue<std::pair<int, int>> q;
    q.push({startGX, startGZ});
    visited[startGZ * GRID_W + startGX] = true;
    int reached = 0;

    while (!q.empty()) {
        auto [gx, gz] = q.front();
        q.pop();
        ++reached;
        for (int d = 0; d < 4; ++d) {
            int nx = gx + DX[d];
            int nz = gz + DZ[d];
            if (inBounds(nx, nz) && !visited[nz * GRID_W + nx] && canStepBetween(gx, gz, nx, nz)) {
                visited[nz * GRID_W + nx] = true;
                q.push({nx, nz});
            }
        }
    }
    if (reached != totalWalkable) return false;

    // Count corridors (maximal horizontal and vertical runs >= 2 cells), corners, branches, ramps
    int corridors = 0;
    for (int gz = 0; gz < GRID_H; ++gz) {
        int run = 0;
        for (int gx = 0; gx < GRID_W; ++gx) {
            if (isWalkable(gx, gz) && !at(gx, gz).isLobby) {
                if (run == 0 || canStepBetween(gx - 1, gz, gx, gz)) {
                    ++run;
                } else {
                    if (run >= 3) ++corridors;
                    run = 1;
                }
            } else {
                if (run >= 3) ++corridors;
                run = 0;
            }
        }
        if (run >= 3) ++corridors;
    }
    for (int gx = 0; gx < GRID_W; ++gx) {
        int run = 0;
        for (int gz = 0; gz < GRID_H; ++gz) {
            if (isWalkable(gx, gz) && !at(gx, gz).isLobby) {
                if (run == 0 || canStepBetween(gx, gz - 1, gx, gz)) {
                    ++run;
                } else {
                    if (run >= 3) ++corridors;
                    run = 1;
                }
            } else {
                if (run >= 3) ++corridors;
                run = 0;
            }
        }
        if (run >= 3) ++corridors;
    }

    int corners = 0;
    int branches = 0;
    int upRampCells = 0;
    int downRampCells = 0;
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (!c.isWalkable()) continue;
            if (c.isRamp()) {
                if (c.level > 0) ++upRampCells;
                if (c.level < 0) ++downRampCells;
            }
            if (c.isLobby) continue;
            bool n = canStepBetween(gx, gz, gx, gz - 1);
            bool s = canStepBetween(gx, gz, gx, gz + 1);
            bool e = canStepBetween(gx, gz, gx + 1, gz);
            bool w = canStepBetween(gx, gz, gx - 1, gz);
            int deg = (int)n + (int)s + (int)e + (int)w;
            if (deg == 2 && ((n || s) && (e || w))) ++corners;
            if (deg >= 3) ++branches;
        }
    }

    stats.walkableCells = totalWalkable;
    stats.corridorCount = corridors;
    stats.cornerCount = corners;
    stats.branchCount = branches;
    stats.upRampCount = upRampCells / 2;
    stats.downRampCount = downRampCells / 2;

    // Enforce ALL assignment constraints with generous margin
    return (corridors >= 8) && (corners >= 4) && (branches >= 2) &&
           (stats.upRampCount >= 1) && (stats.downRampCount >= 1);
}

void LevelData::buildColliders() {
    colliders.clear();
    const float wallThick = 0.08f;

    for (int gz = 0; gz < GRID_H; ++gz) {
        for (int gx = 0; gx < GRID_W; ++gx) {
            float x0 = gx * CELL_SIZE;
            float z0 = gz * CELL_SIZE;
            float x1 = x0 + CELL_SIZE;
            float z1 = z0 + CELL_SIZE;
            if (!isWalkable(gx, gz)) {
                // Only add solid cell collider if adjacent to at least one walkable cell (fast!)
                bool touchesWalkable = false;
                for (int oz = -1; oz <= 1 && !touchesWalkable; ++oz) {
                    for (int ox = -1; ox <= 1; ++ox) {
                        if (isWalkable(gx + ox, gz + oz)) {
                            touchesWalkable = true;
                            break;
                        }
                    }
                }
                if (touchesWalkable) {
                    colliders.push_back({x0, z0, x1, z1});
                }
            } else {
                // Also add thin edge colliders if an adjacent walkable cell is height-mismatched
                for (int d = 0; d < 4; ++d) {
                    int nx = gx + DX[d];
                    int nz = gz + DZ[d];
                    if (isWalkable(nx, nz) && !canStepBetween(gx, gz, nx, nz)) {
                        if (d == 0) colliders.push_back({x0, z0 - wallThick, x1, z0 + wallThick});
                        if (d == 1) colliders.push_back({x0, z1 - wallThick, x1, z1 + wallThick});
                        if (d == 2) colliders.push_back({x1 - wallThick, z0, x1 + wallThick, z1});
                        if (d == 3) colliders.push_back({x0 - wallThick, z0, x0 + wallThick, z1});
                    }
                }
            }
        }
    }
}

void LevelData::populateLightsAndProps(unsigned int s) {
    std::mt19937 rng(s ^ 0x9E3779B9u);
    lights.clear();
    props.clear();
    inspectables.clear();

    auto zoneLightColor = [](ZoneType z) -> glm::vec3 {
        switch (z) {
            case ZoneType::ClassicYellow: return glm::vec3(1.00f, 0.93f, 0.68f); // sickly warm fluorescent
            case ZoneType::DampSunken:    return glm::vec3(0.84f, 0.90f, 0.62f); // damp greenish-amber
            case ZoneType::ColdUpper:     return glm::vec3(0.76f, 0.95f, 0.94f); // sterile pale cyan-white
            case ZoneType::DimAnomaly:    return glm::vec3(0.95f, 0.80f, 0.52f); // dim dying warm tube
            default:                      return glm::vec3(1.00f, 0.93f, 0.70f);
        }
    };

    // 1. Place Lobby corner pillars (offset cleanly from center spawn so spawn is completely unobstructed)
    int cx0 = GRID_W / 2;
    int cz0 = GRID_H / 2;
    const int pillarOffsets[2][2] = {{-1, -1}, {1, 1}};
    for (int i = 0; i < 2; ++i) {
        int px = cx0 + pillarOffsets[i][0];
        int pz = cz0 + pillarOffsets[i][1];
        if (at(px, pz).isLobby) {
            glm::vec3 pPos = cellCenter(px, pz);
            // Offset slightly toward lobby corner so passage remains wide
            pPos.x += pillarOffsets[i][0] * 0.35f;
            pPos.z += pillarOffsets[i][1] * 0.35f;
            props.push_back({PropKind::Pillar, pPos, 0.0f, glm::vec3(0.52f, CEIL_HEIGHT, 0.52f), true, ZoneType::ClassicYellow});
            float half = 0.28f;
            colliders.push_back({pPos.x - half, pPos.z - half, pPos.x + half, pPos.z + half});
        }
    }

    // 2. Place ceiling fluorescent light fixtures across corridors, rooms, and ramps
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (!c.isWalkable()) continue;

            bool placeLight = false;
            if (c.isLobby) {
                placeLight = (gx == cx0 && gz == cz0) || ((gx + gz) % 2 == 0 && !(gx == cx0 - 1 && gz == cz0 - 1) && !(gx == cx0 + 1 && gz == cz0 + 1));
            } else if (c.isRamp()) {
                // Put one light on the upper ramp cell for dramatic downward illumination
                placeLight = (std::fabs(c.baseY) < 0.1f || std::fabs(c.baseY - RAMP_CELL_RISE) < 0.1f);
            } else {
                // Checkerboard-spaced along corridors + always on T-junctions
                int deg = 0;
                for (int d = 0; d < 4; ++d) {
                    if (canStepBetween(gx, gz, gx + DX[d], gz + DZ[d])) ++deg;
                }
                if (deg >= 3) placeLight = true;
                else if ((gx + gz) % 2 == 0) placeLight = true;
            }

            if (!placeLight) continue;

            glm::vec3 center = cellCenter(gx, gz);
            SceneLight L;
            L.pos = glm::vec3(center.x, center.y + CEIL_HEIGHT - 0.06f, center.z);
            L.color = zoneLightColor(c.zone);
            L.dir = glm::vec3(0.0f, -1.0f, 0.0f);
            L.spotBias = 0.45f;
            L.isCeilingPanel = true;
            L.cellX = gx;
            L.cellZ = gz;
            L.phase = std::uniform_real_distribution<float>(0.0f, 6.28318f)(rng);

            // Orient panel along corridor axis
            bool openNS = canStepBetween(gx, gz, gx, gz - 1) || canStepBetween(gx, gz, gx, gz + 1);
            bool openEW = canStepBetween(gx, gz, gx + 1, gz) || canStepBetween(gx, gz, gx - 1, gz);
            L.panelYaw = (openEW && !openNS) ? 1.57079632f : 0.0f;
            L.slopePitch = 0.0f;
            if (c.isRamp()) {
                float slopeAngle = std::atan2(RAMP_CELL_RISE, CELL_SIZE);
                if (c.kind == CellKind::RampN) { L.panelYaw = 0.0f;        L.slopePitch =  slopeAngle; }
                if (c.kind == CellKind::RampS) { L.panelYaw = 0.0f;        L.slopePitch = -slopeAngle; }
                if (c.kind == CellKind::RampE) { L.panelYaw = 1.57079632f; L.slopePitch = -slopeAngle; }
                if (c.kind == CellKind::RampW) { L.panelYaw = 1.57079632f; L.slopePitch =  slopeAngle; }
            }

            // Decide light mode (steady / subtle flicker / dead)
            if (c.isLobby && gx == cx0 && gz == cz0) {
                L.mode = LightMode::Steady;
                L.baseIntensity = 1.35f;
            } else if (c.zone == ZoneType::DimAnomaly) {
                int roll = rng() % 10;
                if (roll < 4) {
                    L.mode = LightMode::Dead;
                    L.baseIntensity = 0.0f;
                } else {
                    L.mode = LightMode::SubtleFlicker;
                    L.baseIntensity = 0.72f;
                }
            } else if (c.zone == ZoneType::DampSunken) {
                int roll = rng() % 10;
                if (roll < 2) {
                    L.mode = LightMode::Dead;
                    L.baseIntensity = 0.0f;
                } else if (roll < 5) {
                    L.mode = LightMode::SubtleFlicker;
                    L.baseIntensity = 0.85f;
                } else {
                    L.mode = LightMode::Steady;
                    L.baseIntensity = 0.92f;
                }
            } else {
                int roll = rng() % 100;
                if (roll < 10 && !c.isRamp()) {
                    L.mode = LightMode::Dead;
                    L.baseIntensity = 0.0f;
                } else if (roll < 26) {
                    L.mode = LightMode::SubtleFlicker;
                    L.baseIntensity = 1.05f;
                } else {
                    L.mode = LightMode::Steady;
                    L.baseIntensity = (c.zone == ZoneType::ColdUpper) ? 1.15f : 1.12f;
                }
            }

            lights.push_back(L);
            if (L.mode == LightMode::Dead) ++stats.deadLights;
            else ++stats.activeLights;
        }
    }

    // 3. Collect dead-ends for uncanny mild-horror focal props (Exit door, Ajar void door, Sealed doors, Chair)
    struct DeadEnd {
        int gx, gz;
        int openDir;   // direction leading back into corridor
        int wallDir;   // opposite direction (the dead-end wall facing player)
        ZoneType zone;
    };
    std::vector<DeadEnd> deadEnds;
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind != CellKind::Flat || c.isLobby) continue;
            int openCount = 0;
            int openDir = -1;
            for (int d = 0; d < 4; ++d) {
                if (canStepBetween(gx, gz, gx + DX[d], gz + DZ[d])) {
                    ++openCount;
                    openDir = d;
                }
            }
            if (openCount == 1) {
                deadEnds.push_back({gx, gz, openDir, OPP[openDir], c.zone});
            }
        }
    }
    std::shuffle(deadEnds.begin(), deadEnds.end(), rng);

    // Prioritize DimAnomaly dead-end first for the iconic "EXIT to nowhere" sealed door!
    std::stable_partition(deadEnds.begin(), deadEnds.end(), [](const DeadEnd& d) {
        return d.zone == ZoneType::DimAnomaly;
    });

    for (size_t i = 0; i < deadEnds.size(); ++i) {
        const auto& de = deadEnds[i];
        glm::vec3 center = cellCenter(de.gx, de.gz);
        float halfCell = CELL_SIZE * 0.5f - 0.04f;
        glm::vec3 wallPos = center + glm::vec3(DX[de.wallDir] * halfCell, 0.0f, DZ[de.wallDir] * halfCell);
        // Prop faces back into the corridor (along openDir)
        float faceYaw = dirToPropYawRad(de.openDir);

        if (i == 0) {
            // Uncanny Sealed Door + Glowing Green EXIT sign above it (false hope motif!)
            props.push_back({PropKind::ClosedDoor, wallPos, faceYaw, glm::vec3(1.0f), false, de.zone});
            glm::vec3 signPos = wallPos + glm::vec3(0.0f, 2.48f, 0.0f) + glm::vec3(DX[de.openDir] * 0.08f, 0.0f, DZ[de.openDir] * 0.08f);
            props.push_back({PropKind::ExitSign, signPos, faceYaw, glm::vec3(1.0f), false, de.zone});
            inspectables.push_back({
                wallPos + glm::vec3(DX[de.openDir] * 0.6f, 1.2f, DZ[de.openDir] * 0.6f),
                "[E] INSPECT SEALED EXIT DOOR",
                "HANDLE IS ICE COLD. SOLID CONCRETE BEHIND THE FRAME."
            });

            SceneLight exitL;
            exitL.pos = signPos + glm::vec3(DX[de.openDir] * 0.22f, -0.05f, DZ[de.openDir] * 0.22f);
            exitL.color = glm::vec3(0.18f, 1.00f, 0.42f);
            exitL.baseIntensity = 0.85f;
            exitL.dir = glm::vec3(static_cast<float>(DX[de.openDir]), -0.35f, static_cast<float>(DZ[de.openDir]));
            exitL.spotBias = 0.25f;
            exitL.mode = LightMode::ExitGreen;
            exitL.isCeilingPanel = false;
            exitL.cellX = de.gx;
            exitL.cellZ = de.gz;
            lights.push_back(exitL);
            ++stats.activeLights;
        } else if (i == 1) {
            // Slightly ajar impossible door revealing a sliver of eerie cold light into dark void
            props.push_back({PropKind::AjarDoor, wallPos, faceYaw, glm::vec3(1.0f), false, de.zone});
            inspectables.push_back({
                wallPos + glm::vec3(DX[de.openDir] * 0.6f, 1.2f, DZ[de.openDir] * 0.6f),
                "[E] PEER THROUGH DOOR GAP",
                "FAINT COLD AIR DRIFTS OUT. ONLY EMPTY DARKNESS BEYOND."
            });

            SceneLight slitL;
            slitL.pos = wallPos + glm::vec3(DX[de.openDir] * 0.20f, 1.15f, DZ[de.openDir] * 0.20f);
            slitL.color = glm::vec3(0.55f, 0.82f, 1.00f);
            slitL.baseIntensity = 0.65f;
            slitL.dir = glm::vec3(static_cast<float>(DX[de.openDir]), 0.0f, static_cast<float>(DZ[de.openDir]));
            slitL.spotBias = 0.20f;
            slitL.mode = LightMode::AjarSlit;
            slitL.isCeilingPanel = false;
            slitL.cellX = de.gx;
            slitL.cellZ = de.gz;
            lights.push_back(slitL);
            ++stats.activeLights;
        } else if (i == 2) {
            // Lonely folding chair placed in an empty dead end facing the blank wall!
            glm::vec3 chairPos = center + glm::vec3(DX[de.wallDir] * 0.45f, 0.0f, DZ[de.wallDir] * 0.45f);
            float towardWallYaw = dirToPropYawRad(de.wallDir) + 0.18f; // slightly crooked for uncanny feel
            props.push_back({PropKind::Chair, chairPos, towardWallYaw, glm::vec3(1.0f), true, de.zone});
            colliders.push_back({chairPos.x - 0.30f, chairPos.z - 0.30f, chairPos.x + 0.30f, chairPos.z + 0.30f});
            inspectables.push_back({
                chairPos + glm::vec3(0.0f, 0.9f, 0.0f),
                "[E] INSPECT FOLDING CHAIR",
                "PLACED FACING A BLANK WALL. NO FOOTPRINTS ON CARPET."
            });
        } else if (i < 5) {
            props.push_back({PropKind::ClosedDoor, wallPos, faceYaw, glm::vec3(1.0f), false, de.zone});
        }
    }

    // 4. Overhead utility pipes, wall breaker boxes, ceiling vents, and puddles
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind != CellKind::Flat || c.isLobby) continue;
            glm::vec3 center = cellCenter(gx, gz);

            if (c.hasPuddle) {
                props.push_back({PropKind::Puddle, center + glm::vec3(0.0f, 0.008f, 0.0f),
                                 std::uniform_real_distribution<float>(0.0f, 3.14f)(rng),
                                 glm::vec3(std::uniform_real_distribution<float>(1.2f, 2.0f)(rng), 1.0f,
                                           std::uniform_real_distribution<float>(1.0f, 1.8f)(rng)),
                                 false, c.zone});
            }

            // Overhead utility pipes along upper/sunken corridors
            if ((c.zone == ZoneType::DampSunken || c.zone == ZoneType::ColdUpper) && (rng() % 3 == 0)) {
                bool ns = canStepBetween(gx, gz, gx, gz - 1) && canStepBetween(gx, gz, gx, gz + 1);
                bool ew = canStepBetween(gx, gz, gx + 1, gz) && canStepBetween(gx, gz, gx - 1, gz);
                if (ns || ew) {
                    float pipeYaw = ew ? 1.57079632f : 0.0f;
                    props.push_back({PropKind::PipeRun, center + glm::vec3(0.0f, CEIL_HEIGHT - 0.14f, 0.0f),
                                     pipeYaw, glm::vec3(1.0f), false, c.zone});
                }
            }

            // Wall breaker box or vent grille
            if (rng() % 9 == 0) {
                for (int d = 0; d < 4; ++d) {
                    if (!canStepBetween(gx, gz, gx + DX[d], gz + DZ[d])) {
                        float halfCell = CELL_SIZE * 0.5f - 0.03f;
                        glm::vec3 wp = center + glm::vec3(DX[d] * halfCell, 1.45f, DZ[d] * halfCell);
                        props.push_back({PropKind::BreakerBox, wp, dirToPropYawRad(OPP[d]), glm::vec3(1.0f), false, c.zone});
                        break;
                    }
                }
            } else if (rng() % 10 == 0 && !c.missingTile) {
                props.push_back({PropKind::VentGrille, center + glm::vec3(0.65f, CEIL_HEIGHT - 0.02f, 0.55f),
                                 0.0f, glm::vec3(1.0f), false, c.zone});
            }
        }
    }

    // 5. Place 3 subtle procedural charcoal tally-mark & shaky arrow wall markings at corners/junctions
    int tallyPlaced = 0;
    for (int gz = 2; gz < GRID_H - 2 && tallyPlaced < 3; ++gz) {
        for (int gx = 2; gx < GRID_W - 2 && tallyPlaced < 3; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind != CellKind::Flat || c.isLobby) continue;
            // Pick a cell with a clean wall opposite an open corridor so camera can see it clearly
            for (int d = 0; d < 4; ++d) {
                bool wallHere = !canStepBetween(gx, gz, gx + DX[d], gz + DZ[d]);
                bool openBack = canStepBetween(gx, gz, gx + DX[OPP[d]], gz + DZ[OPP[d]]);
                if (wallHere && openBack) {
                    // Check no door/breaker already on this wall
                    glm::vec3 center = cellCenter(gx, gz);
                    float halfCell = CELL_SIZE * 0.5f - 0.015f;
                    glm::vec3 wp = center + glm::vec3(DX[d] * halfCell, 1.52f, DZ[d] * halfCell);
                    bool occupied = false;
                    for (const auto& ep : props) {
                        if (glm::length(glm::vec2(ep.pos.x - wp.x, ep.pos.z - wp.z)) < 1.2f) {
                            occupied = true;
                            break;
                        }
                    }
                    if (!occupied && ((gx * 7 + gz * 13 + tallyPlaced) % 5 == 0)) {
                        float yaw = dirToPropYawRad(OPP[d]);
                        props.push_back({PropKind::TallyDecal, wp, yaw, glm::vec3(1.05f, 1.05f, 1.0f), false, c.zone});
                        inspectables.push_back({
                            wp + glm::vec3(DX[OPP[d]] * 0.6f, 0.0f, DZ[OPP[d]] * 0.6f),
                            "[E] INSPECT CHARCOAL WALL MARKS",
                            "THIRTEEN TALLY MARKS AND A SHAKY ARROW. SOMEONE COUNTED LOOPS."
                        });
                        ++tallyPlaced;
                        break;
                    }
                }
            }
        }
    }
}

glm::vec3 LevelData::resolveMovement(glm::vec3 currentPos, glm::vec2 desiredDeltaXZ, float radius) const {
    // Substep if movement delta is large so tunneling is impossible
    float dist = glm::length(desiredDeltaXZ);
    int steps = std::max(1, static_cast<int>(std::ceil(dist / 0.15f)));
    glm::vec2 stepDelta = desiredDeltaXZ / static_cast<float>(steps);

    glm::vec2 pos(currentPos.x, currentPos.z);

    for (int s = 0; s < steps; ++s) {
        pos += stepDelta;
        // Iterative circle-vs-AABB resolution
        for (int iter = 0; iter < 3; ++iter) {
            for (const auto& box : colliders) {
                float closestX = std::clamp(pos.x, box.minX, box.maxX);
                float closestZ = std::clamp(pos.y, box.minZ, box.maxZ);
                float dx = pos.x - closestX;
                float dz = pos.y - closestZ;
                float distSq = dx * dx + dz * dz;
                if (distSq < radius * radius) {
                    if (distSq > 1e-8f) {
                        float d = std::sqrt(distSq);
                        float push = radius - d;
                        pos.x += (dx / d) * push;
                        pos.y += (dz / d) * push;
                    } else {
                        // Fallback if center ever got inside box: push out along nearest edge
                        float left = std::fabs(pos.x - box.minX);
                        float right = std::fabs(box.maxX - pos.x);
                        float top = std::fabs(pos.y - box.minZ);
                        float bottom = std::fabs(box.maxZ - pos.y);
                        float m = std::min({left, right, top, bottom});
                        if (m == left) pos.x = box.minX - radius;
                        else if (m == right) pos.x = box.maxX + radius;
                        else if (m == top) pos.y = box.minZ - radius;
                        else pos.y = box.maxZ + radius;
                    }
                }
            }
        }
    }

    // Final safety check: ensure resulting cell is walkable; otherwise keep original XZ
    int gx = static_cast<int>(std::floor(pos.x / CELL_SIZE));
    int gz = static_cast<int>(std::floor(pos.y / CELL_SIZE));
    if (!isWalkable(gx, gz)) {
        pos = glm::vec2(currentPos.x, currentPos.z);
    }

    float floorY = getFloorHeightAt(pos.x, pos.y);
    float ceilY = getCeilHeightAt(pos.x, pos.y);
    float targetY = std::clamp(floorY + EYE_HEIGHT, floorY + 1.2f, ceilY - 0.35f);
    return glm::vec3(pos.x, targetY, pos.y);
}

void LevelData::buildTourViewpoints() {
    tourViewpoints.clear();

    auto makeView = [&](const std::string& name, const std::string& file,
                        glm::vec3 pos, glm::vec3 lookTarget, const std::string& desc) {
        glm::vec3 d = glm::normalize(lookTarget - pos);
        float yaw = glm::degrees(std::atan2(d.z, d.x));
        float pitch = glm::degrees(std::asin(std::clamp(d.y, -0.95f, 0.95f)));
        tourViewpoints.push_back({name, file, pos, yaw, pitch, desc});
    };

    // 1. Starting Lobby & Main Corridor
    int cx0 = GRID_W / 2, cz0 = GRID_H / 2;
    glm::vec3 lobbyViewPos = cellCenter(cx0, cz0) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
    glm::vec3 lobbyLook = lobbyViewPos + glm::vec3(std::cos(glm::radians(spawnYaw)), -0.04f, std::sin(glm::radians(spawnYaw))) * 6.0f;
    // Step slightly back in lobby to frame pillars + corridor opening
    glm::vec3 backDir = -glm::normalize(glm::vec3(lobbyLook.x - lobbyViewPos.x, 0.0f, lobbyLook.z - lobbyViewPos.z));
    glm::vec3 v1Pos = resolveMovement(lobbyViewPos, glm::vec2(backDir.x, backDir.z) * 2.2f, PLAYER_RADIUS);
    makeView("01_Lobby_Main", "01_lobby_main_corridor.png", v1Pos, lobbyLook,
             "Starting Lobby with pillars and warm-yellow Backrooms main corridor");

    // 2. Long Yellow Corridor & Branching T-Junction
    bool foundBranch = false;
    for (int gz = 1; gz < GRID_H - 1 && !foundBranch; ++gz) {
        for (int gx = 1; gx < GRID_W - 1 && !foundBranch; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind != CellKind::Flat || c.isLobby || c.zone != ZoneType::ClassicYellow) continue;
            int deg = 0;
            for (int d = 0; d < 4; ++d) if (canStepBetween(gx, gz, gx + DX[d], gz + DZ[d])) ++deg;
            if (deg >= 3) {
                // Step 2 cells back along one branch looking toward the junction
                for (int d = 0; d < 4; ++d) {
                    int bx = gx + DX[d], bz = gz + DZ[d];
                    int bx2 = gx + DX[d] * 2, bz2 = gz + DZ[d] * 2;
                    if (canStepBetween(gx, gz, bx, bz) && canStepBetween(bx, bz, bx2, bz2)) {
                        glm::vec3 p = cellCenter(bx2, bz2) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
                        glm::vec3 t = cellCenter(gx, gz) + glm::vec3(0.0f, EYE_HEIGHT - 0.12f, 0.0f);
                        makeView("02_Corridor_Branch", "02_corridor_branch_junction.png", p, t,
                                 "Classic yellow corridor leading into a branching T-junction with fog depth");
                        foundBranch = true;
                        break;
                    }
                }
            }
        }
    }

    // 3. Downward Ramp (Looking Down into the Damp Sunken Zone)
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (!c.isRamp() || c.level >= 0) continue;
            // Find the top ramp cell (whose high edge == 0.0)
            if (std::fabs(c.baseY + c.riseY) < 0.05f) {
                int downDir = -1;
                if (c.kind == CellKind::RampN) downDir = 1;
                if (c.kind == CellKind::RampS) downDir = 0;
                if (c.kind == CellKind::RampE) downDir = 3;
                if (c.kind == CellKind::RampW) downDir = 2;
                int flatX = gx - DX[downDir], flatZ = gz - DZ[downDir];
                if (isWalkable(flatX, flatZ)) {
                    glm::vec3 p = cellCenter(flatX, flatZ) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
                    glm::vec3 t = cellCenter(gx + DX[downDir], gz + DZ[downDir]) + glm::vec3(0.0f, EYE_HEIGHT - 0.65f, 0.0f);
                    makeView("03_Downward_Ramp", "03_downward_ramp_descent.png", p, t,
                             "Looking down the sloped ramp descending into the misty sunken level");
                    goto doneDownRamp;
                }
            }
        }
    }
doneDownRamp:

    // 4. Damp Sunken Zone (Level -1 with reflective puddles, pipes, dimmer greenish-amber lighting)
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind == CellKind::Flat && c.level < 0) {
                // Find longest sightline in sunken zone
                int bestDir = -1, bestLen = 0;
                for (int d = 0; d < 4; ++d) {
                    int len = 0;
                    int tx = gx, tz = gz;
                    while (canStepBetween(tx, tz, tx + DX[d], tz + DZ[d]) && !at(tx + DX[d], tz + DZ[d]).isRamp()) {
                        tx += DX[d]; tz += DZ[d]; ++len;
                    }
                    if (len > bestLen) { bestLen = len; bestDir = d; }
                }
                if (bestLen >= 2) {
                    glm::vec3 p = cellCenter(gx, gz) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
                    glm::vec3 t = cellCenter(gx + DX[bestDir] * bestLen, gz + DZ[bestDir] * bestLen) + glm::vec3(0.0f, EYE_HEIGHT - 0.35f, 0.0f);
                    makeView("04_Sunken_Damp_Zone", "04_sunken_damp_zone.png", p, t,
                             "Sub-level -1 damp corridor with reflective water puddles and failing greenish-amber lights");
                    goto doneSunken;
                }
            }
        }
    }
doneSunken:

    // 5. Upward Ramp (Looking Up toward the Cold Upper Wing)
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (!c.isRamp() || c.level <= 0) continue;
            if (std::fabs(c.baseY) < 0.05f) {
                int upDir = -1;
                if (c.kind == CellKind::RampN) upDir = 0;
                if (c.kind == CellKind::RampS) upDir = 1;
                if (c.kind == CellKind::RampE) upDir = 2;
                if (c.kind == CellKind::RampW) upDir = 3;
                int flatX = gx - DX[upDir], flatZ = gz - DZ[upDir];
                if (isWalkable(flatX, flatZ)) {
                    glm::vec3 p = cellCenter(flatX, flatZ) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
                    glm::vec3 t = cellCenter(gx + DX[upDir], gz + DZ[upDir]) + glm::vec3(0.0f, EYE_HEIGHT + 0.55f, 0.0f);
                    makeView("05_Upward_Ramp", "05_upward_ramp_ascent.png", p, t,
                             "Looking up the sloped ramp ascending into the sterile cold-lit upper wing");
                    goto doneUpRamp;
                }
            }
        }
    }
doneUpRamp:

    // 6. Cold Upper Wing (+1 sterile cyan-white fluorescent corridors & overhead pipes)
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& c = at(gx, gz);
            if (c.kind == CellKind::Flat && c.level > 0) {
                int bestDir = -1, bestLen = 0;
                for (int d = 0; d < 4; ++d) {
                    int len = 0;
                    int tx = gx, tz = gz;
                    while (canStepBetween(tx, tz, tx + DX[d], tz + DZ[d]) && !at(tx + DX[d], tz + DZ[d]).isRamp()) {
                        tx += DX[d]; tz += DZ[d]; ++len;
                    }
                    if (len > bestLen) { bestLen = len; bestDir = d; }
                }
                if (bestLen >= 2) {
                    glm::vec3 p = cellCenter(gx, gz) + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
                    glm::vec3 t = cellCenter(gx + DX[bestDir] * bestLen, gz + DZ[bestDir] * bestLen) + glm::vec3(0.0f, EYE_HEIGHT - 0.10f, 0.0f);
                    makeView("06_Cold_Upper_Wing", "06_cold_upper_wing.png", p, t,
                             "Upper wing +1 with sterile cyan-white fluorescent lighting and ceiling utility pipes");
                    goto doneUpper;
                }
            }
        }
    }
doneUpper:

    // 7. Mild-Horror Focal Point: Glowing Green EXIT Sign over Sealed Door in Dim Corridor
    for (const auto& prop : props) {
        if (prop.kind == PropKind::ExitSign) {
            glm::vec3 forward(std::sin(prop.yaw), 0.0f, std::cos(prop.yaw));
            glm::vec3 desired = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 4.4f;
            glm::vec3 start = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 0.8f;
            glm::vec3 p = resolveMovement(start, glm::vec2(desired.x - start.x, desired.z - start.z), PLAYER_RADIUS);
            glm::vec3 t = prop.pos - glm::vec3(0.0f, 0.55f, 0.0f);
            makeView("07_Exit_Anomaly", "07_dim_exit_sign_door.png", p, t,
                     "Dim anomaly corridor terminating in a glowing green EXIT sign above a sealed door");
            break;
        }
    }

    // 8. Mild-Horror Focal Point: Slightly Ajar Impossible Door
    for (const auto& prop : props) {
        if (prop.kind == PropKind::AjarDoor) {
            glm::vec3 forward(std::sin(prop.yaw), 0.0f, std::cos(prop.yaw));
            glm::vec3 start = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 0.8f;
            glm::vec3 desired = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 3.8f;
            glm::vec3 p = resolveMovement(start, glm::vec2(desired.x - start.x, desired.z - start.z), PLAYER_RADIUS);
            glm::vec3 t = prop.pos + glm::vec3(0.0f, 1.30f, 0.0f);
            makeView("08_Ajar_Door_Void", "08_ajar_impossible_door.png", p, t,
                     "Slightly ajar door at a corridor dead-end leaking faint cold light from an empty void");
            break;
        }
    }

    // 9. Procedural Charcoal Tally Marks + Dropped Chemical Glowstick Showcase
    for (const auto& prop : props) {
        if (prop.kind == PropKind::TallyDecal) {
            glm::vec3 forward(std::sin(prop.yaw), 0.0f, std::cos(prop.yaw));
            glm::vec3 start = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 0.7f;
            glm::vec3 desired = glm::vec3(prop.pos.x, 0.0f, prop.pos.z) + forward * 3.1f;
            glm::vec3 p = resolveMovement(start, glm::vec2(desired.x - start.x, desired.z - start.z), PLAYER_RADIUS);
            glm::vec3 t = prop.pos - glm::vec3(0.0f, 0.62f, 0.0f);
            makeView("09_Tally_Glowstick", "09_tally_marks_glowstick.png", p, t,
                     "Procedural charcoal tally marks on wallpaper illuminated by a dropped chemical glowstick");
            break;
        }
    }

    // 10. Graphics Pipeline Showcase: Lighting-Only Clay + Normal Map Relief + Baked Corner AO
    makeView("10_Clay_Lighting_AO", "10_render_mode_clay_ao.png", v1Pos, lobbyLook,
             "Debug lighting-only clay mode highlighting multi-light attenuation, procedural normal maps, and corner AO");
}
