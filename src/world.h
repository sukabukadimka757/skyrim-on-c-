#pragma once
#include "raylib.h"
#include "raymath.h"
#include "shaders.h"
#include <cmath>
#include <vector>
#include <algorithm>

constexpr float WORLD_SIZE = 240.0f;
constexpr int TERRAIN_GRID = 128;

// Детерминированный шум для гор, долин, дорог и реки
inline float Hash2D(int x, int z) {
    int n = x * 374761393 + z * 668265263;
    n = (n ^ (n >> 13)) * 1274126177;
    return ((n ^ (n >> 16)) & 0x7fffffff) / 2147483647.0f;
}

inline float SmoothNoise(float x, float z) {
    int ix = (int)std::floor(x);
    int iz = (int)std::floor(z);
    float fx = x - ix;
    float fz = z - iz;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    float a = Hash2D(ix, iz);
    float b = Hash2D(ix + 1, iz);
    float c = Hash2D(ix, iz + 1);
    float d = Hash2D(ix + 1, iz + 1);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fz;
}

inline float GetTerrainHeight(float x, float z) {
    float h = 0.0f;
    h += SmoothNoise(x * 0.018f + 10.0f, z * 0.018f + 10.0f) * 14.0f;
    h += SmoothNoise(x * 0.055f + 3.0f, z * 0.055f - 7.0f) * 3.8f;
    h += SmoothNoise(x * 0.14f, z * 0.14f) * 0.7f;

    // Площадка для деревни Морозный Предел (-45, 40)
    float dTown = std::hypot(x + 45.0f, z - 40.0f);
    if (dTown < 28.0f) {
        float t = std::clamp((dTown - 14.0f) / 14.0f, 0.0f, 1.0f);
        h = Lerp(4.2f, h, t * t * (3.0f - 2.0f * t));
    }

    // Площадка лагеря бандитов (35, 30)
    float dCamp = std::hypot(x - 35.0f, z - 30.0f);
    if (dCamp < 18.0f) {
        float t = std::clamp((dCamp - 9.0f) / 9.0f, 0.0f, 1.0f);
        h = Lerp(6.5f, h, t);
    }

    // Курган Ветров (42, -45)
    float dBarrow = std::hypot(x - 42.0f, z + 45.0f);
    if (dBarrow < 20.0f) {
        float t = std::clamp((dBarrow - 10.0f) / 10.0f, 0.0f, 1.0f);
        h = Lerp(11.0f, h, t);
    }

    // Высокий Пик Дракона (-55, -55)
    float dPeak = std::hypot(x + 55.0f, z + 55.0f);
    if (dPeak < 42.0f) {
        float mountain = (1.0f - dPeak / 42.0f);
        float peakH = 18.0f * mountain * mountain;
        if (dPeak < 12.0f) peakH = 15.5f; // Плато для битвы с драконом
        h = std::max(h, 4.0f + peakH);
    }

    // Замерзшая река по центру
    float riverX = std::sin(z * 0.035f) * 14.0f - 2.0f;
    float dRiver = std::abs(x - riverX);
    if (dRiver < 8.5f && z > -25.0f) {
        float t = std::clamp((dRiver - 3.5f) / 5.0f, 0.0f, 1.0f);
        h = Lerp(2.2f, h, t);
    }

    // Горная гряда по краям карты
    float edge = std::max(std::abs(x), std::abs(z));
    if (edge > WORLD_SIZE * 0.43f) {
        float e = (edge - WORLD_SIZE * 0.43f) / (WORLD_SIZE * 0.07f);
        h += e * e * 22.0f;
    }

    return h;
}

inline Vector3 GetTerrainNormal(float x, float z) {
    float e = 0.6f;
    float hL = GetTerrainHeight(x - e, z);
    float hR = GetTerrainHeight(x + e, z);
    float hD = GetTerrainHeight(x, z - e);
    float hU = GetTerrainHeight(x, z + e);
    return Vector3Normalize({ hL - hR, 2.0f * e, hD - hU });
}

struct Resources {
    Shader depthShader{};
    Shader lightShader{};
    RenderTexture2D shadowMap{};
    Font font{};

    // Локации юниформов
    int locDepthLightVP = -1;
    int locLightVP = -1;
    int locViewPos = -1;
    int locLightDir = -1;
    int locLightColor = -1;
    int locAmbientColor = -1;
    int locFogColor = -1;
    int locFogDensity = -1;
    int locPointCount = -1;
    int locPointPos = -1;
    int locPointColor = -1;

    // Процедурные текстуры
    Texture2D texTerrain{};
    Texture2D texStone{};
    Texture2D texWood{};
    Texture2D texBark{};
    Texture2D texPine{};
    Texture2D texMetal{};
    Texture2D texRune{};

    // Базовые модели с наложенными текстурами
    Model modTerrain{};
    Model modCubeStone{};
    Model modCubeWood{};
    Model modCubeMetal{};
    Model modCubeRune{};
    Model modCylStone{};
    Model modCylBark{};
    Model modConePine{};
    Model modSphereMetal{};
};

inline Texture2D MakeNoiseTexture(int w, int h, Color c1, Color c2, float scale, bool bricks = false) {
    Image img = GenImageColor(w, h, c1);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float n = SmoothNoise(x * scale, y * scale) * 0.7f +
                      SmoothNoise(x * scale * 2.5f, y * scale * 2.5f) * 0.3f;
            if (bricks) {
                int row = y / 16;
                int bx = (x + (row % 2) * 16) % 32;
                int by = y % 16;
                if (bx < 2 || by < 2) n *= 0.35f;
            }
            Color c = {
                (unsigned char)Lerp((float)c1.r, (float)c2.r, n),
                (unsigned char)Lerp((float)c1.g, (float)c2.g, n),
                (unsigned char)Lerp((float)c1.b, (float)c2.b, n),
                255
            };
            ImageDrawPixel(&img, x, y, c);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    UnloadImage(img);
    return tex;
}

inline Texture2D MakeTerrainTexture(int size) {
    Image img = GenImageColor(size, size, DARKGREEN);
    for (int py = 0; py < size; ++py) {
        for (int px = 0; px < size; ++px) {
            float u = (float)px / (float)(size - 1);
            float v = (float)py / (float)(size - 1);
            float wx = (u - 0.5f) * WORLD_SIZE;
            float wz = (v - 0.5f) * WORLD_SIZE;
            float h = GetTerrainHeight(wx, wz);
            Vector3 nrm = GetTerrainNormal(wx, wz);
            float slope = 1.0f - nrm.y;
            float detail = SmoothNoise(wx * 0.45f, wz * 0.45f);

            Color col = { 74, 92, 62, 255 }; // Северная трава
            if (h < 2.65f) {
                col = { 130, 172, 196, 255 }; // Замерзшая река
            } else if (slope > 0.24f) {
                col = { 98, 102, 108, 255 }; // Скалы
            } else if (h > 10.8f + detail * 1.6f) {
                col = { 226, 234, 242, 255 }; // Снег на вершинах
            } else if (h > 7.8f) {
                float t = std::clamp((h - 7.8f) / 3.0f, 0.0f, 1.0f);
                col = {
                    (unsigned char)Lerp(95.0f, 215.0f, t),
                    (unsigned char)Lerp(102.0f, 224.0f, t),
                    (unsigned char)Lerp(82.0f, 234.0f, t),
                    255
                };
            }

            // Грязевая тропа от деревни (-45,40) к лагерю (35,30) и кургану (42,-45)
            auto distSeg = [](Vector2 p, Vector2 a, Vector2 b) {
                Vector2 ab = Vector2Subtract(b, a);
                float t = std::clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) /
                                     std::max(Vector2LengthSqr(ab), 0.001f), 0.0f, 1.0f);
                return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
            };
            float dRoad = std::min(
                distSeg({wx, wz}, {-45.0f, 40.0f}, {35.0f, 30.0f}),
                distSeg({wx, wz}, {35.0f, 30.0f}, {42.0f, -45.0f})
            );
            if (dRoad < 3.0f && h > 2.7f) {
                float rt = 1.0f - dRoad / 3.0f;
                col.r = (unsigned char)Lerp((float)col.r, 118.0f, rt * 0.75f);
                col.g = (unsigned char)Lerp((float)col.g, 104.0f, rt * 0.75f);
                col.b = (unsigned char)Lerp((float)col.b, 84.0f, rt * 0.75f);
            }

            // Легкий шум зернистости
            int delta = (int)((detail - 0.5f) * 26.0f);
            col.r = (unsigned char)std::clamp((int)col.r + delta, 0, 255);
            col.g = (unsigned char)std::clamp((int)col.g + delta, 0, 255);
            col.b = (unsigned char)std::clamp((int)col.b + delta, 0, 255);
            ImageDrawPixel(&img, px, py, col);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    UnloadImage(img);
    return tex;
}

inline Mesh GenTerrainMesh() {
    Mesh mesh = { 0 };
    int vCount = TERRAIN_GRID * TERRAIN_GRID;
    int tCount = (TERRAIN_GRID - 1) * (TERRAIN_GRID - 1) * 2;
    mesh.vertexCount = vCount;
    mesh.triangleCount = tCount;

    mesh.vertices  = (float*)MemAlloc(vCount * 3 * sizeof(float));
    mesh.normals   = (float*)MemAlloc(vCount * 3 * sizeof(float));
    mesh.texcoords = (float*)MemAlloc(vCount * 2 * sizeof(float));
    mesh.indices   = (unsigned short*)MemAlloc(tCount * 3 * sizeof(unsigned short));

    for (int z = 0; z < TERRAIN_GRID; ++z) {
        for (int x = 0; x < TERRAIN_GRID; ++x) {
            int idx = z * TERRAIN_GRID + x;
            float u = (float)x / (float)(TERRAIN_GRID - 1);
            float v = (float)z / (float)(TERRAIN_GRID - 1);
            float wx = (u - 0.5f) * WORLD_SIZE;
            float wz = (v - 0.5f) * WORLD_SIZE;
            float wy = GetTerrainHeight(wx, wz);
            Vector3 nrm = GetTerrainNormal(wx, wz);

            mesh.vertices[idx * 3 + 0] = wx;
            mesh.vertices[idx * 3 + 1] = wy;
            mesh.vertices[idx * 3 + 2] = wz;

            mesh.normals[idx * 3 + 0] = nrm.x;
            mesh.normals[idx * 3 + 1] = nrm.y;
            mesh.normals[idx * 3 + 2] = nrm.z;

            mesh.texcoords[idx * 2 + 0] = u;
            mesh.texcoords[idx * 2 + 1] = v;
        }
    }

    int k = 0;
    for (int z = 0; z < TERRAIN_GRID - 1; ++z) {
        for (int x = 0; x < TERRAIN_GRID - 1; ++x) {
            unsigned short tl = (unsigned short)(z * TERRAIN_GRID + x);
            unsigned short tr = (unsigned short)(tl + 1);
            unsigned short bl = (unsigned short)(tl + TERRAIN_GRID);
            unsigned short br = (unsigned short)(bl + 1);

            mesh.indices[k++] = tl;
            mesh.indices[k++] = bl;
            mesh.indices[k++] = tr;
            mesh.indices[k++] = tr;
            mesh.indices[k++] = bl;
            mesh.indices[k++] = br;
        }
    }

    UploadMesh(&mesh, false);
    return mesh;
}

inline Font LoadCyrillicFont() {
    std::vector<int> cps;
    for (int i = 32; i <= 126; ++i) cps.push_back(i);
    for (int i = 0x0400; i <= 0x04FF; ++i) cps.push_back(i);
    cps.push_back(0x2014); // em-dash

    const char* paths[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };
    for (const char* p : paths) {
        if (FileExists(p)) {
            Font f = LoadFontEx(p, 28, cps.data(), (int)cps.size());
            SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
            return f;
        }
    }
    return GetFontDefault();
}

inline Resources InitResources() {
    Resources r{};
    r.font = LoadCyrillicFont();

    r.depthShader = LoadShaderFromMemory(DEPTH_VS, DEPTH_FS);
    r.depthShader.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(r.depthShader, "matModel");
    r.locDepthLightVP = GetShaderLocation(r.depthShader, "lightVP");

    r.lightShader = LoadShaderFromMemory(LIGHT_VS, LIGHT_FS);
    r.lightShader.locs[SHADER_LOC_MATRIX_MODEL]  = GetShaderLocation(r.lightShader, "matModel");
    r.lightShader.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(r.lightShader, "matNormal");
    r.lightShader.locs[SHADER_LOC_MAP_SPECULAR]  = GetShaderLocation(r.lightShader, "shadowMap");

    r.locLightVP      = GetShaderLocation(r.lightShader, "lightVP");
    r.locViewPos      = GetShaderLocation(r.lightShader, "viewPos");
    r.locLightDir     = GetShaderLocation(r.lightShader, "lightDir");
    r.locLightColor   = GetShaderLocation(r.lightShader, "lightColor");
    r.locAmbientColor = GetShaderLocation(r.lightShader, "ambientColor");
    r.locFogColor     = GetShaderLocation(r.lightShader, "fogColor");
    r.locFogDensity   = GetShaderLocation(r.lightShader, "fogDensity");
    r.locPointCount   = GetShaderLocation(r.lightShader, "pointCount");
    r.locPointPos     = GetShaderLocation(r.lightShader, "pointPos");
    if (r.locPointPos == -1) r.locPointPos = GetShaderLocation(r.lightShader, "pointPos[0]");
    r.locPointColor   = GetShaderLocation(r.lightShader, "pointColor");
    if (r.locPointColor == -1) r.locPointColor = GetShaderLocation(r.lightShader, "pointColor[0]");

    r.shadowMap = LoadRenderTexture(2048, 2048);
    SetTextureFilter(r.shadowMap.texture, TEXTURE_FILTER_POINT);
    SetTextureWrap(r.shadowMap.texture, TEXTURE_WRAP_CLAMP);

    r.texTerrain = MakeTerrainTexture(512);
    r.texStone   = MakeNoiseTexture(128, 128, {92, 95, 102, 255}, {148, 152, 158, 255}, 0.14f, true);
    r.texWood    = MakeNoiseTexture(128, 128, {92, 60, 38, 255}, {138, 96, 62, 255}, 0.08f, false);
    r.texBark    = MakeNoiseTexture(64, 64, {56, 38, 26, 255}, {92, 68, 48, 255}, 0.22f, false);
    r.texPine    = MakeNoiseTexture(64, 64, {26, 62, 42, 255}, {165, 195, 185, 255}, 0.18f, false);
    r.texMetal   = MakeNoiseTexture(64, 64, {120, 126, 136, 255}, {210, 218, 228, 255}, 0.12f, false);
    r.texRune    = MakeNoiseTexture(64, 64, {45, 72, 92, 255}, {120, 230, 255, 255}, 0.2f, true);

    auto setupModel = [&](Mesh m, Texture2D tex) {
        Model mod = LoadModelFromMesh(m);
        mod.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
        mod.materials[0].shader = r.lightShader;
        return mod;
    };

    r.modTerrain     = setupModel(GenTerrainMesh(), r.texTerrain);
    r.modCubeStone   = setupModel(GenMeshCube(1.0f, 1.0f, 1.0f), r.texStone);
    r.modCubeWood    = setupModel(GenMeshCube(1.0f, 1.0f, 1.0f), r.texWood);
    r.modCubeMetal   = setupModel(GenMeshCube(1.0f, 1.0f, 1.0f), r.texMetal);
    r.modCubeRune    = setupModel(GenMeshCube(1.0f, 1.0f, 1.0f), r.texRune);
    r.modCylStone    = setupModel(GenMeshCylinder(0.5f, 1.0f, 16), r.texStone);
    r.modCylBark     = setupModel(GenMeshCylinder(0.5f, 1.0f, 10), r.texBark);
    r.modConePine    = setupModel(GenMeshCone(0.5f, 1.0f, 10), r.texPine);
    r.modSphereMetal = setupModel(GenMeshSphere(0.5f, 12, 12), r.texMetal);

    return r;
}

inline void DrawModelPass(Model& m, const Resources& r, Vector3 pos, Vector3 axis, float ang, Vector3 scale, Color tint, bool shadowPass) {
    if (shadowPass) {
        m.materials[0].shader = r.depthShader;
        m.materials[0].maps[MATERIAL_MAP_SPECULAR].texture.id = 0;
        DrawModelEx(m, pos, axis, ang, scale, WHITE);
    } else {
        m.materials[0].shader = r.lightShader;
        m.materials[0].maps[MATERIAL_MAP_SPECULAR].texture = r.shadowMap.texture;
        DrawModelEx(m, pos, axis, ang, scale, tint);
    }
}

// --- Детализированные составные 3D-модели ---

inline void DrawPineTree(Resources& r, Vector3 pos, float s, bool sp) {
    DrawModelPass(r.modCylBark, r, {pos.x, pos.y, pos.z}, {0,1,0}, 0, {0.55f*s, 3.2f*s, 0.55f*s}, WHITE, sp);
    DrawModelPass(r.modConePine, r, {pos.x, pos.y + 2.2f*s, pos.z}, {0,1,0}, 0, {3.8f*s, 3.4f*s, 3.8f*s}, WHITE, sp);
    DrawModelPass(r.modConePine, r, {pos.x, pos.y + 4.0f*s, pos.z}, {0,1,0}, 15, {3.0f*s, 3.0f*s, 3.0f*s}, {235,245,255,255}, sp);
    DrawModelPass(r.modConePine, r, {pos.x, pos.y + 5.6f*s, pos.z}, {0,1,0}, 30, {2.0f*s, 2.5f*s, 2.0f*s}, {245,250,255,255}, sp);
}

inline void DrawNordicHouse(Resources& r, Vector3 pos, float yaw, bool sp) {
    // Каменный фундамент + сруб + двускатная крыша + труба
    DrawModelPass(r.modCubeStone, r, {pos.x, pos.y + 0.6f, pos.z}, {0,1,0}, yaw, {7.6f, 1.4f, 5.6f}, WHITE, sp);
    DrawModelPass(r.modCubeWood,  r, {pos.x, pos.y + 2.7f, pos.z}, {0,1,0}, yaw, {7.0f, 3.0f, 5.0f}, WHITE, sp);
    DrawModelPass(r.modCubeWood,  r, {pos.x, pos.y + 5.0f, pos.z}, {0,1,0}, yaw, {7.8f, 1.8f, 5.8f}, {165, 145, 130, 255}, sp);
    DrawModelPass(r.modCubeStone, r, {pos.x, pos.y + 6.4f, pos.z}, {0,1,0}, yaw, {1.2f, 2.8f, 1.2f}, WHITE, sp);
}

inline void DrawWatchtower(Resources& r, Vector3 pos, bool sp) {
    DrawModelPass(r.modCylStone, r, {pos.x, pos.y - 0.5f, pos.z}, {0,1,0}, 0, {6.5f, 13.0f, 6.5f}, WHITE, sp);
    DrawModelPass(r.modCubeWood, r, {pos.x, pos.y + 12.6f, pos.z}, {0,1,0}, 0, {7.2f, 0.8f, 7.2f}, WHITE, sp);
    for (int i = 0; i < 4; ++i) {
        float a = i * 90.0f * DEG2RAD;
        DrawModelPass(r.modCubeStone, r, {pos.x + std::cos(a)*3.1f, pos.y + 13.6f, pos.z + std::sin(a)*3.1f},
                      {0,1,0}, (float)(i*90), {1.4f, 1.6f, 1.4f}, WHITE, sp);
    }
}

inline void DrawWordWall(Resources& r, Vector3 pos, float yaw, bool sp) {
    DrawModelPass(r.modCubeStone, r, {pos.x, pos.y + 2.8f, pos.z}, {0,1,0}, yaw, {8.5f, 5.6f, 1.4f}, {175,180,190,255}, sp);
    DrawModelPass(r.modCubeRune,  r, {pos.x, pos.y + 3.0f, pos.z}, {0,1,0}, yaw, {6.2f, 3.2f, 1.55f}, {120,235,255,255}, sp);
    DrawModelPass(r.modCubeStone, r, {pos.x - 4.4f, pos.y + 3.2f, pos.z}, {0,1,0}, yaw, {1.6f, 6.5f, 1.8f}, WHITE, sp);
    DrawModelPass(r.modCubeStone, r, {pos.x + 4.4f, pos.y + 3.2f, pos.z}, {0,1,0}, yaw, {1.6f, 6.5f, 1.8f}, WHITE, sp);
}

inline void DrawChestModel(Resources& r, Vector3 pos, float yaw, bool opened, bool sp) {
    DrawModelPass(r.modCubeWood,  r, {pos.x, pos.y + 0.45f, pos.z}, {0,1,0}, yaw, {1.35f, 0.85f, 0.85f}, WHITE, sp);
    DrawModelPass(r.modCubeMetal, r, {pos.x, pos.y + 0.45f, pos.z}, {0,1,0}, yaw, {1.40f, 0.16f, 0.90f}, {90,95,105,255}, sp);
    float lidY = opened ? pos.y + 1.15f : pos.y + 0.96f;
    DrawModelPass(r.modCubeWood,  r, {pos.x, lidY, pos.z}, {0,1,0}, yaw, {1.38f, 0.25f, 0.88f}, {180,150,115,255}, sp);
}

inline void DrawHumanoid(Resources& r, Vector3 pos, float yawDeg, float walkPhase, float swingPhase,
                         Color armorCol, Color skinCol, bool armed, bool sp) {
    float rad = yawDeg * DEG2RAD;
    Vector3 fwd = { std::sin(rad), 0.0f, std::cos(rad) };
    Vector3 right = { std::cos(rad), 0.0f, -std::sin(rad) };
    float legOff = std::sin(walkPhase) * 0.22f;

    // Ноги
    Vector3 lLeg = Vector3Add(pos, Vector3Add(Vector3Scale(right, -0.22f), Vector3Scale(fwd, legOff)));
    Vector3 rLeg = Vector3Add(pos, Vector3Add(Vector3Scale(right,  0.22f), Vector3Scale(fwd, -legOff)));
    DrawModelPass(r.modCubeMetal, r, {lLeg.x, pos.y + 0.55f, lLeg.z}, {0,1,0}, yawDeg, {0.28f, 1.1f, 0.28f}, {70,72,78,255}, sp);
    DrawModelPass(r.modCubeMetal, r, {rLeg.x, pos.y + 0.55f, rLeg.z}, {0,1,0}, yawDeg, {0.28f, 1.1f, 0.28f}, {70,72,78,255}, sp);

    // Торс и наплечники
    DrawModelPass(r.modCubeMetal, r, {pos.x, pos.y + 1.55f, pos.z}, {0,1,0}, yawDeg, {0.72f, 1.05f, 0.42f}, armorCol, sp);
    Vector3 lSh = Vector3Add(pos, Vector3Scale(right, -0.48f));
    Vector3 rSh = Vector3Add(pos, Vector3Scale(right,  0.48f));
    DrawModelPass(r.modSphereMetal, r, {lSh.x, pos.y + 1.95f, lSh.z}, {0,1,0}, yawDeg, {0.38f, 0.38f, 0.38f}, armorCol, sp);
    DrawModelPass(r.modSphereMetal, r, {rSh.x, pos.y + 1.95f, rSh.z}, {0,1,0}, yawDeg, {0.38f, 0.38f, 0.38f}, armorCol, sp);

    // Голова и шлем
    DrawModelPass(r.modSphereMetal, r, {pos.x, pos.y + 2.38f, pos.z}, {0,1,0}, yawDeg, {0.48f, 0.52f, 0.48f}, skinCol, sp);
    DrawModelPass(r.modCylStone,    r, {pos.x, pos.y + 2.46f, pos.z}, {0,1,0}, yawDeg, {0.54f, 0.28f, 0.54f}, {160,166,175,255}, sp);

    // Руки + оружие
    float sw = std::sin(swingPhase * PI) * 0.55f;
    Vector3 rArm = Vector3Add(pos, Vector3Add(Vector3Scale(right, 0.52f), Vector3Scale(fwd, 0.15f + sw)));
    DrawModelPass(r.modCubeMetal, r, {rArm.x, pos.y + 1.45f, rArm.z}, {0,1,0}, yawDeg, {0.22f, 0.85f, 0.22f}, armorCol, sp);
    if (armed) {
        Vector3 wep = Vector3Add(rArm, Vector3Scale(fwd, 0.55f));
        DrawModelPass(r.modCubeMetal, r, {wep.x, pos.y + 1.55f + sw*0.5f, wep.z}, {0,1,0}, yawDeg, {0.1f, 0.14f, 1.35f}, {225,232,240,255}, sp);
    }
}

inline void DrawDragon(Resources& r, Vector3 pos, float yawDeg, float wingPhase, bool sp) {
    float rad = yawDeg * DEG2RAD;
    Vector3 fwd = { std::sin(rad), 0.0f, std::cos(rad) };
    Vector3 right = { std::cos(rad), 0.0f, -std::sin(rad) };
    Color scaleCol = { 135, 168, 198, 255 };
    Color darkCol  = { 72, 92, 118, 255 };

    // Тело
    DrawModelPass(r.modCubeMetal, r, {pos.x, pos.y + 2.6f, pos.z}, {0,1,0}, yawDeg, {2.4f, 2.0f, 5.2f}, scaleCol, sp);
    // Шея и голова с рогами
    Vector3 neck = Vector3Add(pos, Vector3Scale(fwd, 3.3f));
    DrawModelPass(r.modCubeMetal, r, {neck.x, pos.y + 3.6f, neck.z}, {0,1,0}, yawDeg, {1.1f, 1.2f, 2.4f}, darkCol, sp);
    Vector3 head = Vector3Add(pos, Vector3Scale(fwd, 5.0f));
    DrawModelPass(r.modCubeMetal, r, {head.x, pos.y + 4.1f, head.z}, {0,1,0}, yawDeg, {1.4f, 1.1f, 2.0f}, scaleCol, sp);
    // Хвост
    Vector3 tail = Vector3Add(pos, Vector3Scale(fwd, -4.2f));
    DrawModelPass(r.modCubeMetal, r, {tail.x, pos.y + 2.1f, tail.z}, {0,1,0}, yawDeg, {0.9f, 0.8f, 4.2f}, darkCol, sp);
    // Крылья
    float flap = std::sin(wingPhase) * 1.4f;
    Vector3 lWing = Vector3Add(pos, Vector3Scale(right, -4.2f));
    Vector3 rWing = Vector3Add(pos, Vector3Scale(right,  4.2f));
    DrawModelPass(r.modCubeMetal, r, {lWing.x, pos.y + 3.6f + flap, lWing.z}, {0,1,0}, yawDeg, {6.5f, 0.25f, 3.0f}, darkCol, sp);
    DrawModelPass(r.modCubeMetal, r, {rWing.x, pos.y + 3.6f + flap, rWing.z}, {0,1,0}, yawDeg, {6.5f, 0.25f, 3.0f}, darkCol, sp);
}
