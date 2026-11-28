#pragma once

#include <glad/glad.h>

struct ProceduralTextures {
    GLuint wallpaper = 0;
    GLuint wallpaperNormal = 0;
    GLuint carpet = 0;
    GLuint carpetNormal = 0;
    GLuint ceiling = 0;
    GLuint ceilingNormal = 0;
    GLuint trimMetal = 0;
    GLuint doorWood = 0;
    GLuint exitSign = 0;
    GLuint tallyDecal = 0;

    void generateAll();
    void destroyAll();
};
