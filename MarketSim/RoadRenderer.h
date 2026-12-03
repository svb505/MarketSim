
#pragma once

#include <glad/glad.h>
#include <string>
#include <vector>

#include "model.h"
#include "DecorationRenderer.h"
#include <nlohmann/json.hpp>

class RoadRenderer {
public:
    bool Initialize(const std::string& shaderDirectory);
    void drawRoad(float startX, float startZ,float endX, float endZ,float y, 
        float width,GLuint texture);
    void drawRoadsFromJson(const nlohmann::json& levelJson,GLuint roadTexture);
    void SetLights(const std::vector<PointLight>& lights, const svbmath::Vec3& ambient);
    void RenderRoads(GLuint texture);
    void Shutdown();

private:
    struct RoadVertex {
        float x, y, z;
        float u, v;
    };

    GLuint roadProgram = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;

    GLsizei roadIndexCount = 0;

    std::vector<PointLight> pointLights;

    svbmath::Vec3 ambientColor{ 0.15f, 0.15f, 0.15f };

    static constexpr int MAX_POINT_LIGHTS = 100;

    // Cached uniform locations
    GLint viewLocation = -1;
    GLint projectionLocation = -1;
    GLint textureLocation = -1;
    GLint ambientLocation = -1;
    GLint lightCountLocation = -1;

    GLint lightPositionLocations[MAX_POINT_LIGHTS]{};
    GLint lightColorLocations[MAX_POINT_LIGHTS]{};

    void CacheUniformLocations();

    void UploadLights();

    void UploadRoadGeometry( const std::vector<RoadVertex>& vertices,const std::vector<unsigned int>& indices);
    void SetMat4(const char* name, const float* matrix);
};
