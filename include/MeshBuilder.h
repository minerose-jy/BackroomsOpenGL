#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include "LevelGenerator.h"

struct SceneVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float ao;
    float matId;   // 0=wallpaper, 1=carpet, 2=ceiling, 3=trim/metal, 4=doorWood, 5=puddle, 6=darkVoid
    float zoneId;  // 0=ClassicYellow, 1=DampSunken, 2=ColdUpper, 3=DimAnomaly
};

struct EmissiveVertex {
    glm::vec3 pos;
    glm::vec2 uv;
    glm::vec3 color;
    float lightIndex; // index into light table, or -1 for static emissive
    float kind;       // 0=fluorescent panel, 1=exit sign textured, 2=door light slit, 3=dead glass tube
};

class LevelMeshes {
public:
    GLuint sceneVAO = 0;
    GLuint sceneVBO = 0;
    GLsizei sceneVertexCount = 0;

    GLuint emissiveVAO = 0;
    GLuint emissiveVBO = 0;
    GLsizei emissiveVertexCount = 0;

    GLuint decalVAO = 0;
    GLuint decalVBO = 0;
    GLsizei decalVertexCount = 0;

    GLuint glowstickVAO = 0;
    GLuint glowstickVBO = 0;
    GLsizei glowstickVertexCount = 0;

    void buildFromLevel(const LevelData& level);
    void rebuildGlowsticks(const std::vector<Glowstick>& sticks);
    void drawScene() const;
    void drawDecals() const;
    void drawEmissive() const;
    void drawGlowsticks() const;
    void destroy();
};
