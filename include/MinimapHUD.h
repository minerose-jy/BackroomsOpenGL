#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include "LevelGenerator.h"
#include "Shader.h"

struct MinimapVertex {
    glm::vec2 pos;
    glm::vec4 color;
};

class MinimapHUD {
public:
    void init();
    void rebuildMapGeometry(const LevelData& level);
    void renderMinimap(const Shader& minimapShader,
                       int fbWidth, int fbHeight,
                       const LevelData& level,
                       const glm::vec3& playerPos,
                       float playerYawDeg,
                       bool fogOfWar,
                       const std::vector<uint8_t>& explored,
                       const std::vector<glm::vec2>& trail,
                       const std::vector<Glowstick>& glowsticks);
    void renderHUD(const Shader& hudShader,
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
                   bool showHelp);
    void destroy();

private:
    GLuint mapVAO = 0;
    GLuint mapVBO = 0;
    GLsizei mapVertexCount = 0;

    GLuint dynVAO = 0;
    GLuint dynVBO = 0;

    GLuint hudVAO = 0;
    GLuint hudVBO = 0;

    float minWorldX = 0.0f;
    float maxWorldX = 1.0f;
    float minWorldZ = 0.0f;
    float maxWorldZ = 1.0f;

    void appendQuad(std::vector<MinimapVertex>& out, float x0, float y0, float x1, float y1, const glm::vec4& c);
    void appendText(std::vector<MinimapVertex>& out, float x, float y, float pixelSize, const std::string& text, const glm::vec4& color);
};
