#include "ProceduralTextures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {
constexpr float PI = 3.14159265359f;

uint32_t hashInt(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float hash2D(int x, int y, uint32_t seed) {
    uint32_t h = hashInt(static_cast<uint32_t>(x) * 374761393u +
                         static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u);
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float tileableNoise(float u, float v, int period, uint32_t seed) {
    float x = u * period;
    float y = v * period;
    int ix = static_cast<int>(std::floor(x));
    int iy = static_cast<int>(std::floor(y));
    float fx = x - ix;
    float fy = y - iy;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);

    int x0 = ((ix % period) + period) % period;
    int y0 = ((iy % period) + period) % period;
    int x1 = (x0 + 1) % period;
    int y1 = (y0 + 1) % period;

    float a = hash2D(x0, y0, seed);
    float b = hash2D(x1, y0, seed);
    float c = hash2D(x0, y1, seed);
    float d = hash2D(x1, y1, seed);
    return (a * (1.0f - fx) + b * fx) * (1.0f - fy) + (c * (1.0f - fx) + d * fx) * fy;
}

float tileableFbm(float u, float v, int basePeriod, int octaves, uint32_t seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int p = basePeriod;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * tileableNoise(u, v, p, seed + static_cast<uint32_t>(i) * 97u);
        norm += amp;
        amp *= 0.5f;
        p *= 2;
    }
    return sum / norm;
}

uint8_t toByte(float v) {
    return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

GLuint uploadTextureRGBA(int w, int h, const std::vector<uint8_t>& data, bool clampEdge = false) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    GLint wrap = clampEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return tex;
}

// Compute tileable tangent-space normal map from scalar heightfield via central differences
GLuint uploadNormalFromHeight(int w, int h, const std::vector<float>& height, float strength) {
    std::vector<uint8_t> buf(w * h * 4);
    for (int y = 0; y < h; ++y) {
        int ym = (y - 1 + h) % h;
        int yp = (y + 1) % h;
        for (int x = 0; x < w; ++x) {
            int xm = (x - 1 + w) % w;
            int xp = (x + 1) % w;
            float dx = (height[y * w + xp] - height[y * w + xm]) * strength;
            float dy = (height[yp * w + x] - height[ym * w + x]) * strength;
            float nx = -dx;
            float ny = -dy;
            float nz = 1.0f;
            float invLen = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
            nx *= invLen; ny *= invLen; nz *= invLen;

            int idx = (y * w + x) * 4;
            buf[idx + 0] = toByte(nx * 0.5f + 0.5f);
            buf[idx + 1] = toByte(ny * 0.5f + 0.5f);
            buf[idx + 2] = toByte(nz * 0.5f + 0.5f);
            buf[idx + 3] = 255;
        }
    }
    return uploadTextureRGBA(w, h, buf, false);
}

// Soft antialiased line segment drawer for procedural wall charcoal tally marks
void drawSoftLine(std::vector<float>& canvas, int w, int h,
                  float x0, float y0, float x1, float y1, float thickness, uint32_t seed) {
    int minX = std::max(0, static_cast<int>(std::floor(std::min(x0, x1) - thickness - 2)));
    int maxX = std::min(w - 1, static_cast<int>(std::ceil(std::max(x0, x1) + thickness + 2)));
    int minY = std::max(0, static_cast<int>(std::floor(std::min(y0, y1) - thickness - 2)));
    int maxY = std::min(h - 1, static_cast<int>(std::ceil(std::max(y0, y1) + thickness + 2)));

    float vx = x1 - x0;
    float vy = y1 - y0;
    float lenSq = std::max(vx * vx + vy * vy, 1e-5f);

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            float t = std::clamp(((x - x0) * vx + (y - y0) * vy) / lenSq, 0.0f, 1.0f);
            float px = x0 + t * vx;
            float py = y0 + t * vy;
            // Subtle hand-drawn charcoal wobble
            float wobble = (hash2D(x / 2, y / 2, seed) - 0.5f) * 1.4f;
            float d = std::hypot(x - px, y - py) + wobble * 0.45f;
            float alpha = std::clamp(1.0f - (d / thickness), 0.0f, 1.0f);
            // Charcoal paper tooth grain
            float tooth = 0.55f + 0.45f * hash2D(x, y, seed + 17u);
            canvas[y * w + x] = std::max(canvas[y * w + x], alpha * alpha * tooth);
        }
    }
}
} // namespace

void ProceduralTextures::generateAll() {
    destroyAll();

    // 1. Classic Backrooms Mono-Yellow Wallpaper + Procedural Tangent-Space Normal Map (512x512)
    {
        const int W = 512, H = 512;
        std::vector<uint8_t> buf(W * H * 4);
        std::vector<float> height(W * H, 0.5f);
        for (int y = 0; y < H; ++y) {
            float v = static_cast<float>(y) / H;
            for (int x = 0; x < W; ++x) {
                float u = static_cast<float>(x) / W;

                float stripe = 0.5f + 0.5f * std::sin(u * 2.0f * PI * 16.0f);
                float fineStripe = 0.5f + 0.5f * std::sin(u * 2.0f * PI * 64.0f);

                float cellU = std::fmod(u * 8.0f, 1.0f);
                float cellV = std::fmod(v * 8.0f, 1.0f);
                float dx = std::fabs(cellU - 0.5f);
                float chevron = std::fabs((cellV - 0.5f) + dx * 0.85f);
                float diamond = std::fabs(dx - 0.22f) + std::fabs(cellV - 0.5f);
                float motif = (chevron < 0.055f && dx < 0.34f) ? 1.0f : 0.0f;
                if (diamond < 0.09f) motif = std::max(motif, 0.75f);
                float dotRow = (std::fabs(cellU - 0.08f) < 0.025f && std::fmod(v * 32.0f, 1.0f) < 0.35f) ? 0.65f : 0.0f;
                motif = std::max(motif, dotRow);

                float grain = tileableFbm(u, v, 16, 4, 101u);
                float blotch = tileableFbm(u, v, 4, 3, 202u);

                float dampEdge = std::clamp((0.22f - v) * 4.5f, 0.0f, 1.0f);
                float dampWave = tileableFbm(u, v * 0.5f, 6, 3, 303u);
                float damp = std::clamp(dampEdge * (0.55f + 0.75f * dampWave), 0.0f, 1.0f);

                float seam = (std::fabs(std::fmod(u * 2.0f, 1.0f)) < 0.006f) ? 0.14f : 0.0f;

                float r = 0.76f + 0.05f * stripe - 0.07f * motif + (grain - 0.5f) * 0.06f - 0.06f * blotch;
                float g = 0.71f + 0.04f * stripe - 0.07f * motif + (grain - 0.5f) * 0.05f - 0.07f * blotch;
                float b = 0.43f + 0.02f * fineStripe - 0.05f * motif + (grain - 0.5f) * 0.04f - 0.04f * blotch;

                r = r * (1.0f - 0.38f * damp) - seam;
                g = g * (1.0f - 0.40f * damp) - seam;
                b = b * (1.0f - 0.35f * damp) - seam * 0.7f;

                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(r);
                buf[idx + 1] = toByte(g);
                buf[idx + 2] = toByte(b);
                buf[idx + 3] = 255;

                // Embossed wallpaper relief heightfield (raised motifs, fine paper tooth, recessed seam)
                height[y * W + x] = 0.5f + 0.18f * motif + 0.05f * stripe + 0.12f * grain - seam * 2.2f;
            }
        }
        wallpaper = uploadTextureRGBA(W, H, buf);
        wallpaperNormal = uploadNormalFromHeight(W, H, height, 2.2f);
    }

    // 2. Damp Commercial Loop-Pile Carpet + Procedural Normal Map (512x512)
    {
        const int W = 512, H = 512;
        std::vector<uint8_t> buf(W * H * 4);
        std::vector<float> height(W * H, 0.5f);
        for (int y = 0; y < H; ++y) {
            float v = static_cast<float>(y) / H;
            for (int x = 0; x < W; ++x) {
                float u = static_cast<float>(x) / W;

                float weaveX = 0.5f + 0.5f * std::sin(u * 2.0f * PI * 96.0f);
                float weaveY = 0.5f + 0.5f * std::sin(v * 2.0f * PI * 96.0f);
                float fiber = 0.65f * weaveX * weaveY + 0.35f * tileableNoise(u, v, 64, 404u);

                float grime = tileableFbm(u, v, 6, 4, 505u);
                float stain = tileableFbm(u, v, 3, 3, 606u);
                float wetness = std::clamp((stain - 0.48f) * 2.4f, 0.0f, 1.0f);

                float r = 0.50f + (fiber - 0.5f) * 0.09f - grime * 0.12f - wetness * 0.10f;
                float g = 0.44f + (fiber - 0.5f) * 0.08f - grime * 0.11f - wetness * 0.09f;
                float b = 0.25f + (fiber - 0.5f) * 0.05f - grime * 0.07f - wetness * 0.05f;

                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(r);
                buf[idx + 1] = toByte(g);
                buf[idx + 2] = toByte(b);
                buf[idx + 3] = toByte(wetness);

                height[y * W + x] = 0.5f + 0.28f * fiber + 0.12f * grime;
            }
        }
        carpet = uploadTextureRGBA(W, H, buf);
        carpetNormal = uploadNormalFromHeight(W, H, height, 2.8f);
    }

    // 3. Suspended Acoustic Ceiling Tile Grid + Procedural Normal Map (512x512)
    {
        const int W = 512, H = 512;
        std::vector<uint8_t> buf(W * H * 4);
        std::vector<float> height(W * H, 0.5f);
        for (int y = 0; y < H; ++y) {
            float v = static_cast<float>(y) / H;
            for (int x = 0; x < W; ++x) {
                float u = static_cast<float>(x) / W;

                float tu = std::fmod(u * 2.0f, 1.0f);
                float tv = std::fmod(v * 2.0f, 1.0f);
                float edgeDist = std::min({tu, 1.0f - tu, tv, 1.0f - tv});

                float speckles = tileableNoise(u, v, 96, 707u);
                float pinhole = (speckles > 0.87f) ? 0.22f : 0.0f;
                float stain = tileableFbm(u, v, 4, 3, 808u);

                float r, g, b;
                float hVal = 0.6f;
                if (edgeDist < 0.026f) {
                    float barShade = 0.40f + 0.14f * (edgeDist / 0.026f);
                    r = barShade * 0.96f;
                    g = barShade * 0.95f;
                    b = barShade * 0.88f;
                    hVal = 0.18f;
                } else {
                    float bevel = std::clamp((edgeDist - 0.026f) / 0.02f, 0.0f, 1.0f);
                    float base = 0.78f - pinhole - 0.09f * stain;
                    base *= (0.86f + 0.14f * bevel);
                    r = base * 1.00f;
                    g = base * 0.97f;
                    b = base * 0.86f;
                    hVal = 0.35f + 0.35f * bevel - pinhole * 1.1f;
                }

                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(r);
                buf[idx + 1] = toByte(g);
                buf[idx + 2] = toByte(b);
                buf[idx + 3] = 255;
                height[y * W + x] = hVal;
            }
        }
        ceiling = uploadTextureRGBA(W, H, buf);
        ceilingNormal = uploadNormalFromHeight(W, H, height, 3.0f);
    }

    // 4. Trim / Baseboard / Brushed Industrial Metal (256x256)
    {
        const int W = 256, H = 256;
        std::vector<uint8_t> buf(W * H * 4);
        for (int y = 0; y < H; ++y) {
            float v = static_cast<float>(y) / H;
            for (int x = 0; x < W; ++x) {
                float u = static_cast<float>(x) / W;
                float brush = tileableNoise(u * 0.5f, v * 4.0f, 16, 909u);
                float wear = tileableFbm(u, v, 6, 3, 1010u);
                float base = 0.30f + (brush - 0.5f) * 0.06f - wear * 0.06f;
                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(base * 1.02f);
                buf[idx + 1] = toByte(base * 0.95f);
                buf[idx + 2] = toByte(base * 0.82f);
                buf[idx + 3] = 255;
            }
        }
        trimMetal = uploadTextureRGBA(W, H, buf);
    }

    // 5. Institutional Wood/Painted Door (256x256)
    {
        const int W = 256, H = 256;
        std::vector<uint8_t> buf(W * H * 4);
        for (int y = 0; y < H; ++y) {
            float v = static_cast<float>(y) / H;
            for (int x = 0; x < W; ++x) {
                float u = static_cast<float>(x) / W;
                float grain = tileableFbm(u * 3.0f, v * 0.35f, 8, 4, 1111u);
                bool inUpperPanel = (u > 0.16f && u < 0.84f && v > 0.54f && v < 0.88f);
                bool inLowerPanel = (u > 0.16f && u < 0.84f && v > 0.10f && v < 0.44f);
                float panelShade = 1.0f;
                if (inUpperPanel || inLowerPanel) {
                    float dEdge = std::min({
                        std::fabs(u - 0.16f), std::fabs(u - 0.84f),
                        inUpperPanel ? std::min(std::fabs(v - 0.54f), std::fabs(v - 0.88f))
                                     : std::min(std::fabs(v - 0.10f), std::fabs(v - 0.44f))
                    });
                    if (dEdge < 0.025f) panelShade = 0.72f;
                    else panelShade = 0.93f;
                }
                float r = (0.36f + (grain - 0.5f) * 0.08f) * panelShade;
                float g = (0.29f + (grain - 0.5f) * 0.07f) * panelShade;
                float b = (0.21f + (grain - 0.5f) * 0.05f) * panelShade;
                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(r);
                buf[idx + 1] = toByte(g);
                buf[idx + 2] = toByte(b);
                buf[idx + 3] = 255;
            }
        }
        doorWood = uploadTextureRGBA(W, H, buf);
    }

    // 6. Procedural Glowing "EXIT" Sign Texture (256x128)
    {
        const int W = 256, H = 128;
        std::vector<float> mask(W * H, 0.0f);
        const char* glyphs[4][7] = {
            { "11111", "10000", "10000", "11110", "10000", "10000", "11111" },
            { "10001", "10001", "01010", "00100", "01010", "10001", "10001" },
            { "11111", "00100", "00100", "00100", "00100", "00100", "11111" },
            { "11111", "00100", "00100", "00100", "00100", "00100", "00100" }
        };

        const int cellPx = 9;
        const int glyphW = 5 * cellPx;
        const int glyphH = 7 * cellPx;
        const int spacing = 12;
        const int totalW = 4 * glyphW + 3 * spacing;
        const int startX = (W - totalW) / 2;
        const int startY = (H - glyphH) / 2;

        for (int g = 0; g < 4; ++g) {
            int gx = startX + g * (glyphW + spacing);
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (glyphs[g][row][col] == '1') {
                        for (int py = 0; py < cellPx; ++py) {
                            for (int px = 0; px < cellPx; ++px) {
                                int ix = gx + col * cellPx + px;
                                int iy = H - 1 - (startY + row * cellPx + py);
                                if (ix >= 0 && ix < W && iy >= 0 && iy < H) {
                                    mask[iy * W + ix] = 1.0f;
                                }
                            }
                        }
                    }
                }
            }
        }

        std::vector<float> glow(W * H, 0.0f);
        const int rad = 5;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float acc = 0.0f;
                int cnt = 0;
                for (int dy = -rad; dy <= rad; ++dy) {
                    for (int dx = -rad; dx <= rad; ++dx) {
                        int sx = std::clamp(x + dx, 0, W - 1);
                        int sy = std::clamp(y + dy, 0, H - 1);
                        acc += mask[sy * W + sx];
                        ++cnt;
                    }
                }
                glow[y * W + x] = acc / cnt;
            }
        }

        std::vector<uint8_t> buf(W * H * 4);
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                bool border = (x < 8 || x >= W - 8 || y < 8 || y >= H - 8);
                float lit = std::clamp(mask[y * W + x] * 1.0f + glow[y * W + x] * 0.55f, 0.0f, 1.0f);
                if (border) lit = 0.0f;
                int idx = (y * W + x) * 4;
                buf[idx + 0] = toByte(0.10f + 0.35f * mask[y * W + x]);
                buf[idx + 1] = toByte(0.18f + 0.82f * lit);
                buf[idx + 2] = toByte(0.12f + 0.38f * mask[y * W + x]);
                buf[idx + 3] = toByte(std::clamp(lit + 0.12f, 0.0f, 1.0f) * (border ? 0.0f : 1.0f));
            }
        }
        exitSign = uploadTextureRGBA(W, H, buf, true);
    }

    // 7. Procedural Charcoal Wall Tally Marks + Shaky Wayfinder Arrow Decal (256x256, pure math!)
    {
        const int W = 256, H = 256;
        std::vector<float> ink(W * H, 0.0f);

        // Two groups of 5 charcoal tally marks ("days / loops counted")
        for (int grp = 0; grp < 2; ++grp) {
            float bx = 36.0f + grp * 96.0f;
            float by = 148.0f + grp * 4.0f;
            for (int i = 0; i < 4; ++i) {
                float sx = bx + i * 16.0f;
                drawSoftLine(ink, W, H, sx + (i % 2) * 2.0f, by, sx - 2.0f, by + 58.0f, 3.4f, 1300u + grp * 10u + i);
            }
            // Diagonal strike-through slash
            drawSoftLine(ink, W, H, bx - 7.0f, by + 12.0f, bx + 58.0f, by + 48.0f, 3.6f, 1350u + grp);
        }

        // Third incomplete group (3 vertical strokes — someone stopped counting...)
        for (int i = 0; i < 3; ++i) {
            float sx = 218.0f + i * 11.0f;
            drawSoftLine(ink, W, H, sx, 152.0f, sx - 1.5f, 200.0f, 3.0f, 1400u + i);
        }

        // Shaky hand-drawn directional arrow underneath pointing along the corridor
        drawSoftLine(ink, W, H, 48.0f, 82.0f, 196.0f, 86.0f, 4.2f, 1500u);
        drawSoftLine(ink, W, H, 166.0f, 60.0f, 198.0f, 86.0f, 4.2f, 1501u);
        drawSoftLine(ink, W, H, 164.0f, 112.0f, 198.0f, 86.0f, 4.2f, 1502u);

        std::vector<uint8_t> buf(W * H * 4);
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float a = std::clamp(ink[y * W + x] * 0.82f, 0.0f, 1.0f);
                int idx = (y * W + x) * 4;
                // Faded dark charcoal pencil color (never red/blood!)
                buf[idx + 0] = toByte(0.11f);
                buf[idx + 1] = toByte(0.11f);
                buf[idx + 2] = toByte(0.10f);
                buf[idx + 3] = toByte(a);
            }
        }
        tallyDecal = uploadTextureRGBA(W, H, buf, true);
    }
}

void ProceduralTextures::destroyAll() {
    GLuint ids[10] = {
        wallpaper, wallpaperNormal, carpet, carpetNormal,
        ceiling, ceilingNormal, trimMetal, doorWood, exitSign, tallyDecal
    };
    for (GLuint id : ids) {
        if (id != 0) glDeleteTextures(1, &id);
    }
    wallpaper = wallpaperNormal = carpet = carpetNormal = 0;
    ceiling = ceilingNormal = trimMetal = doorWood = exitSign = tallyDecal = 0;
}
