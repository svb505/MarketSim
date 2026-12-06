#pragma once
#include "svbmath.h"
#include <glad/glad.h>
#include <string>

void drawQuad(float width, float height, float depth, svbmath::Vec3 pos);
void render2DIcon(std::string iconName, svbmath::Vec2 pos, float size);
void drawBox(float width, float height, float depth, svbmath::Vec3 pos, GLuint texture,
    bool drawColoredFaces = false, svbmath::Vec3 faceColor = { 0.0f, 1.0f, 0.0f });
void drawPointInCenter();
