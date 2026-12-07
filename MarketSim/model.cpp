#define NOMINMAX

#include "windows.h"
#include "glad/glad.h"
#include <GLFW/glfw3.h>

#include "model.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include "stb_image.h"
#include "svbmath.h"
#include "logger.h"
#include <format>
#include <filesystem>
#include <algorithm>
#include <cmath>

#include <cstdint>
#include <chrono>

namespace {
    constexpr uint32_t CACHE_MAGIC = 0x4D424A4F; // "OBJM"
    constexpr uint32_t CACHE_VERSION = 3;

    template<class T>
    void WritePod(std::ofstream& f, const T& v) {
        f.write(reinterpret_cast<const char*>(&v), sizeof(T));
    }

    template<class T>
    bool ReadPod(std::ifstream& f, T& v) {
        f.read(reinterpret_cast<char*>(&v), sizeof(T));
        return static_cast<bool>(f);
    }

    void WriteString(std::ofstream& f, const std::string& s) {
        uint32_t len = static_cast<uint32_t>(s.size());
        WritePod(f, len);
        f.write(s.data(), len);
    }

    bool ReadString(std::ifstream& f, std::string& s) {
        uint32_t len = 0;
        if (!ReadPod(f, len) || len > (1u << 20)) return false;
        s.resize(len);
        f.read(s.data(), len);
        return static_cast<bool>(f);
    }

    void FileStamp(const std::string& path, uint64_t& size, int64_t& time) {
        std::error_code ec;
        size = 0;
        time = 0;
        if (path.empty()) return;

        auto s = std::filesystem::file_size(path, ec);
        if (ec) return;
        size = s;

        auto t = std::filesystem::last_write_time(path, ec);
        if (!ec) time = static_cast<int64_t>(t.time_since_epoch().count());
    }

    // Сгибает ногу в колене: всё, что ниже колена, поворачивается вокруг оси X.
    // В зоне ky +- kh угол нарастает плавно, поэтому штанина не рвётся.
    void BendKnee(const Vertex* src, size_t count, float ky, float kz, float kh,
        float angle, std::vector<Vertex>& out) {
        out.assign(src, src + count);

        for (auto& v : out) {
            float w = std::clamp((ky + kh - v.y) / (2.0f * kh), 0.0f, 1.0f);
            if (w <= 0.0f) continue;               // бедро не трогаем
            w = w * w * (3.0f - 2.0f * w);         // smoothstep

            const float c = std::cos(angle * w);
            const float s = std::sin(angle * w);

            const float y = v.y - ky;
            const float z = v.z - kz;
            v.y = ky + y * c - z * s;
            v.z = kz + y * s + z * c;

            const float ny = v.ny;
            const float nz = v.nz;
            v.ny = ny * c - nz * s;
            v.nz = ny * s + nz * c;
        }
    }
}

GLuint OBJModel::GetTexture() const {
    return texture;
}

const std::vector<Vertex>& OBJModel::GetVertices() const {
    return vertices;
}

const std::vector<MaterialGroup>& OBJModel::GetMaterialGroups() const {
    return materialGroups;
}

bool OBJModel::SaveCache(const std::string& objPath, const std::string& cachePath, const std::string& mtlPath) const {
    const std::string tmpPath = cachePath + ".tmp";
    std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
    if (!f.is_open()) return false;

    uint64_t objSize, mtlSize;
    int64_t objTime, mtlTime;
    FileStamp(objPath, objSize, objTime);
    FileStamp(mtlPath, mtlSize, mtlTime);

    WritePod(f, CACHE_MAGIC);
    WritePod(f, CACHE_VERSION);
    WritePod(f, static_cast<uint32_t>(sizeof(Vertex)));
    WritePod(f, objSize);
    WritePod(f, objTime);
    WriteString(f, mtlPath);
    WritePod(f, mtlSize);
    WritePod(f, mtlTime);

    WritePod(f, static_cast<uint64_t>(vertices.size()));
    f.write(reinterpret_cast<const char*>(vertices.data()), vertices.size() * sizeof(Vertex));

    WritePod(f, static_cast<uint32_t>(materials.size()));
    for (const auto& m : materials) {
        WriteString(f, m.name);
        WritePod(f, m.Ka);
        WritePod(f, m.Kd);
        WritePod(f, m.Ks);
        WritePod(f, m.Ns);
        WritePod(f, m.d);
        WriteString(f, m.texturePath);
    }

    WritePod(f, static_cast<uint32_t>(materialGroups.size()));
    for (const auto& g : materialGroups) {
        int32_t idx = -1;
        for (size_t i = 0; i < materials.size(); i++) {
            if (materials[i].name == g.material.name) { idx = static_cast<int32_t>(i); break; }
        }
        WritePod(f, idx);
        WritePod(f, static_cast<uint64_t>(g.startVertex));
        WritePod(f, static_cast<uint64_t>(g.vertexCount));
    }

    WritePod(f, bounds.min);
    WritePod(f, bounds.max);

    WritePod(f, static_cast<uint32_t>(parts.size()));
    for (const auto& p : parts) {
        WriteString(f, p.name);
        WritePod(f, p.bounds.min);
        WritePod(f, p.bounds.max);
        WritePod(f, static_cast<uint64_t>(p.startVertex));
        WritePod(f, static_cast<uint64_t>(p.vertexCount));
    }

    f.close();
    if (!f) {
        std::error_code ec;
        std::filesystem::remove(tmpPath, ec);
        return false;
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, cachePath, ec);
    if (ec) {
        std::filesystem::remove(cachePath, ec);
        std::filesystem::rename(tmpPath, cachePath, ec);
    }
    return !ec;
}
bool OBJModel::LoadFromCache(const std::string& objPath, const std::string& cachePath) {
    std::ifstream f(cachePath, std::ios::binary);
    if (!f.is_open()) return false;

    auto fail = [&]() {vertices.clear(); materials.clear(); materialGroups.clear(); parts.clear();
    return false;
        };

    uint32_t magic = 0, version = 0, vertexSize = 0;
    if (!ReadPod(f, magic) || magic != CACHE_MAGIC) return false;
    if (!ReadPod(f, version) || version != CACHE_VERSION) return false;
    if (!ReadPod(f, vertexSize) || vertexSize != sizeof(Vertex)) return false;

    uint64_t cachedObjSize = 0, curObjSize = 0;
    int64_t cachedObjTime = 0, curObjTime = 0;
    if (!ReadPod(f, cachedObjSize) || !ReadPod(f, cachedObjTime)) return false;
    FileStamp(objPath, curObjSize, curObjTime);
    if (cachedObjSize != curObjSize || cachedObjTime != curObjTime) return false;

    std::string mtlPath;
    uint64_t cachedMtlSize = 0, curMtlSize = 0;
    int64_t cachedMtlTime = 0, curMtlTime = 0;
    if (!ReadString(f, mtlPath) || !ReadPod(f, cachedMtlSize) || !ReadPod(f, cachedMtlTime))
        return false;
    FileStamp(mtlPath, curMtlSize, curMtlTime);
    if (cachedMtlSize != curMtlSize || cachedMtlTime != curMtlTime) return false;

    uint64_t vertexCount = 0;
    if (!ReadPod(f, vertexCount) || vertexCount == 0 || vertexCount > (1ull << 31))
        return fail();
    vertices.resize(static_cast<size_t>(vertexCount));
    f.read(reinterpret_cast<char*>(vertices.data()), vertexCount * sizeof(Vertex));
    if (!f) return fail();

    uint32_t materialCount = 0;
    if (!ReadPod(f, materialCount) || materialCount > 100000) return fail();
    materials.clear();
    materials.reserve(std::max<uint32_t>(materialCount, 32));
    for (uint32_t i = 0; i < materialCount; i++) {
        Material m{};
        if (!ReadString(f, m.name) ||
            !ReadPod(f, m.Ka) || !ReadPod(f, m.Kd) || !ReadPod(f, m.Ks) ||
            !ReadPod(f, m.Ns) || !ReadPod(f, m.d) ||
            !ReadString(f, m.texturePath))
            return fail();
        m.textureID = 0;
        materials.push_back(std::move(m));
    }

    uint32_t groupCount = 0;
    if (!ReadPod(f, groupCount) || groupCount > 1000000) return fail();
    materialGroups.clear();
    materialGroups.reserve(groupCount);
    for (uint32_t i = 0; i < groupCount; i++) {
        int32_t idx = -1;
        uint64_t start = 0, count = 0;
        if (!ReadPod(f, idx) || !ReadPod(f, start) || !ReadPod(f, count)) return fail();
        if (idx >= static_cast<int32_t>(materials.size())) return fail();
        if (start + count > vertices.size()) return fail();

        MaterialGroup g;
        if (idx >= 0) g.material = materials[idx];
        g.startVertex = static_cast<decltype(g.startVertex)>(start);
        g.vertexCount = static_cast<decltype(g.vertexCount)>(count);
        materialGroups.push_back(std::move(g));
    }

    if (!ReadPod(f, bounds.min) || !ReadPod(f, bounds.max)) return fail();

    uint32_t partCount = 0;
    if (!ReadPod(f, partCount) || partCount > 100000) return fail();
    parts.clear();
    parts.reserve(partCount);
    for (uint32_t i = 0; i < partCount; i++) {
        ObjPart part;
        uint64_t ps = 0, pc = 0;
        if (!ReadString(f, part.name) ||
            !ReadPod(f, part.bounds.min) ||
            !ReadPod(f, part.bounds.max) ||
            !ReadPod(f, ps) || !ReadPod(f, pc))
            return fail();
        part.startVertex = static_cast<size_t>(ps);
        part.vertexCount = static_cast<size_t>(pc);
        parts.push_back(std::move(part));
    }


    for (auto& m : materials) {
        if (!m.texturePath.empty()) m.textureID = LoadTextureFromFile(m.texturePath);
    }
    for (auto& g : materialGroups) {
        for (const auto& m : materials) {
            if (m.name == g.material.name) { g.material.textureID = m.textureID; break; }
        }
    }

    BuildArmRig();
    BuildLegRig();

    return true;
}

GLuint OBJModel::LoadTextureFromFile(const std::string& filename) {
    int width, height, channels;

    stbi_set_flip_vertically_on_load(1);

    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &channels, 4);

    if (!data) {
        LOG_ERROR(std::format("Cannot load texture: {}", filename));
        return 0;
    }

    stbi_set_flip_vertically_on_load(0);

    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(data);

    return textureID;
}
bool OBJModel::LoadMTL(const std::string& filename) {
    std::ifstream file(filename);

    if (!file.is_open()) {
        LOG_ERROR(std::format("Cannot open MTL: {}", filename));
        return false;
    }

    std::string directory;
    size_t slash = filename.find_last_of("/\\");

    if (slash != std::string::npos)
        directory = filename.substr(0, slash + 1);

    Material* current = nullptr;
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream ss(line);

        std::string type;
        ss >> type;

        if (type.empty() || type[0] == '#')
            continue;

        if (type == "newmtl") {
            std::string name;
            ss >> name;

            materials.push_back({});
            materials.back().name = name;
            current = &materials.back();
        }
        else if (!current)  continue;
        else if (type == "Ka") {
            ss >> current->Ka[0] >> current->Ka[1] >> current->Ka[2];
        }
        else if (type == "Kd") {
            ss >> current->Kd[0] >> current->Kd[1] >> current->Kd[2];
        }
        else if (type == "Ks") {
            ss >> current->Ks[0] >> current->Ks[1] >> current->Ks[2];
        }
        else if (type == "Ns") ss >> current->Ns;
        else if (type == "d") ss >> current->d;
        else if (type == "Tr") {
            float transparency;
            ss >> transparency;
            current->d = 1.0f - transparency;
        }
        else if (type == "map_Kd") {
            std::string textureFile;
            std::getline(ss >> std::ws, textureFile);

            if (!textureFile.empty()) {
                current->texturePath = directory + textureFile;
                current->textureID = LoadTextureFromFile(current->texturePath);
            }
        }
    }

    return true;
}
bool OBJModel::LoadOBJ(const std::string& filename, float scale) {
    vertices.clear();
    materials.clear();
    materialGroups.clear();
    parts.clear();

    this->scale = scale;

    const std::string cachePath = filename + ".cache";
    std::string mtlPath;

    if (LoadFromCache(filename, cachePath)) {
        LOG_INFO(std::format("Model loaded from cache: {} | Vertices: {}", filename, vertices.size()));
        return true;
    }

    std::string directory;

    size_t slash = filename.find_last_of("/\\");

    if (slash != std::string::npos)
        directory = filename.substr(0, slash + 1);

    std::ifstream file(filename);

    if (!file.is_open()) {
        LOG_ERROR(std::format("Cannot open: {}", filename));

        return false;
    }

    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> texcoords;

    const auto fileSize = std::filesystem::file_size(filename);

    const size_t estimatedFloats = static_cast<size_t>(fileSize / 4);

    positions.reserve(estimatedFloats / 2);
    normals.reserve(estimatedFloats / 4);
    texcoords.reserve(estimatedFloats / 4);

    vertices.reserve(fileSize / 4);
    materialGroups.reserve(32);
    materials.reserve(32);

    std::vector<std::pair<std::string, size_t>> partStarts;

    std::string line;

    while (std::getline(file, line)) {
        std::stringstream ss(line);

        std::string type;
        ss >> type;

        if (type == "v") {
            float x, y, z;

            ss >> x >> y >> z;

            positions.push_back(x);
            positions.push_back(y);
            positions.push_back(z);
        }
        else if (type == "vt") {
            float u, v;

            ss >> u >> v;

            texcoords.push_back(u);
            texcoords.push_back(v);
        }
        else if (type == "vn") {
            float x, y, z;

            ss >> x >> y >> z;

            normals.push_back(x);
            normals.push_back(y);
            normals.push_back(z);
        }
        else if (type == "o" || type == "g") {
            std::string objName;
            std::getline(ss >> std::ws, objName);

            partStarts.emplace_back(objName, vertices.size());
        }

        else if (type == "mtllib") {
            std::string mtlFile;
            ss >> mtlFile;

            mtlPath = directory + mtlFile;
            LoadMTL(mtlPath);
        }
        else if (type == "usemtl") {
            std::string materialName;
            ss >> materialName;

            MaterialGroup group;

            group.material.name = materialName;
            group.startVertex = vertices.size();

            materialGroups.push_back(group);
        }
        else if (type == "f") {
            std::vector<std::string> face;
            std::string value;

            while (ss >> value) face.push_back(value);

            if (face.size() < 3) continue;

            auto ParseVertex = [&](const std::string& str) {
                Vertex v{};

                int p = 0;
                int t = 0;
                int n = 0;

                if (str.find('/') == std::string::npos) {

                    sscanf_s(str.c_str(), "%d", &p);

                    p--;

                    v.x = positions[p * 3 + 0];
                    v.y = positions[p * 3 + 1];
                    v.z = positions[p * 3 + 2];

                    v.u = 0.0f;
                    v.v = 0.0f;

                    v.nx = 0.0f;
                    v.ny = 1.0f;
                    v.nz = 0.0f;
                }

                else if (str.find("//") != std::string::npos) {

                    sscanf_s(str.c_str(), "%d//%d", &p, &n);

                    p--;
                    n--;

                    v.x = positions[p * 3 + 0];
                    v.y = positions[p * 3 + 1];
                    v.z = positions[p * 3 + 2];

                    v.u = 0.0f;
                    v.v = 0.0f;

                    v.nx = normals[n * 3 + 0];
                    v.ny = normals[n * 3 + 1];
                    v.nz = normals[n * 3 + 2];
                }
                else {

                    sscanf_s(str.c_str(), "%d/%d/%d", &p, &t, &n);

                    p--; t--; n--;

                    v.x = positions[p * 3 + 0];
                    v.y = positions[p * 3 + 1];
                    v.z = positions[p * 3 + 2];

                    v.u = texcoords[t * 2 + 0];
                    v.v = texcoords[t * 2 + 1];

                    v.nx = normals[n * 3 + 0];
                    v.ny = normals[n * 3 + 1];
                    v.nz = normals[n * 3 + 2];
                }

                return v;
                };

            vertices.push_back(ParseVertex(face[0]));
            vertices.push_back(ParseVertex(face[1]));
            vertices.push_back(ParseVertex(face[2]));

            for (size_t i = 3; i < face.size(); i++) {
                vertices.push_back(ParseVertex(face[0]));
                vertices.push_back(ParseVertex(face[i - 1]));
                vertices.push_back(ParseVertex(face[i]));
            }
        }
    }

    for (auto& group : materialGroups) {
        for (const auto& material : materials) {
            if (material.name == group.material.name) {
                group.material = material;
                break;
            }
        }
    }
    if (materialGroups.empty() && !vertices.empty()) {
        MaterialGroup group;

        group.startVertex = 0;
        group.vertexCount = vertices.size();

        materialGroups.push_back(group);
    }

    for (size_t i = 0; i < materialGroups.size(); i++) {
        if (i + 1 < materialGroups.size()) {
            materialGroups[i].vertexCount = materialGroups[i + 1].startVertex -
                materialGroups[i].startVertex;
        }
        else {
            materialGroups[i].vertexCount = vertices.size() -
                materialGroups[i].startVertex;
        }
    }

    for (size_t i = 0; i < partStarts.size(); i++) {
        const size_t begin = partStarts[i].second;
        const size_t end = (i + 1 < partStarts.size()) ? partStarts[i + 1].second
            : vertices.size();

        if (begin >= end) continue;

        ObjPart part;
        part.name = partStarts[i].first;
        part.bounds.min = { vertices[begin].x, vertices[begin].y, vertices[begin].z };
        part.bounds.max = part.bounds.min;
        part.startVertex = begin;
        part.vertexCount = end - begin;

        for (size_t k = begin; k < end; k++) {
            const Vertex& v = vertices[k];

            part.bounds.min = { std::min(part.bounds.min.x, v.x),
                                std::min(part.bounds.min.y, v.y),
                                std::min(part.bounds.min.z, v.z) };

            part.bounds.max = { std::max(part.bounds.max.x, v.x),
                                std::max(part.bounds.max.y, v.y),
                                std::max(part.bounds.max.z, v.z) };
        }

        parts.push_back(std::move(part));
    }

    bounds.min = { vertices[0].x, vertices[0].y, vertices[0].z };
    bounds.max = { vertices[0].x, vertices[0].y, vertices[0].z };

    for (const auto& v : vertices) {
        bounds.min = { std::min(bounds.min.x, v.x),
                       std::min(bounds.min.y, v.y),
                       std::min(bounds.min.z, v.z) };


        bounds.max = { std::max(bounds.max.x, v.x),
                       std::max(bounds.max.y, v.y),
                       std::max(bounds.max.z, v.z)
        };
    }

    BuildArmRig();
    BuildLegRig();
    if (!SaveCache(filename, cachePath, mtlPath)) LOG_WARN(std::format("Cannot write cache: {}", cachePath));

    LOG_INFO(std::format("Model loaded: {} | Vertices: {}", filename, vertices.size()));

    return true;
}
void OBJModel::CreateVBO() {
    if (vertices.empty()) return;

    glGenBuffers(1, &vbo);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
void OBJModel::BuildLegRig() {
    legRig.clear();

    auto find = [&](const std::string& n) -> const ObjPart* { for (const auto& p : parts) if (p.name == n) return &p;
    return nullptr;
        };

    for (const char* side : { "_l", "_r" }) {
        const ObjPart* leg = find(std::string("pants_leg") + side);
        if (!leg) continue;

        const float px = (leg->bounds.min.x + leg->bounds.max.x) * 0.5f;
        const float py = leg->bounds.max.y;
        const float pz = (leg->bounds.min.z + leg->bounds.max.z) * 0.5f;
        const float dir = (side[1] == 'l') ? 1.0f : -1.0f;

        const float len = leg->bounds.max.y - leg->bounds.min.y;
        const float ky = leg->bounds.min.y + len * 0.5f;    // высота колена
        const float kh = len * 0.07f;                       // половина зоны сгиба

        for (const char* base : { "pants_leg", "shoe", "sole" }) {
            if (const ObjPart* p = find(std::string(base) + side)) {
                LimbRig r;
                r.start = p->startVertex; r.count = p->vertexCount;
                r.px = px; r.py = py; r.pz = pz; r.side = dir;
                r.ky = ky; r.kz = pz; r.kh = kh;
                legRig.push_back(r);
            }
        }
    }
    std::sort(legRig.begin(), legRig.end(),
        [](const LimbRig& a, const LimbRig& b) { return a.start < b.start; });
}

void OBJModel::SetupArrays() {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertex), (void*)0);
    glEnableClientState(GL_NORMAL_ARRAY);
    glNormalPointer(GL_FLOAT, sizeof(Vertex), (void*)(3 * sizeof(float)));
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), (void*)(6 * sizeof(float)));
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
}

void OBJModel::TeardownArrays() {
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OBJModel::ApplyMaterial(const MaterialGroup& g) {
    GLuint tex = g.material.textureID;
    if (tex == 0) tex = texture;
    glBindTexture(GL_TEXTURE_2D, tex);

    GLfloat ambient[] = { g.material.Ka[0], g.material.Ka[1], g.material.Ka[2], 1.0f };
    GLfloat diffuse[] = { g.material.Kd[0], g.material.Kd[1], g.material.Kd[2], g.material.d };
    GLfloat specular[] = { g.material.Ks[0], g.material.Ks[1], g.material.Ks[2], 1.0f };

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, g.material.Ns);
}

void OBJModel::DrawRange(size_t begin, size_t end, size_t base) {
    for (const auto& g : materialGroups) {
        const size_t b = std::max(begin, g.startVertex);
        const size_t e = std::min(end, g.startVertex + g.vertexCount);
        if (b >= e) continue;
        ApplyMaterial(g);
        glDrawArrays(GL_TRIANGLES, static_cast<GLint>(b - base), static_cast<GLsizei>(e - b));
    }
}

void OBJModel::Draw(svbmath::Vec3 pos, float yaw, float pitch) {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(yaw, 0, 1, 0);
    glRotatef(pitch, 1, 0, 0);
    glScalef(scale, scale, scale);

    SetupArrays();
    DrawRange(0, vertices.size());
    TeardownArrays();

    glPopMatrix();
}
void OBJModel::BuildArmRig() {
    armRig.clear();

    auto find = [&](const std::string& n) -> const ObjPart* {
        for (const auto& p : parts) if (p.name == n) return &p;
        return nullptr;
        };

    for (const char* side : { "_l", "_r" }) {
        const ObjPart* sh = find(std::string("shoulder") + side);
        if (!sh) continue;

        // пивот — центр сустава плеча
        const float px = (sh->bounds.min.x + sh->bounds.max.x) * 0.5f;
        const float py = (sh->bounds.min.y + sh->bounds.max.y) * 0.5f;
        const float pz = (sh->bounds.min.z + sh->bounds.max.z) * 0.5f;
        const float dir = (side[1] == 'l') ? 1.0f : -1.0f;

        for (const char* base : { "sleeve", "shoulder", "elbow", "hand", "thumb" }) {
            if (const ObjPart* p = find(std::string(base) + side)) {
                LimbRig r;
                r.start = p->startVertex; r.count = p->vertexCount;
                r.px = px; r.py = py; r.pz = pz; r.side = dir;
                r.ky = r.kz = r.kh = 0.0f;   // для рук сгиб не используется
                armRig.push_back(r);
            }
        }
    }
    std::sort(armRig.begin(), armRig.end(),
        [](const LimbRig& a, const LimbRig& b) { return a.start < b.start; });
}
void OBJModel::DrawWalking(svbmath::Vec3 pos, float yaw, float pitch,
    float walkPhase, float intensity, float swingDeg, bool raiseArms) {
    if (legRig.empty()) { Draw(pos, yaw, pitch); return; }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(yaw, 0, 1, 0);
    glRotatef(pitch, 1, 0, 0);
    glScalef(scale, scale, scale);

    SetupArrays();

    const float swing = std::sin(walkPhase) * swingDeg * intensity;
    const float kneeDeg = 60.0f;      // макс. сгиб при переносе ноги
    const float kneeBaseDeg = 5.0f;   // лёгкий постоянный сгиб при ходьбе
    const float degToRad = 3.14159265f / 180.0f;

    auto setPointers = [](const char* base) {
        glVertexPointer(3, GL_FLOAT, sizeof(Vertex), base);
        glNormalPointer(GL_FLOAT, sizeof(Vertex), base + 3 * sizeof(float));
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), base + 6 * sizeof(float));
        };
    size_t cursor = 0;

    for (const auto& leg : legRig) {
        DrawRange(cursor, leg.start);

        // колено согнуто, пока нога идёт вперёд (у левой и правой по очереди)
        const float lift = std::max(0.0f, leg.side * std::cos(walkPhase));
        const float knee = (kneeBaseDeg + kneeDeg * lift) * intensity * degToRad;

        BendKnee(vertices.data() + leg.start, leg.count, leg.ky, leg.kz, leg.kh, knee, skinned);

        // согнутые вершины рисуем из обычной памяти, исходный VBO не меняется
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        setPointers(reinterpret_cast<const char*>(skinned.data()));

        glPushMatrix();
        glTranslatef(leg.px, leg.py, leg.pz);
        glRotatef(-leg.side * swing, 1, 0, 0);
        glTranslatef(-leg.px, -leg.py, -leg.pz);
        DrawRange(leg.start, leg.start + leg.count, leg.start);
        glPopMatrix();

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        setPointers(nullptr);

        cursor = leg.start + leg.count;
    }
    if (!raiseArms || armRig.empty()) {
        DrawRange(cursor, vertices.size());      
    }
    else {
        for (const auto& arm : armRig) {
            DrawRange(cursor, arm.start);

            glPushMatrix();
            glTranslatef(arm.px, arm.py, arm.pz);
            glRotatef(-90.0f, 1, 0, 0);          
            glTranslatef(-arm.px, -arm.py, -arm.pz);
            DrawRange(arm.start, arm.start + arm.count);
            glPopMatrix();

            cursor = arm.start + arm.count;
        }
        DrawRange(cursor, vertices.size());
    }

    TeardownArrays();
    glPopMatrix();
}
OBJModel::~OBJModel() {
    if (vbo) glDeleteBuffers(1, &vbo);

    if (texture)glDeleteTextures(1, &texture);

    for (auto& material : materials) {
        if (material.textureID) {
            glDeleteTextures(1, &material.textureID);
            material.textureID = 0;
        }
    }
}
bool OBJModel::LoadTexture(const std::string& filename) {
    int width;
    int height;
    int channels;

    stbi_set_flip_vertically_on_load(1);

    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &channels, 4);

    if (!data) {
        LOG_ERROR(std::format("Cannot load texture: {}", filename));

        return false;
    }

    stbi_set_flip_vertically_on_load(0);

    glGenTextures(1, &texture);

    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(data);

    return true;
}
