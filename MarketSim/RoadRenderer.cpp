
#include "RoadRenderer.h"

#include <cmath>
#include <iostream>
#include <cstddef>
#include <algorithm>
#include <format>

#include "logger.h"

#include <climits>

bool RoadRenderer::Initialize(const std::string& shaderDirectory) {

    auto loadShader = [](GLenum type, const std::string& path) -> GLuint {

        std::string source = DecorationRenderer::ReadFile(path);

        if (source.empty()) return 0;

        GLuint shader = glCreateShader(type);

        const char* src = source.c_str();

        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint success = GL_FALSE;

        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

        if (!success) {

            char log[2048]{};

            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);

            LOG_ERROR(std::format("Road shader error: {}", log));

            glDeleteShader(shader);

            return 0;
        }

        return shader;
    };

    GLuint vertex = loadShader(
        GL_VERTEX_SHADER,
        shaderDirectory + "/road.vert"
    );

    GLuint fragment = loadShader(
        GL_FRAGMENT_SHADER,
        shaderDirectory + "/road.frag"
    );

    if (!vertex || !fragment) {

        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);

        return false;
    }

    roadProgram = glCreateProgram();

    glAttachShader(roadProgram, vertex);
    glAttachShader(roadProgram, fragment);

    glLinkProgram(roadProgram);

    GLint success = GL_FALSE;

    glGetProgramiv(roadProgram, GL_LINK_STATUS, &success);

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!success) {
        char log[2048]{};

        glGetProgramInfoLog( roadProgram,sizeof(log), nullptr,log);

        LOG_ERROR(std::format("Road linking error: {}", log));

        glDeleteProgram(roadProgram);

        roadProgram = 0;

        return false;
    }

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        sizeof(RoadVertex),
        reinterpret_cast<void*>(offsetof(RoadVertex, x))
    );

    glEnableVertexAttribArray(1);

    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        sizeof(RoadVertex),
        reinterpret_cast<void*>(offsetof(RoadVertex, u))
    );

    glBindVertexArray(0);

    CacheUniformLocations();

    return true;
}

void RoadRenderer::CacheUniformLocations() {

    viewLocation = glGetUniformLocation(roadProgram, "view");

    projectionLocation = glGetUniformLocation(roadProgram, "projection");

    textureLocation = glGetUniformLocation(roadProgram, "roadTexture");

    ambientLocation = glGetUniformLocation(roadProgram, "ambientColor");

    lightCountLocation =  glGetUniformLocation(roadProgram, "pointLightCount");

    for (int i = 0; i < MAX_POINT_LIGHTS; ++i) {

        std::string position = "pointLightPositionRadius[" + std::to_string(i) + "]";

        std::string color = "pointLightColorIntensity[" + std::to_string(i) + "]";

        lightPositionLocations[i] =
            glGetUniformLocation(roadProgram, position.c_str());

        lightColorLocations[i] =
            glGetUniformLocation(roadProgram, color.c_str());
    }
}
void RoadRenderer::SetMat4(const char* name,const float* matrix) {

    GLint location = glGetUniformLocation(roadProgram, name);

    if (location != -1) {

        glUniformMatrix4fv(
            location, 1, GL_FALSE, matrix
        );
    }
}

void RoadRenderer::SetLights(const std::vector<PointLight>& lights,const svbmath::Vec3& ambient) {

    pointLights = lights;

    ambientColor = ambient;
}

void RoadRenderer::UploadLights() {
    int count = static_cast<int>( std::min(pointLights.size(),size_t(MAX_POINT_LIGHTS)));

    glUniform1i(lightCountLocation, count);

    for (int i = 0; i < count; ++i) {
        const PointLight& light = pointLights[i];

        glUniform4f(
            lightPositionLocations[i],
            light.position.x,
            light.position.y,
            light.position.z,
            light.radius
        );

        glUniform4f(
            lightColorLocations[i],
            light.color.x,
            light.color.y,
            light.color.z,
            light.intensity
        );
    }
}

void RoadRenderer::UploadRoadGeometry(const std::vector<RoadVertex>& vertices,const std::vector<unsigned int>& indices) {

    if (vertices.empty() || indices.empty()) {
        roadIndexCount = 0;
        return;
    }

    if (indices.size() > static_cast<size_t>(INT_MAX)) {
        LOG_ERROR("Too many road indices");
        roadIndexCount = 0;
        return;
    }

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(GL_ARRAY_BUFFER,
        vertices.size() * sizeof(RoadVertex),
        vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);

    glBufferData( GL_ELEMENT_ARRAY_BUFFER,
        indices.size() * sizeof(unsigned int),
        indices.data(),GL_STATIC_DRAW);

    roadIndexCount = static_cast<GLsizei>(indices.size());

    glBindVertexArray(0);
}

void RoadRenderer::RenderRoads(GLuint texture) {

    if (!roadIndexCount || !roadProgram) return;

    glUseProgram(roadProgram);

    float view[16]{};
    float projection[16]{};

    glGetFloatv(GL_MODELVIEW_MATRIX, view);

    glGetFloatv(GL_PROJECTION_MATRIX, projection);

    if (viewLocation != -1)
        glUniformMatrix4fv(viewLocation, 1, GL_FALSE, view);

    if (projectionLocation != -1)
        glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, projection);

    if (textureLocation != -1)
        glUniform1i(textureLocation, 0);

    if (ambientLocation != -1) {

        glUniform3f(
            ambientLocation,
            ambientColor.x,
            ambientColor.y,
            ambientColor.z
        );
    }

    // Upload lighting only once
    UploadLights();

    glActiveTexture(GL_TEXTURE0);

    glBindTexture(GL_TEXTURE_2D, texture);

    glBindVertexArray(vao);

    glDrawElements(
        GL_TRIANGLES,
        roadIndexCount,
        GL_UNSIGNED_INT,
        nullptr
    );

    glBindVertexArray(0);

    glBindTexture(GL_TEXTURE_2D, 0);

    glUseProgram(0);
}

void RoadRenderer::drawRoad(float startX,float startZ,float endX,float endZ,
    float y,float width,GLuint texture) {

    float dx = endX - startX;
    float dz = endZ - startZ;

    float length = std::sqrt(dx * dx + dz * dz);

    if (length <= 0.001f || width <= 0.0f) return;

    float offsetX = -dz / length * (width / 2.0f);
    float offsetZ = dx / length * (width / 2.0f);

    std::vector<RoadVertex> vertices = {
        { startX + offsetX, y, startZ + offsetZ, 1.0f, 0.0f },
        { endX + offsetX, y, endZ + offsetZ, 1.0f, length / 10.0f },
        { endX - offsetX, y, endZ - offsetZ, 0.0f, length / 10.0f },
        { startX - offsetX, y, startZ - offsetZ, 0.0f, 0.0f }
    };

    std::vector<unsigned int> indices = {
        0, 1, 2,
        0, 2, 3
    };

    UploadRoadGeometry(vertices, indices);

    RenderRoads(texture);
}

void RoadRenderer::drawRoadsFromJson(const nlohmann::json& levelJson,GLuint roadTexture) {

    if (!levelJson.contains("roads") ||!levelJson["roads"].is_array()) 
        return;

    std::vector<RoadVertex> vertices;

    std::vector<unsigned int> indices;

    for (const auto& road : levelJson["roads"]) {
        try {

            const auto& start = road.at("start");
            const auto& end = road.at("end");

            if (!start.is_array() ||  !end.is_array() || 
            start.size() < 3 || end.size() < 3) continue;

            float startX = start[0].get<float>();
            float startY = start[1].get<float>() + 0.01f;
            float startZ = start[2].get<float>();

            float endX = end[0].get<float>();
            float endZ = end[2].get<float>();

            float width = road.value("width", 6.0f);

            if (width <= 0.0f) continue;

            float dx = endX - startX;
            float dz = endZ - startZ;

            float length = std::sqrt(dx * dx + dz * dz);

            if (length <= 0.001f) continue;

            float offsetX = -dz / length * (width / 2.0f);
            float offsetZ = dx / length * (width / 2.0f);

            unsigned int base =
                static_cast<unsigned int>(vertices.size());

            vertices.push_back({
                startX + offsetX, startY, startZ + offsetZ,
                1.0f, 0.0f
            });

            vertices.push_back({
                endX + offsetX, startY, endZ + offsetZ,
                1.0f, length / 10.0f
            });

            vertices.push_back({
                endX - offsetX, startY, endZ - offsetZ,
                0.0f, length / 10.0f
            });

            vertices.push_back({
                startX - offsetX, startY, startZ - offsetZ,
                0.0f, 0.0f
            });

            indices.push_back(base);
            indices.push_back(base + 1);
            indices.push_back(base + 2);

            indices.push_back(base);
            indices.push_back(base + 2);
            indices.push_back(base + 3);

        }
        catch (const std::exception& e) {

            LOG_ERROR(std::format("Invalid road JSON: {}", e.what()));
        }
    }

    UploadRoadGeometry(vertices, indices);
}

void RoadRenderer::Shutdown() {

    if (vbo) glDeleteBuffers(1, &vbo);
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (roadProgram) glDeleteProgram(roadProgram);

    vbo = 0;
    ebo = 0;
    vao = 0;
    roadProgram = 0;

    roadIndexCount = 0;

    pointLights.clear();
}
