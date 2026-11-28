#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <string>

enum class CellKind {
    Solid = 0,
    Flat,
    RampN, // Rises toward -Z (North)
    RampS, // Rises toward +Z (South)
    RampE, // Rises toward +X (East)
    RampW  // Rises toward -X (West)
};

enum class ZoneType {
    ClassicYellow = 0,
    DampSunken = 1,
    ColdUpper = 2,
    DimAnomaly = 3
};

enum class LightMode {
    Steady = 0,
    SubtleFlicker = 1,
    Dead = 2,
    ExitGreen = 3,
    AjarSlit = 4
};

enum class PropKind {
    Pillar = 0,
    ClosedDoor,
    AjarDoor,
    ExitSign,
    Chair,
    BreakerBox,
    PipeRun,
    VentGrille,
    Puddle,
    TallyDecal
};

struct Inspectable {
    glm::vec3 pos{0.0f};
    std::string prompt;
    std::string logText;
};

struct Glowstick {
    glm::vec3 pos{0.0f};
    glm::vec3 color{1.0f, 0.48f, 0.14f};
    float yaw = 0.0f;
};

struct Cell {
    CellKind kind = CellKind::Solid;
    float baseY = 0.0f;
    float riseY = 0.0f;
    int level = 0; // -1 sunken, 0 ground, +1 upper
    ZoneType zone = ZoneType::ClassicYellow;
    bool isLobby = false;
    bool hasPuddle = false;
    bool missingTile = false;
    bool isRamp() const {
        return kind == CellKind::RampN || kind == CellKind::RampS ||
               kind == CellKind::RampE || kind == CellKind::RampW;
    }
    bool isWalkable() const {
        return kind != CellKind::Solid;
    }
};

struct SceneLight {
    glm::vec3 pos{0.0f};
    glm::vec3 color{1.0f, 0.94f, 0.72f};
    float baseIntensity = 1.0f;
    glm::vec3 dir{0.0f, -1.0f, 0.0f};
    float spotBias = 0.55f;
    LightMode mode = LightMode::Steady;
    float phase = 0.0f;
    bool isCeilingPanel = true;
    float panelYaw = 0.0f;
    float slopePitch = 0.0f;
    int cellX = 0;
    int cellZ = 0;
};

struct SceneProp {
    PropKind kind = PropKind::Pillar;
    glm::vec3 pos{0.0f};
    float yaw = 0.0f;
    glm::vec3 scale{1.0f};
    bool solid = true;
    ZoneType zone = ZoneType::ClassicYellow;
};

struct AABB2D {
    float minX = 0.0f;
    float minZ = 0.0f;
    float maxX = 0.0f;
    float maxZ = 0.0f;
};

struct Viewpoint {
    std::string name;
    std::string filename;
    glm::vec3 pos{0.0f};
    float yaw = -90.0f;
    float pitch = 0.0f;
    std::string description;
};

struct LevelStats {
    int corridorCount = 0;
    int cornerCount = 0;
    int branchCount = 0;
    int upRampCount = 0;
    int downRampCount = 0;
    int walkableCells = 0;
    int activeLights = 0;
    int deadLights = 0;
};

class LevelData {
public:
    static constexpr int GRID_W = 29;
    static constexpr int GRID_H = 29;
    static constexpr float CELL_SIZE = 3.2f;
    static constexpr float CEIL_HEIGHT = 3.0f;
    static constexpr float RAMP_CELL_RISE = 0.8f; // 2 ramp cells -> 1.6m level step (~14 deg slope)
    static constexpr float LEVEL_STEP = 1.6f;
    static constexpr float EYE_HEIGHT = 1.65f;
    static constexpr float PLAYER_RADIUS = 0.42f;

    unsigned int seed = 0;
    std::vector<Cell> grid;
    std::vector<SceneLight> lights;
    std::vector<SceneProp> props;
    std::vector<Inspectable> inspectables;
    std::vector<AABB2D> colliders;
    std::vector<Viewpoint> tourViewpoints;
    glm::vec3 spawnPos{0.0f};
    float spawnYaw = 0.0f;
    LevelStats stats{};

    LevelData();
    void generate(unsigned int seedOverride = 0);

    bool inBounds(int gx, int gz) const;
    const Cell& at(int gx, int gz) const;
    Cell& atMut(int gx, int gz);
    bool isWalkable(int gx, int gz) const;

    // dir: 0=North(-Z), 1=South(+Z), 2=East(+X), 3=West(-X)
    float edgeHeight(int gx, int gz, int dir) const;
    bool canStepBetween(int gx1, int gz1, int gx2, int gz2) const;

    float getFloorHeightAt(float x, float z) const;
    float getCeilHeightAt(float x, float z) const;
    ZoneType getZoneAt(float x, float z) const;
    glm::vec3 cellCenter(int gx, int gz) const;

    glm::vec3 resolveMovement(glm::vec3 currentPos, glm::vec2 desiredDeltaXZ, float radius) const;
    const char* zoneName(ZoneType z) const;

private:
    bool tryGenerateWithSeed(unsigned int s);
    bool validateConnectivityAndMetrics();
    void buildColliders();
    void populateLightsAndProps(unsigned int s);
    void buildTourViewpoints();
};
