#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "Camera.h"
#include "LevelGenerator.h"
#include "MeshBuilder.h"
#include "MinimapHUD.h"
#include "ProceduralTextures.h"
#include "Shader.h"

namespace fs = std::filesystem;

namespace {
int gWidth = 1280;
int gHeight = 720;
bool gFirstMouse = true;
float gLastX = 640.0f;
float gLastY = 360.0f;
bool gMouseCaptured = true;
bool gFlashlightOn = false;
bool gEnableVhs = true;
bool gEnableBloom = true;
bool gShowHelp = true;
bool gFogOfWar = false;
int gRenderMode = 0; // 0=Final, 1=Clay+AO, 2=Wireframe, 3=Normals

bool gRequestRegen = false;
bool gRequestScreenshot = false;
bool gRequestDropStick = false;
bool gRequestInspect = false;
int gScreenshotCounter = 1;

std::string gFieldLog;
float gFieldLogTimer = 0.0f;

Camera gCamera(glm::vec3(0.0f, 1.65f, 0.0f));

struct OffscreenFBO {
    GLuint fbo = 0;
    GLuint colorTex = 0;
    GLuint depthRbo = 0;
    int width = 0;
    int height = 0;

    void create(int w, int h, bool withDepth = true) {
        destroy();
        width = std::max(w, 1);
        height = std::max(h, 1);

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &colorTex);
        glBindTexture(GL_TEXTURE_2D, colorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);

        if (withDepth) {
            glGenRenderbuffers(1, &depthRbo);
            glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRbo);
        }

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindTexture(GL_TEXTURE_2D, colorTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void destroy() {
        if (depthRbo) glDeleteRenderbuffers(1, &depthRbo);
        if (colorTex) glDeleteTextures(1, &colorTex);
        if (fbo) glDeleteFramebuffers(1, &fbo);
        fbo = colorTex = depthRbo = 0;
    }
};

OffscreenFBO gOffscreen;
OffscreenFBO gBloomPing[2];

void postLog(const std::string& msg, float duration = 4.2f) {
    gFieldLog = msg;
    gFieldLogTimer = duration;
}

const char* currentModeLabel() {
    if (gRenderMode == 1) return "CLAY+AO";
    if (gRenderMode == 2) return "WIREFRAME";
    if (gRenderMode == 3) return "NORMALS";
    return gEnableBloom ? "FINAL+BLOOM" : "FINAL";
}

void framebufferSizeCallback(GLFWwindow* /*window*/, int width, int height) {
    if (width <= 0 || height <= 0) return;
    gWidth = width;
    gHeight = height;
    glViewport(0, 0, width, height);
    gOffscreen.create(width, height, true);
    gBloomPing[0].create(std::max(width / 2, 1), std::max(height / 2, 1), false);
    gBloomPing[1].create(std::max(width / 2, 1), std::max(height / 2, 1), false);
}

void mouseCallback(GLFWwindow* /*window*/, double xposIn, double yposIn) {
    if (!gMouseCaptured) return;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);
    if (gFirstMouse) {
        gLastX = xpos;
        gLastY = ypos;
        gFirstMouse = false;
    }
    float xoffset = xpos - gLastX;
    float yoffset = gLastY - ypos;
    gLastX = xpos;
    gLastY = ypos;
    gCamera.ProcessMouseMovement(xoffset, yoffset);
}

void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, true);
    } else if (key == GLFW_KEY_F) {
        gFlashlightOn = !gFlashlightOn;
        postLog(gFlashlightOn ? "FLASHLIGHT ON" : "FLASHLIGHT OFF", 2.0f);
    } else if (key == GLFW_KEY_V) {
        gEnableVhs = !gEnableVhs;
        postLog(gEnableVhs ? "CAMCORDER FILTER ON" : "CAMCORDER FILTER OFF", 2.0f);
    } else if (key == GLFW_KEY_B) {
        gEnableBloom = !gEnableBloom;
        postLog(gEnableBloom ? "HDR BLOOM ENABLED" : "HDR BLOOM DISABLED", 2.0f);
    } else if (key == GLFW_KEY_M) {
        gFogOfWar = !gFogOfWar;
        postLog(gFogOfWar ? "MINIMAP: EXPLORATION FOG-OF-WAR" : "MINIMAP: FULL OVERVIEW", 2.4f);
    } else if (key == GLFW_KEY_1) {
        gRenderMode = 0;
        postLog("RENDER MODE: FINAL PBR-STYLE + BLOOM", 2.2f);
    } else if (key == GLFW_KEY_2) {
        gRenderMode = 1;
        postLog("RENDER MODE: CLAY LIGHTING + NORMAL RELIEF + AO", 2.5f);
    } else if (key == GLFW_KEY_3) {
        gRenderMode = 2;
        postLog("RENDER MODE: PROCEDURAL WIREFRAME TOPOLOGY", 2.5f);
    } else if (key == GLFW_KEY_4) {
        gRenderMode = 3;
        postLog("RENDER MODE: PERTURBED WORLD NORMALS", 2.5f);
    } else if (key == GLFW_KEY_G) {
        gRequestDropStick = true;
    } else if (key == GLFW_KEY_E) {
        gRequestInspect = true;
    } else if (key == GLFW_KEY_H) {
        gShowHelp = !gShowHelp;
    } else if (key == GLFW_KEY_R) {
        gRequestRegen = true;
    } else if (key == GLFW_KEY_P) {
        gRequestScreenshot = true;
    } else if (key == GLFW_KEY_TAB) {
        gMouseCaptured = !gMouseCaptured;
        glfwSetInputMode(window, GLFW_CURSOR, gMouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        gFirstMouse = true;
    }
}

std::string findShaderDir(const char* argv0) {
    std::vector<fs::path> candidates;
    candidates.push_back(fs::current_path() / "shaders");
    if (argv0) {
        fs::path exeDir = fs::absolute(argv0).parent_path();
        candidates.push_back(exeDir / "shaders");
        candidates.push_back(exeDir.parent_path() / "shaders");
        candidates.push_back(exeDir.parent_path().parent_path() / "shaders");
    }
    for (const auto& p : candidates) {
        if (fs::exists(p / "scene.vert") && fs::exists(p / "scene.frag")) {
            return p.string();
        }
    }
    return "shaders";
}

bool saveFramebufferBMP(const std::string& filepath, int width, int height) {
    std::vector<uint8_t> rgb(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    int rowStride = (width * 3 + 3) & ~3;
    uint32_t dataSize = static_cast<uint32_t>(rowStride * height);
    uint32_t fileSize = 54 + dataSize;

    uint8_t header[54] = {0};
    header[0] = 'B'; header[1] = 'M';
    header[2] = fileSize & 0xFF; header[3] = (fileSize >> 8) & 0xFF;
    header[4] = (fileSize >> 16) & 0xFF; header[5] = (fileSize >> 24) & 0xFF;
    header[10] = 54;
    header[14] = 40;
    header[18] = width & 0xFF; header[19] = (width >> 8) & 0xFF;
    header[20] = (width >> 16) & 0xFF; header[21] = (width >> 24) & 0xFF;
    header[22] = height & 0xFF; header[23] = (height >> 8) & 0xFF;
    header[24] = (height >> 16) & 0xFF; header[25] = (height >> 24) & 0xFF;
    header[26] = 1;
    header[28] = 24;
    header[34] = dataSize & 0xFF; header[35] = (dataSize >> 8) & 0xFF;
    header[36] = (dataSize >> 16) & 0xFF; header[37] = (dataSize >> 24) & 0xFF;

    fs::create_directories(fs::path(filepath).parent_path());
    std::ofstream ofs(filepath, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(header), 54);

    std::vector<uint8_t> row(rowStride, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            size_t src = (static_cast<size_t>(y) * width + x) * 3;
            row[x * 3 + 0] = rgb[src + 2];
            row[x * 3 + 1] = rgb[src + 1];
            row[x * 3 + 2] = rgb[src + 0];
        }
        ofs.write(reinterpret_cast<const char*>(row.data()), rowStride);
    }
    return true;
}

float computeLightLiveFactor(const SceneLight& L, float timeSec) {
    if (L.mode == LightMode::Dead) return 0.0f;
    if (L.mode == LightMode::Steady || L.mode == LightMode::ExitGreen || L.mode == LightMode::AjarSlit) {
        return 0.97f + 0.03f * std::sin(timeSec * 1.4f + L.phase);
    }
    // Gentle non-jarring ballast hum & slow mild dip (ZERO full-screen flash)
    float slow = 0.84f + 0.14f * std::sin(timeSec * 2.3f + L.phase);
    float hum  = 0.05f * std::sin(timeSec * 13.7f + L.phase * 2.1f);
    float dipWave = std::sin(timeSec * 0.75f + L.phase * 1.7f);
    float dip = (dipWave > 0.82f) ? -0.22f * ((dipWave - 0.82f) / 0.18f) : 0.0f;
    return std::clamp(slow + hum + dip, 0.54f, 1.04f);
}

void setCameraFromView(const glm::vec3& pos, float yawDeg, float pitchDeg) {
    gCamera.Position = pos;
    gCamera.Yaw = yawDeg;
    gCamera.Pitch = pitchDeg;
    gCamera.ProcessMouseMovement(0.0f, 0.0f, true);
}
} // namespace

int main(int argc, char** argv) {
    bool captureTour = false;
    unsigned int cliSeed = 0;
    std::string outDir = "screenshots";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--capture-tour") {
            captureTour = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            cliSeed = static_cast<unsigned int>(std::stoul(argv[++i]));
        } else if (arg == "--out-dir" && i + 1 < argc) {
            outDir = argv[++i];
        }
    }

    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Backrooms Level 0 - OpenGL", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(captureTour ? 0 : 1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwGetFramebufferSize(window, &gWidth, &gHeight);
    glViewport(0, 0, gWidth, gHeight);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetKeyCallback(window, keyCallback);

    if (!captureTour) {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);

    // Load ALL 14 independent external .vert / .frag shaders from disk at runtime
    std::string sDir = findShaderDir(argc > 0 ? argv[0] : nullptr);
    Shader sceneShader((sDir + "/scene.vert").c_str(), (sDir + "/scene.frag").c_str());
    Shader emissiveShader((sDir + "/emissive.vert").c_str(), (sDir + "/emissive.frag").c_str());
    Shader particleShader((sDir + "/particles.vert").c_str(), (sDir + "/particles.frag").c_str());
    Shader bloomExtractShader((sDir + "/postprocess.vert").c_str(), (sDir + "/bloom_extract.frag").c_str());
    Shader bloomBlurShader((sDir + "/postprocess.vert").c_str(), (sDir + "/bloom_blur.frag").c_str());
    Shader postShader((sDir + "/postprocess.vert").c_str(), (sDir + "/postprocess.frag").c_str());
    Shader minimapShader((sDir + "/minimap.vert").c_str(), (sDir + "/minimap.frag").c_str());
    Shader hudShader((sDir + "/hud.vert").c_str(), (sDir + "/hud.frag").c_str());

    // Fullscreen quad for Bloom & Post-processing
    const float quadVerts[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    GLuint quadVAO = 0, quadVBO = 0;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    // Procedural 3D airborne dust motes (850 particles)
    const int NUM_DUST = 850;
    std::vector<float> dustData(NUM_DUST * 4);
    {
        std::mt19937 dustRng(20261128u);
        std::uniform_real_distribution<float> u01(0.0f, 1.0f);
        for (int i = 0; i < NUM_DUST; ++i) {
            dustData[i * 4 + 0] = u01(dustRng);
            dustData[i * 4 + 1] = u01(dustRng);
            dustData[i * 4 + 2] = u01(dustRng);
            dustData[i * 4 + 3] = u01(dustRng);
        }
    }
    GLuint dustVAO = 0, dustVBO = 0;
    glGenVertexArrays(1, &dustVAO);
    glGenBuffers(1, &dustVBO);
    glBindVertexArray(dustVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dustVBO);
    glBufferData(GL_ARRAY_BUFFER, dustData.size() * sizeof(float), dustData.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(3 * sizeof(float)));
    glBindVertexArray(0);

    // Offscreen HDR + half-res Bloom ping-pong FBOs
    gOffscreen.create(gWidth, gHeight, true);
    gBloomPing[0].create(std::max(gWidth / 2, 1), std::max(gHeight / 2, 1), false);
    gBloomPing[1].create(std::max(gWidth / 2, 1), std::max(gHeight / 2, 1), false);

    // Runtime procedural albedo + tangent-space normal + decal textures
    ProceduralTextures textures;
    textures.generateAll();

    // Level, meshes, minimap, exploration state & glowsticks
    LevelData level;
    LevelMeshes meshes;
    MinimapHUD hud;
    hud.init();

    std::vector<uint8_t> explored(LevelData::GRID_W * LevelData::GRID_H, 0);
    std::vector<glm::vec2> breadcrumbTrail;
    std::vector<Glowstick> glowsticks;
    const int MAX_GLOWSTICKS = 6;

    auto markExploredAround = [&](const glm::vec3& pos) {
        int cgx = static_cast<int>(std::floor(pos.x / LevelData::CELL_SIZE));
        int cgz = static_cast<int>(std::floor(pos.z / LevelData::CELL_SIZE));
        for (int dz = -2; dz <= 2; ++dz) {
            for (int dx = -2; dx <= 2; ++dx) {
                int gx = cgx + dx, gz = cgz + dz;
                if (level.inBounds(gx, gz) && (dx * dx + dz * dz <= 5)) {
                    explored[gz * LevelData::GRID_W + gx] = 1;
                }
            }
        }
        glm::vec2 p2(pos.x, pos.z);
        if (breadcrumbTrail.empty() || glm::length(p2 - breadcrumbTrail.back()) > 1.35f) {
            breadcrumbTrail.push_back(p2);
            if (breadcrumbTrail.size() > 140) breadcrumbTrail.erase(breadcrumbTrail.begin());
        }
    };

    auto rebuildWorld = [&](unsigned int seedOpt) {
        level.generate(seedOpt);
        meshes.buildFromLevel(level);
        hud.rebuildMapGeometry(level);
        explored.assign(LevelData::GRID_W * LevelData::GRID_H, 0);
        breadcrumbTrail.clear();
        glowsticks.clear();
        meshes.rebuildGlowsticks(glowsticks);
        setCameraFromView(level.spawnPos, level.spawnYaw, -2.0f);
        markExploredAround(level.spawnPos);
        postLog("NEW BACKROOMS SECTOR GENERATED", 2.8f);
    };
    rebuildWorld(cliSeed);

    // Static texture unit assignments
    sceneShader.use();
    sceneShader.setInt("uTexWallpaper", 0);
    sceneShader.setInt("uTexCarpet", 1);
    sceneShader.setInt("uTexCeiling", 2);
    sceneShader.setInt("uTexTrim", 3);
    sceneShader.setInt("uTexDoor", 4);
    sceneShader.setInt("uTexWallpaperNormal", 6);
    sceneShader.setInt("uTexCarpetNormal", 7);
    sceneShader.setInt("uTexCeilingNormal", 8);
    sceneShader.setInt("uTexTallyDecal", 9);

    emissiveShader.use();
    emissiveShader.setInt("uTexExitSign", 5);
    bloomExtractShader.use();
    bloomExtractShader.setInt("uSceneTex", 0);
    bloomBlurShader.use();
    bloomBlurShader.setInt("uInputTex", 0);
    postShader.use();
    postShader.setInt("uSceneTex", 0);
    postShader.setInt("uBloomTex", 1);

    glm::vec3 curFogColor(0.22f, 0.20f, 0.12f);
    float curFogDensity = 0.068f;
    float dimAnomalyFade = 1.0f;

    float lastTime = static_cast<float>(glfwGetTime());
    float titleTimer = 0.0f;
    int frameCount = 0;
    float displayFps = 60.0f;
    float walkBobPhase = 0.0f;
    float walkBobBlend = 0.0f;

    auto findNearestInspectable = [&](const glm::vec3& camPos) -> const Inspectable* {
        const Inspectable* best = nullptr;
        float bestD2 = 2.8f * 2.8f;
        for (const auto& ins : level.inspectables) {
            glm::vec3 d = ins.pos - camPos;
            float d2 = glm::dot(d, d);
            if (d2 < bestD2) {
                bestD2 = d2;
                best = &ins;
            }
        }
        return best;
    };

    auto renderFrame = [&](float timeSec, float fpsVal, const glm::vec3& renderCamPos,
                           const std::string& inspectPromptOverride = "") {
        ZoneType curZone = level.getZoneAt(renderCamPos.x, renderCamPos.z);
        glm::vec3 targetFogCol(0.22f, 0.20f, 0.12f);
        float targetFogDens = 0.068f;
        if (curZone == ZoneType::DampSunken) {
            targetFogCol = glm::vec3(0.11f, 0.14f, 0.10f);
            targetFogDens = 0.088f;
        } else if (curZone == ZoneType::ColdUpper) {
            targetFogCol = glm::vec3(0.14f, 0.19f, 0.20f);
            targetFogDens = 0.072f;
        } else if (curZone == ZoneType::DimAnomaly) {
            targetFogCol = glm::vec3(0.08f, 0.075f, 0.055f);
            targetFogDens = 0.095f;
        }
        curFogColor = captureTour ? targetFogCol : glm::mix(curFogColor, targetFogCol, 0.06f);
        curFogDensity = captureTour ? targetFogDens : glm::mix(curFogDensity, targetFogDens, 0.06f);

        // Mild-horror psychological tension: smoothly dim ceiling tubes behind player in Sector 0-B
        float targetDim = (curZone == ZoneType::DimAnomaly) ? 0.42f : 1.0f;
        dimAnomalyFade = captureTour ? targetDim : glm::mix(dimAnomalyFade, targetDim, 0.025f);

        std::vector<float> liveMul(level.lights.size(), 1.0f);
        for (size_t i = 0; i < level.lights.size(); ++i) {
            float m = computeLightLiveFactor(level.lights[i], timeSec);
            if (level.lights[i].isCeilingPanel &&
                level.at(level.lights[i].cellX, level.lights[i].cellZ).zone == ZoneType::DimAnomaly) {
                m *= dimAnomalyFade;
            }
            liveMul[i] = m;
        }

        // Gather all active scene lights + dropped chemical glowsticks as dynamic point lights
        struct ActiveLight {
            glm::vec3 pos;
            glm::vec3 color;
            float intensity;
            glm::vec3 dir;
            float spotBias;
            float distSq;
        };
        std::vector<ActiveLight> activeLights;
        activeLights.reserve(level.lights.size() + glowsticks.size());
        for (size_t i = 0; i < level.lights.size(); ++i) {
            const SceneLight& L = level.lights[i];
            if (L.mode != LightMode::Dead && L.baseIntensity * liveMul[i] > 0.001f) {
                glm::vec3 d = L.pos - renderCamPos;
                activeLights.push_back({L.pos, L.color, L.baseIntensity * liveMul[i], L.dir, L.spotBias, glm::dot(d, d)});
            }
        }
        for (const auto& gs : glowsticks) {
            glm::vec3 lp = gs.pos + glm::vec3(0.0f, 0.16f, 0.0f);
            glm::vec3 d = lp - renderCamPos;
            activeLights.push_back({lp, gs.color, 1.15f, glm::vec3(0.0f, 1.0f, 0.0f), 0.0f, glm::dot(d, d)});
        }
        std::sort(activeLights.begin(), activeLights.end(),
                  [](const ActiveLight& a, const ActiveLight& b) { return a.distSq < b.distSq; });
        const int MAX_LIGHTS = 20;
        int numLights = std::min(static_cast<int>(activeLights.size()), MAX_LIGHTS);

        float aspect = static_cast<float>(gWidth) / static_cast<float>(std::max(gHeight, 1));
        glm::mat4 proj = glm::perspective(glm::radians(62.0f), aspect, 0.08f, 65.0f);
        glm::mat4 view = glm::lookAt(renderCamPos, renderCamPos + gCamera.Front, gCamera.Up);

        // PASS 1: Render 3D scene + decals + emissives + dust motes into HDR FBO
        glBindFramebuffer(GL_FRAMEBUFFER, gOffscreen.fbo);
        glViewport(0, 0, gWidth, gHeight);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClearColor(curFogColor.r, curFogColor.g, curFogColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.wallpaper);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures.carpet);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, textures.ceiling);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, textures.trimMetal);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, textures.doorWood);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, textures.exitSign);
        glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, textures.wallpaperNormal);
        glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, textures.carpetNormal);
        glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, textures.ceilingNormal);
        glActiveTexture(GL_TEXTURE9); glBindTexture(GL_TEXTURE_2D, textures.tallyDecal);

        int shaderMode = (gRenderMode == 1) ? 1 : ((gRenderMode == 3) ? 2 : 0);
        if (gRenderMode == 2) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        sceneShader.use();
        sceneShader.setMat4("uView", view);
        sceneShader.setMat4("uProj", proj);
        sceneShader.setVec3("uViewPos", renderCamPos);
        sceneShader.setFloat("uTime", timeSec);
        sceneShader.setVec3("uFogColor", curFogColor);
        sceneShader.setFloat("uFogDensity", curFogDensity);
        sceneShader.setInt("uRenderMode", shaderMode);
        sceneShader.setInt("uNumLights", numLights);
        sceneShader.setInt("uFlashlightOn", gFlashlightOn ? 1 : 0);
        sceneShader.setVec3("uFlashPos", renderCamPos - glm::vec3(0.0f, 0.15f, 0.0f));
        sceneShader.setVec3("uFlashDir", gCamera.Front);

        for (int i = 0; i < numLights; ++i) {
            const auto& L = activeLights[i];
            std::string idxStr = "[" + std::to_string(i) + "]";
            sceneShader.setVec3("uLightPos" + idxStr, L.pos);
            sceneShader.setVec3("uLightColor" + idxStr, L.color);
            sceneShader.setFloat("uLightIntensity" + idxStr, L.intensity);
            sceneShader.setVec3("uLightDir" + idxStr, L.dir);
            sceneShader.setFloat("uLightSpotBias" + idxStr, L.spotBias);
        }

        meshes.drawScene();

        // Alpha-blended procedural charcoal wall tally-mark decals
        if (gRenderMode == 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            meshes.drawDecals();
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        // Emissive fluorescent panels, EXIT sign, ajar door slit, and dropped glowsticks
        emissiveShader.use();
        emissiveShader.setMat4("uView", view);
        emissiveShader.setMat4("uProj", proj);
        emissiveShader.setVec3("uViewPos", renderCamPos);
        emissiveShader.setVec3("uFogColor", curFogColor);
        emissiveShader.setFloat("uFogDensity", curFogDensity);

        int maxPanels = std::min(static_cast<int>(liveMul.size()), 128);
        for (int i = 0; i < maxPanels; ++i) {
            emissiveShader.setFloat("uPanelFlicker[" + std::to_string(i) + "]", liveMul[i]);
        }
        meshes.drawEmissive();
        meshes.drawGlowsticks();

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        // 3D floating airborne dust motes lit by nearby fluorescent fixtures
        if (gRenderMode == 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            particleShader.use();
            particleShader.setMat4("uView", view);
            particleShader.setMat4("uProj", proj);
            particleShader.setVec3("uCamPos", renderCamPos);
            particleShader.setVec3("uViewPos", renderCamPos);
            particleShader.setFloat("uTime", timeSec);
            particleShader.setVec3("uFogColor", curFogColor);
            particleShader.setFloat("uFogDensity", curFogDensity);
            particleShader.setInt("uNumLights", numLights);
            for (int i = 0; i < numLights; ++i) {
                const auto& L = activeLights[i];
                std::string idxStr = "[" + std::to_string(i) + "]";
                particleShader.setVec3("uLightPos" + idxStr, L.pos);
                particleShader.setVec3("uLightColor" + idxStr, L.color);
                particleShader.setFloat("uLightIntensity" + idxStr, L.intensity);
            }
            glBindVertexArray(dustVAO);
            glDrawArrays(GL_POINTS, 0, NUM_DUST);
            glBindVertexArray(0);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        // PASS 2 & 3: Multi-pass Separable Gaussian HDR Bloom
        bool doBloom = gEnableBloom && (gRenderMode == 0 || gRenderMode == 1);
        glDisable(GL_DEPTH_TEST);
        if (doBloom) {
            glBindFramebuffer(GL_FRAMEBUFFER, gBloomPing[0].fbo);
            glViewport(0, 0, gBloomPing[0].width, gBloomPing[0].height);
            bloomExtractShader.use();
            bloomExtractShader.setFloat("uThreshold", 0.85f);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, gOffscreen.colorTex);
            glBindVertexArray(quadVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);

            bloomBlurShader.use();
            bool horizontal = true;
            const int BLUR_PASSES = 6;
            for (int p = 0; p < BLUR_PASSES; ++p) {
                int dst = horizontal ? 1 : 0;
                int src = horizontal ? 0 : 1;
                glBindFramebuffer(GL_FRAMEBUFFER, gBloomPing[dst].fbo);
                glViewport(0, 0, gBloomPing[dst].width, gBloomPing[dst].height);
                bloomBlurShader.setInt("uHorizontal", horizontal ? 1 : 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, gBloomPing[src].colorTex);
                glDrawArrays(GL_TRIANGLES, 0, 6);
                horizontal = !horizontal;
            }
            glBindVertexArray(0);
        }

        // PASS 4: Final Post-Processing Composite (HDR + Bloom + ACES + Subtle Camcorder Vignette/Grain)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, gWidth, gHeight);
        postShader.use();
        postShader.setFloat("uTime", timeSec);
        postShader.setInt("uEnableVhsEffect", (gEnableVhs && gRenderMode == 0) ? 1 : 0);
        postShader.setInt("uEnableBloom", doBloom ? 1 : 0);
        postShader.setFloat("uBloomStrength", 0.42f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gOffscreen.colorTex);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gBloomPing[0].colorTex);
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        // PASS 5: Sharp Top-Right Minimap & HUD Overlay
        std::string prompt = inspectPromptOverride;
        if (prompt.empty()) {
            const Inspectable* nearIns = findNearestInspectable(renderCamPos);
            if (nearIns) prompt = nearIns->prompt;
        }
        float logAlpha = std::clamp(gFieldLogTimer, 0.0f, 1.0f);

        hud.renderMinimap(minimapShader, gWidth, gHeight, level, renderCamPos, gCamera.Yaw,
                          gFogOfWar, explored, breadcrumbTrail, glowsticks);
        hud.renderHUD(hudShader, gWidth, gHeight, fpsVal, renderCamPos,
                      level.zoneName(curZone), level.seed, level.stats,
                      currentModeLabel(), MAX_GLOWSTICKS - static_cast<int>(glowsticks.size()),
                      gFogOfWar, prompt, gFieldLog, logAlpha, gShowHelp);
    };

    // Automated 10-shot tour capture mode for visual verification & documentation
    if (captureTour) {
        std::cout << "[TourCapture] Capturing " << level.tourViewpoints.size()
                  << " viewpoints to " << outDir << " ..." << std::endl;
        for (size_t i = 0; i < level.tourViewpoints.size(); ++i) {
            const auto& vp = level.tourViewpoints[i];
            gRenderMode = 0;
            gFieldLog.clear();
            gFieldLogTimer = 0.0f;
            std::string promptOverride;

            if (vp.name == "09_Tally_Glowstick") {
                // Drop a glowing amber chemical glowstick visibly on the carpet in front of the tally-mark wall!
                glowsticks.clear();
                glm::vec3 fwd(std::cos(glm::radians(vp.yaw)), 0.0f, std::sin(glm::radians(vp.yaw)));
                glm::vec3 stickPos = vp.pos + fwd * 2.15f;
                stickPos.y = level.getFloorHeightAt(stickPos.x, stickPos.z);
                glowsticks.push_back({stickPos, glm::vec3(1.0f, 0.46f, 0.14f), glm::radians(vp.yaw + 35.0f)});
                meshes.rebuildGlowsticks(glowsticks);
                promptOverride = "[E] INSPECT CHARCOAL WALL MARKS";
                gFieldLog = "THIRTEEN TALLY MARKS AND A SHAKY ARROW. SOMEONE COUNTED LOOPS.";
                gFieldLogTimer = 3.0f;
            } else if (vp.name == "10_Clay_Lighting_AO") {
                glowsticks.clear();
                meshes.rebuildGlowsticks(glowsticks);
                gRenderMode = 1;
                gFieldLog = "RENDER MODE: CLAY LIGHTING + NORMAL RELIEF + AO";
                gFieldLogTimer = 3.0f;
            }

            setCameraFromView(vp.pos, vp.yaw, vp.pitch);
            float simTime = 3.5f + static_cast<float>(i) * 1.7f;
            renderFrame(simTime, 144.0f, vp.pos, promptOverride);
            glfwSwapBuffers(window);
            glfwPollEvents();
            renderFrame(simTime, 144.0f, vp.pos, promptOverride);

            std::string fname = vp.filename;
            if (fname.size() > 4 && fname.substr(fname.size() - 4) == ".png") {
                fname = fname.substr(0, fname.size() - 4) + ".bmp";
            }
            std::string fullPath = (fs::path(outDir) / fname).string();
            if (saveFramebufferBMP(fullPath, gWidth, gHeight)) {
                std::cout << "  Saved: " << fullPath << " (" << vp.name << ")" << std::endl;
            }
            glfwSwapBuffers(window);
        }
        meshes.destroy();
        hud.destroy();
        textures.destroyAll();
        gOffscreen.destroy();
        gBloomPing[0].destroy();
        gBloomPing[1].destroy();
        glDeleteVertexArrays(1, &quadVAO);
        glDeleteBuffers(1, &quadVBO);
        glDeleteVertexArrays(1, &dustVAO);
        glDeleteBuffers(1, &dustVBO);
        glfwTerminate();
        return 0;
    }

    // Main interactive first-person exploration loop
    while (!glfwWindowShouldClose(window)) {
        float now = static_cast<float>(glfwGetTime());
        float dt = std::min(now - lastTime, 0.05f);
        lastTime = now;

        if (gFieldLogTimer > 0.0f) {
            gFieldLogTimer = std::max(0.0f, gFieldLogTimer - dt);
        }

        if (gRequestRegen) {
            gRequestRegen = false;
            rebuildWorld(0);
        }

        if (gRequestDropStick) {
            gRequestDropStick = false;
            if (static_cast<int>(glowsticks.size()) < MAX_GLOWSTICKS) {
                glm::vec2 fwdXZ(gCamera.Front.x, gCamera.Front.z);
                if (glm::length(fwdXZ) > 1e-4f) fwdXZ = glm::normalize(fwdXZ);
                glm::vec3 dropPos = level.resolveMovement(gCamera.Position, fwdXZ * 0.55f, 0.25f);
                dropPos.y = level.getFloorHeightAt(dropPos.x, dropPos.z);
                bool amber = (glowsticks.size() % 2 == 0);
                glm::vec3 col = amber ? glm::vec3(1.0f, 0.48f, 0.14f) : glm::vec3(0.22f, 0.96f, 0.72f);
                glowsticks.push_back({dropPos, col, glm::radians(gCamera.Yaw + 25.0f)});
                meshes.rebuildGlowsticks(glowsticks);
                postLog("DROPPED CHEMICAL GLOWSTICK MARKER", 2.4f);
            } else {
                postLog("NO GLOWSTICKS REMAINING (0/6)", 2.2f);
            }
        }

        if (gRequestInspect) {
            gRequestInspect = false;
            const Inspectable* nearIns = findNearestInspectable(gCamera.Position);
            if (nearIns) {
                postLog(nearIns->logText, 4.5f);
            }
        }

        // First-person WASD movement + collision + continuous ramp height tracking
        glm::vec2 forwardXZ(gCamera.Front.x, gCamera.Front.z);
        if (glm::length(forwardXZ) > 1e-4f) forwardXZ = glm::normalize(forwardXZ);
        glm::vec2 rightXZ(gCamera.Right.x, gCamera.Right.z);
        if (glm::length(rightXZ) > 1e-4f) rightXZ = glm::normalize(rightXZ);

        glm::vec2 moveDir(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) moveDir += forwardXZ;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) moveDir -= forwardXZ;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) moveDir += rightXZ;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) moveDir -= rightXZ;

        bool sprinting = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS);
        float moveSpeed = sprinting ? 4.8f : 2.95f;
        bool isMoving = (glm::length(moveDir) > 1e-4f);
        if (isMoving) {
            moveDir = glm::normalize(moveDir);
            gCamera.Position = level.resolveMovement(gCamera.Position, moveDir * moveSpeed * dt, LevelData::PLAYER_RADIUS);
            markExploredAround(gCamera.Position);
            walkBobPhase += dt * (sprinting ? 10.5f : 7.4f);
            walkBobBlend = std::min(1.0f, walkBobBlend + dt * 6.0f);
        } else {
            walkBobBlend = std::max(0.0f, walkBobBlend - dt * 5.0f);
        }

        float bobY = std::sin(walkBobPhase) * 0.032f * walkBobBlend + std::sin(now * 1.35f) * 0.008f;
        float bobSide = std::cos(walkBobPhase * 0.5f) * 0.015f * walkBobBlend;
        glm::vec3 renderPos = gCamera.Position + glm::vec3(0.0f, bobY, 0.0f) + gCamera.Right * bobSide;
        float floorY = level.getFloorHeightAt(renderPos.x, renderPos.z);
        float ceilY = level.getCeilHeightAt(renderPos.x, renderPos.z);
        renderPos.y = std::clamp(renderPos.y, floorY + 1.25f, ceilY - 0.35f);

        renderFrame(now, displayFps, renderPos);

        if (gRequestScreenshot) {
            gRequestScreenshot = false;
            char buf[64];
            std::snprintf(buf, sizeof(buf), "capture_%03d.bmp", gScreenshotCounter++);
            std::string path = (fs::path(outDir) / buf).string();
            if (saveFramebufferBMP(path, gWidth, gHeight)) {
                std::cout << "[Screenshot] Saved " << path << std::endl;
                postLog("SAVED SCREENSHOT TO SCREENSHOTS/", 2.2f);
            }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        ++frameCount;
        titleTimer += dt;
        if (titleTimer >= 0.25f) {
            displayFps = static_cast<float>(frameCount) / titleTimer;
            char title[256];
            std::snprintf(title, sizeof(title),
                          "Backrooms Level 0 | FPS: %.1f | Pos: (%.2f, %.2f, %.2f) | %s | Mode: %s | Seed: %u",
                          displayFps, renderPos.x, renderPos.y, renderPos.z,
                          level.zoneName(level.getZoneAt(renderPos.x, renderPos.z)),
                          currentModeLabel(), level.seed);
            glfwSetWindowTitle(window, title);
            frameCount = 0;
            titleTimer = 0.0f;
        }
    }

    meshes.destroy();
    hud.destroy();
    textures.destroyAll();
    gOffscreen.destroy();
    gBloomPing[0].destroy();
    gBloomPing[1].destroy();
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteVertexArrays(1, &dustVAO);
    glDeleteBuffers(1, &dustVBO);
    glfwTerminate();
    return 0;
}
