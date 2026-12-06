#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

#include "grass_bend_field.h"
#include "grass_wind.h"

namespace grassv {

constexpr uint32_t SEED_SCHEMA_VERSION = 2u;
constexpr float CHUNK_SIZE = 192.0f;
constexpr int MAX_ACTIVE_RADIUS = 2;
constexpr int MAX_CACHED_CHUNKS = 32;
constexpr int COVERAGE_TILE_CELLS = 2;
constexpr float COVERAGE_TILE_SIZE = COVERAGE_TILE_CELLS * CHUNK_SIZE;
constexpr float COVERAGE_TILE_BOUND = COVERAGE_TILE_SIZE * 0.70710679f;
constexpr int MAX_COVERAGE_RADIUS = 10;
constexpr int COVERAGE_CACHE_SIDE = 2 * MAX_COVERAGE_RADIUS + 1;
constexpr int COVERAGE_CACHE_TILES = COVERAGE_CACHE_SIDE * COVERAGE_CACHE_SIDE;
constexpr int MAX_COVERAGE_PLANTS_PER_CELL = 40;
constexpr uint16_t COVERAGE_BATCH_TRIANGLES = 1024;
constexpr uint32_t COVERAGE_FRAME_TRIANGLES = 7200;
constexpr int MAX_PLANTS_PER_CHUNK = 168;
constexpr int MAX_MESH_VERTICES = 3072;
constexpr int MAX_MESH_TRIANGLES = 1920;
constexpr uint16_t CONTACT_SIDES = 6;
constexpr uint16_t CONTACT_VERTICES = CONTACT_SIDES + 1;
constexpr float CONTACT_MAX_DISTANCE = 375.0f;
constexpr int MAX_CONTACT_VERTICES = MAX_PLANTS_PER_CHUNK * CONTACT_VERTICES;
constexpr int MAX_CONTACT_TRIANGLES = MAX_PLANTS_PER_CHUNK * CONTACT_SIDES;;
constexpr float MIN_FLOOR_NORMAL_Y = 0.70f;
constexpr int32_t SCENE_BG_ID = 0x7FFF;
constexpr float PATH_HALF_WIDTH = 52.0f;
constexpr float SCATTER_MARGIN = 6.0f;
constexpr float LOD_HYSTERESIS = 48.0f;
// Configuração privada do provider, sem alteração da ABI de render.
constexpr bool BEND_ENABLED = true;
constexpr unsigned BEND_SUBSTEPS = 6; // Tick de gameplay de 20 Hz, solver de 120 Hz.

struct BladeForm {
    float height;
    float halfWidth;
    float lean;
};

constexpr BladeForm MAIN_BLADE{15.5f, 1.65f, 4.4f};
constexpr BladeForm SIDE_BLADE{11.0f, 1.35f, 4.0f};
constexpr BladeForm SHORT_BLADE{8.0f, 1.2f, 3.0f};
constexpr BladeForm UNDERGROWTH_BLADE{6.5f, 1.12f, 4.1f};
constexpr BladeForm DETAIL_FAR_BLADE{11.5f, 1.75f, 3.8f};
constexpr unsigned NEAR_SEGMENTS = 3;
constexpr unsigned MIDDLE_SEGMENTS = 2;
constexpr unsigned FAR_SEGMENTS = 1;
constexpr float FLOWER_RADIUS = 2.5f;

constexpr unsigned BladeVertices(unsigned segments) { return 2 * segments + 1; }
constexpr unsigned BladeTriangles(unsigned segments) { return 2 * segments - 1; }

static_assert(MAX_PLANTS_PER_CHUNK * (BladeVertices(NEAR_SEGMENTS) + 3 * BladeVertices(FAR_SEGMENTS)) <=
              MAX_MESH_VERTICES);
static_assert(MAX_PLANTS_PER_CHUNK * (BladeTriangles(NEAR_SEGMENTS) + 3 * BladeTriangles(FAR_SEGMENTS)) <=
              MAX_MESH_TRIANGLES);
static_assert(MAX_PLANTS_PER_CHUNK * (BladeVertices(NEAR_SEGMENTS) + 2 * BladeVertices(FAR_SEGMENTS) + 5) <= MAX_MESH_VERTICES);
static_assert(MAX_PLANTS_PER_CHUNK * (BladeTriangles(NEAR_SEGMENTS) + 2 * BladeTriangles(FAR_SEGMENTS) + 4) <= MAX_MESH_TRIANGLES);

inline bool IsDrawbridgeStone(float x, float y, float z) {
    const float across = std::abs(x);
    // Limites das faces de pedra da colisão de spot00. O gramado sob a
    // mesma projeção do tabuleiro pode estar em y=0.
    const bool wallTop = across >= 180.0f && across <= 220.0f &&
                         z >= 1080.0f && z <= 1240.0f && std::abs(y - 40.0f) <= 0.4f;
    const bool deck = across <= 180.0f &&
                      z >= 1080.0f && z <= 1170.0f && std::abs(y - 1.0f) <= 0.4f;
    const bool apron = across <= 180.0f &&
                       z >= 1040.0f && z <= 1080.0f && std::abs(y + 20.0f) <= 0.4f;
    const bool access = across <= 180.0f && z >= 360.0f && z < 660.0f &&
                        (std::abs(y) <= 0.4f || (z <= 580.0f && std::abs(y - 1.0f) <= 0.4f));
    const bool gateFloor = across <= 540.0f && z >= -240.0f && z <= 360.0f && std::abs(y) <= 0.4f;
    return wallTop || deck || apron || access || gateFloor;
}

inline float ContactOpacity(float distance) {
    const float fade = std::clamp((CONTACT_MAX_DISTANCE - distance) / 165.0f, 0.0f, 1.0f);
    return fade * fade * (3.0f - 2.0f * fade);
}

inline grass::Vec3 OffsetRoot(grass::Vec3 root, grass::Vec3 normal, float x, float z) {
    return {root.x + x, root.y - (normal.x * x + normal.z * z) / normal.y, root.z + z};
}

struct BladeVertex {
    grass::Blade blade{}; // Coordenadas locais; a raiz também identifica a planta.
    grass::Vec3 sideOffset{};
    float t = 0.0f;
};

inline grass::Vec3 UnitDirection(grass::Vec3 v) {
    const float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (length < 0.001f) return {};
    return {v.x / length, v.y / length, v.z / length};
}

inline float SunsetBacklight(grass::Vec3 sun, grass::Vec3 eyeToGrass) {
    const auto view = UnitDirection(eyeToGrass);
    const float aboveHorizon = std::clamp((sun.y + 0.025f) * 18.0f, 0.0f, 1.0f);
    const float lowSun = std::clamp(1.0f - sun.y / 0.42f, 0.0f, 1.0f);
    const float alignment = std::max(0.0f, sun.x * view.x + sun.y * view.y + sun.z * view.z);
    const float alignmentSquared = alignment * alignment;
    return aboveHorizon * lowSun * alignmentSquared * alignmentSquared;
}

inline grass::Vec3 Cross(grass::Vec3 a, grass::Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// Prepara a rotacao por lamina, preservando as operacoes e casos da 0.9.8.
struct BladeTransform {
    grass::Blade blade{};
    grass::Vec3 tip{}, q{}, axis{};
    float divisor = 1.0f;
    enum class Rotation { Identity, Regular, HalfTurn } rotation = Rotation::Identity;
};
// Geometria de repouso imutavel, preparada na construcao do chunk.
struct BladeRest {
    grass::Blade blade{};
    double x = 0, y = 0, z = 0, length = 0;
    float floatLength = 0;
    grass::Vec3 unit{};
};
inline BladeRest PrepareBladeRest(const grass::Blade& blade) {
    BladeRest rest;
    rest.blade = blade;
    rest.x = double(blade.tip.x) - blade.root.x;
    rest.y = double(blade.tip.y) - blade.root.y;
    rest.z = double(blade.tip.z) - blade.root.z;
    rest.length = std::hypot(rest.x, rest.y, rest.z);
    const grass::Vec3 u{blade.tip.x-blade.root.x, blade.tip.y-blade.root.y, blade.tip.z-blade.root.z};
    rest.floatLength = std::sqrt(u.x*u.x + u.y*u.y + u.z*u.z);
    if (rest.floatLength > 0.00001f)
        rest.unit = {u.x/rest.floatLength, u.y/rest.floatLength, u.z/rest.floatLength};
    return rest;
}
inline BladeTransform PrepareBlade(const BladeRest& rest, grass::Vec2 total) {
    BladeTransform result;
    const auto& blade = rest.blade;
    result.blade = blade;
    // Mesma normalizacao de comprimento em double, sem repetir o comprimento fixo.
    const double dx = rest.x + total.x, dz = rest.z + total.z;
    // Entradas float finitas: seus quadrados cabem em double, inclusive subnormais.
    const double targetLength = std::sqrt(dx*dx + rest.y*rest.y + dz*dz);
    if (targetLength == 0.0) {
        result.tip = {float(blade.root.x + rest.x), float(blade.root.y + rest.y), float(blade.root.z + rest.z)};
    } else {
        const double scale = rest.length / targetLength;
        result.tip = {float(blade.root.x + dx*scale), float(blade.root.y + rest.y*scale),
                      float(blade.root.z + dz*scale)};
    }
    const auto& root = blade.root;
    grass::Vec3 v{result.tip.x-root.x, result.tip.y-root.y, result.tip.z-root.z};
    if (rest.floatLength > 0.00001f) {
        const auto& u = rest.unit;
        v = {v.x/rest.floatLength, v.y/rest.floatLength, v.z/rest.floatLength};
        const float dot = std::clamp(u.x*v.x + u.y*v.y + u.z*v.z, -1.0f, 1.0f);
        if (dot > -0.99999f) {
            result.q = Cross(u, v);
            result.divisor = 1.0f + dot;
            result.rotation = BladeTransform::Rotation::Regular;
        } else {
            auto axis = Cross(u, std::abs(u.x) < 0.9f ? grass::Vec3{1,0,0} : grass::Vec3{0,1,0});
            const float norm = std::sqrt(axis.x*axis.x + axis.y*axis.y + axis.z*axis.z);
            result.axis = {axis.x/norm, axis.y/norm, axis.z/norm};
            result.rotation = BladeTransform::Rotation::HalfTurn;
        }
    }
    return result;
}
inline BladeTransform PrepareBlade(const grass::Blade& blade, grass::Vec2 total) {
    BladeTransform result;
    result.blade = blade;
    result.tip = grass::ApplyToBlade(blade, 1.0f, total);
    const auto& root = blade.root;
    grass::Vec3 u{blade.tip.x-root.x, blade.tip.y-root.y, blade.tip.z-root.z};
    grass::Vec3 v{result.tip.x-root.x, result.tip.y-root.y, result.tip.z-root.z};
    const float length = std::sqrt(u.x*u.x + u.y*u.y + u.z*u.z);
    if (length > 0.00001f) {
        u = {u.x/length, u.y/length, u.z/length};
        v = {v.x/length, v.y/length, v.z/length};
        const float dot = std::clamp(u.x*v.x + u.y*v.y + u.z*v.z, -1.0f, 1.0f);
        if (dot > -0.99999f) {
            result.q = Cross(u, v);
            result.divisor = 1.0f + dot;
            result.rotation = BladeTransform::Rotation::Regular;
        } else {
            auto axis = Cross(u, std::abs(u.x) < 0.9f ? grass::Vec3{1,0,0} : grass::Vec3{0,1,0});
            const float norm = std::sqrt(axis.x*axis.x + axis.y*axis.y + axis.z*axis.z);
            result.axis = {axis.x/norm, axis.y/norm, axis.z/norm};
            result.rotation = BladeTransform::Rotation::HalfTurn;
        }
    }
    return result;
}
inline bool SameBlade(const grass::Blade& a, const grass::Blade& b) {
    return a.root.x == b.root.x && a.root.y == b.root.y && a.root.z == b.root.z &&
           a.tip.x == b.tip.x && a.tip.y == b.tip.y && a.tip.z == b.tip.z;
}
inline grass::Vec3 DeformPreparedVertex(const BladeVertex& meta, const BladeTransform& transform) {
    const auto& root = meta.blade.root;
    if (meta.t == 0.0f)
        return {root.x+meta.sideOffset.x, root.y+meta.sideOffset.y, root.z+meta.sideOffset.z};
    const auto& tip = transform.tip;
    // A ponta sem largura nao precisa interpolar nem rotacionar um vetor zero.
    if (meta.t == 1.0f && meta.sideOffset.x == 0.0f && meta.sideOffset.y == 0.0f && meta.sideOffset.z == 0.0f)
        return tip;
    const grass::Vec3 center{std::lerp(root.x,tip.x,meta.t), std::lerp(root.y,tip.y,meta.t),
                             std::lerp(root.z,tip.z,meta.t)};
    auto side = meta.sideOffset;
    if (transform.rotation == BladeTransform::Rotation::Regular) {
        const auto qs = Cross(transform.q, side);
        const auto qqs = Cross(transform.q, qs);
        side = {side.x+qs.x+qqs.x/transform.divisor, side.y+qs.y+qqs.y/transform.divisor,
                side.z+qs.z+qqs.z/transform.divisor};
    } else if (transform.rotation == BladeTransform::Rotation::HalfTurn) {
        const auto& axis = transform.axis;
        const float projection = axis.x*side.x + axis.y*side.y + axis.z*side.z;
        side = {2.0f*axis.x*projection-side.x, 2.0f*axis.y*projection-side.y,
                2.0f*axis.z*projection-side.z};
    }
    return {center.x+side.x, center.y+side.y, center.z+side.z};
}
inline grass::Vec3 DeformBladeVertex(const BladeVertex& meta, grass::Vec2 total) {
    if (meta.t == 0.0f) return DeformPreparedVertex(meta, {});
    return DeformPreparedVertex(meta, PrepareBlade(meta.blade, total));
}

enum class MaskDecision : uint8_t {
    Allowed,
    Path,
    Structure,
    SparseDensity,
    InvalidCoordinate,
};

enum class SurfaceDecision : uint8_t {
    Eligible,
    MissingFloor,
    InvalidNormal,
    DynamicSurface,
    Submerged,
    TooSteep,
};

struct Preset {
    const char* name;
    uint8_t plantsPerChunk;
    uint8_t activeRadius;
    uint8_t generationInterval;
    float lodNear;
    float lodFar;
    float drawDistance;
    float windStrength;
    uint8_t coverageRadius;
    uint8_t coveragePlantsPerCell;
};

constexpr Preset PRESETS[] = {
    {"low", 40, 1, 2, 220.0f, 440.0f, 1120.0f, 0.55f, 4, 14},
    {"medium", 80, 2, 1, 260.0f, 490.0f, 1920.0f, 0.72f, 6, 24},
    {"high", 144, 2, 1, 310.0f, 540.0f, 2880.0f, 0.90f, 8, 36},
    {"ultra", 168, 2, 1, 360.0f, 590.0f, 3520.0f, 1.05f, 10, 40},
};
constexpr uint8_t PRESET_COUNT = static_cast<uint8_t>(sizeof(PRESETS) / sizeof(PRESETS[0]));

constexpr bool CoveragePresetsFit() {
    for (const auto& preset : PRESETS) {
        if (preset.plantsPerChunk > MAX_PLANTS_PER_CHUNK ||
            preset.coverageRadius > MAX_COVERAGE_RADIUS ||
            preset.coveragePlantsPerCell > MAX_COVERAGE_PLANTS_PER_CELL ||
            preset.coverageRadius * COVERAGE_TILE_SIZE < preset.drawDistance + CHUNK_SIZE)
            return false;
    }
    return true;
}
static_assert(CoveragePresetsFit());

struct Candidate {
    float worldX;
    float worldZ;
    float scale;
    int16_t yaw;
    int32_t chunkX;
    int32_t chunkZ;
    uint8_t colorVariation;
    uint8_t windPhase;
    uint8_t maskRoll;
    uint8_t flowerRoll;
};

struct WindOffset {
    float x;
    float z;
};

constexpr float WIND_REF_SPEED = (40.0f / 255.0f) * grasswind::MaxSpeed;
constexpr float WIND_MAX_SCALE = 2.5f;
// Solicitação XZ antes da normalização de ApplyToBlade, em unidades de mundo.
// Mesmo a subvegetação mínima (6,5 * 0,78; lean 4,1 * 0,78) conserva >60% da
// altura de repouso sob vento isolado; as lâminas nominais de 8/11/15,5 ficam mais eretas.
constexpr float WIND_MAX_OFFSET = 5.0f;

struct SceneWindFrame {
    bool active = false;
    float dirX = 0.0f;
    float dirZ = 0.0f;
    float scale = 0.0f;
    std::array<float, 3> base{};
};

inline SceneWindFrame MakeSceneWindFrame(const grasswind::Scene& scene) {
    SceneWindFrame frame;
    frame.base = grasswind::Base(scene);
    const float speed = std::sqrt(frame.base[0] * frame.base[0] + frame.base[2] * frame.base[2]);
    frame.active = scene.hostWind && speed > 0.0f;
    if (frame.active) {
        frame.dirX = frame.base[0] / speed;
        frame.dirZ = frame.base[2] / speed;
        frame.scale = std::clamp(std::sqrt(speed / WIND_REF_SPEED), 0.0f, WIND_MAX_SCALE);
    }
    return frame;
}

inline uint32_t Mix(uint32_t value) {
    value ^= value >> 16u;
    value *= 0x7FEB352Du;
    value ^= value >> 15u;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16u);
}

inline uint32_t SeedForChunk(uint32_t schemaVersion, int32_t sceneId, int32_t chunkX, int32_t chunkZ) {
    uint32_t seed = Mix(0x47525635u ^ schemaVersion);
    seed = Mix(seed ^ static_cast<uint32_t>(sceneId));
    seed = Mix(seed ^ (static_cast<uint32_t>(chunkX) * 0x9E3779B9u));
    return Mix(seed ^ (static_cast<uint32_t>(chunkZ) * 0x85EBCA6Bu));
}

inline float Unit16(uint32_t value) {
    return static_cast<float>(value & 0xFFFFu) / 65536.0f;
}

inline int32_t ChunkCoordinate(float coordinate) {
    return std::isfinite(coordinate) ? static_cast<int32_t>(std::floor(coordinate / CHUNK_SIZE)) : 0;
}

inline float ChunkOrigin(int32_t coordinate) {
    return static_cast<float>(coordinate) * CHUNK_SIZE;
}

inline float ChunkCenter(int32_t coordinate) {
    return ChunkOrigin(coordinate) + CHUNK_SIZE * 0.5f;
}

inline int32_t CoverageTileCoordinate(float coordinate) {
    return static_cast<int32_t>(std::floor(coordinate / COVERAGE_TILE_SIZE));
}

inline int CoverageTileSlot(int32_t x, int32_t z) {
    const int slotX = (x % COVERAGE_CACHE_SIDE + COVERAGE_CACHE_SIDE) % COVERAGE_CACHE_SIDE;
    const int slotZ = (z % COVERAGE_CACHE_SIDE + COVERAGE_CACHE_SIDE) % COVERAGE_CACHE_SIDE;
    return slotZ * COVERAGE_CACHE_SIDE + slotX;
}

inline float CoverageFade(float distance, float limit) {
    return std::clamp((limit - distance) / (limit * 0.26f), 0.0f, 1.0f);
}

inline bool KeepCoveragePlant(float distance, float limit, uint8_t roll) {
    const float fraction = std::clamp((limit - distance) / (limit * 0.64f), 0.0f, 1.0f);
    return static_cast<float>(roll) < 256.0f * std::lerp(0.38f, 1.0f, fraction);
}

inline bool KeepCoverageSideBlade(float distance, uint8_t roll) {
    const float fraction = std::clamp((1650.0f - distance) / 850.0f, 0.0f, 1.0f);
    return static_cast<float>(roll) < 256.0f * fraction;
}

inline Candidate MakeCandidate(int32_t sceneId, int32_t chunkX, int32_t chunkZ, int localIndex) {
    const uint32_t seed = SeedForChunk(SEED_SCHEMA_VERSION, sceneId, chunkX, chunkZ);
    const uint32_t a = Mix(seed ^ (static_cast<uint32_t>(localIndex) + 1u) * 0x9E3779B9u);
    const uint32_t b = Mix(a ^ 0xA511E9B3u);
    const uint32_t c = Mix(b ^ 0x63D83595u);
    const uint32_t d = Mix(c ^ 0xD1B54A35u);
    constexpr float span = CHUNK_SIZE - SCATTER_MARGIN * 2.0f;
    const float sequence = static_cast<float>(localIndex);
    // Cada prefixo cobre o chunk. A fase por chunk e o jitter escondem a regularidade.
    const float u = Unit16(seed) + sequence * 0.754877666f + 0.065f * Unit16(a);
    const float v = Unit16(Mix(seed)) + sequence * 0.569840296f + 0.065f * Unit16(b);
    return {
        ChunkOrigin(chunkX) + SCATTER_MARGIN + (u - std::floor(u)) * span,
        ChunkOrigin(chunkZ) + SCATTER_MARGIN + (v - std::floor(v)) * span,
        0.78f + Unit16(c) * 0.44f,
        static_cast<int16_t>(b & 0xFFFFu),
        chunkX,
        chunkZ,
        static_cast<uint8_t>((c >> 16u) % 4u),
        static_cast<uint8_t>((a >> 16u) & 0xFFu),
        static_cast<uint8_t>((b >> 24u) & 0xFFu),
        static_cast<uint8_t>((d >> 24u) & 0xFFu),
    };
}

inline float DistanceSquaredToSegment(float px, float pz, float ax, float az, float bx, float bz) {
    const float vx = bx - ax;
    const float vz = bz - az;
    const float lengthSquared = vx * vx + vz * vz;
    if (lengthSquared <= 0.0001f) {
        const float dx = px - ax;
        const float dz = pz - az;
        return dx * dx + dz * dz;
    }
    const float projection = std::clamp(((px - ax) * vx + (pz - az) * vz) / lengthSquared, 0.0f, 1.0f);
    const float dx = px - (ax + projection * vx);
    const float dz = pz - (az + projection * vz);
    return dx * dx + dz * dz;
}

// `paths = false` quando o material do chão já decide (0.9.11): os quatro segmentos retos abaixo não seguem os
// caminhos curvos do campo, e a grama nascia em cima deles (playtest de 12/11).
inline MaskDecision ClassifyMask(float worldX, float worldZ, uint8_t densityRoll, bool paths = true) {
    if (!std::isfinite(worldX) || !std::isfinite(worldZ)) return MaskDecision::InvalidCoordinate;

    constexpr float widthSquared = PATH_HALF_WIDTH * PATH_HALF_WIDTH;
    constexpr float segments[][4] = {
        {-2850.0f, 0.0f, 2850.0f, 0.0f},
        {0.0f, -2650.0f, 0.0f, 2650.0f},
        {-120.0f, -80.0f, 2200.0f, 1780.0f},
        {120.0f, -80.0f, -2200.0f, 1780.0f},
    };
    for (const auto& path : segments) {
        if (paths && DistanceSquaredToSegment(worldX, worldZ, path[0], path[1], path[2], path[3]) <= widthSquared)
            return MaskDecision::Path;
    }

    constexpr float structures[][3] = {
        {0.0f, 0.0f, 170.0f},
        {-2050.0f, 1730.0f, 130.0f},
        {2050.0f, 1730.0f, 130.0f},
        {0.0f, -2460.0f, 120.0f},
    };
    for (const auto& structure : structures) {
        const float dx = worldX - structure[0];
        const float dz = worldZ - structure[1];
        if (dx * dx + dz * dz <= structure[2] * structure[2]) return MaskDecision::Structure;
    }

    const float radiusSquared = worldX * worldX + worldZ * worldZ;
    if (radiusSquared > 2300.0f * 2300.0f && densityRoll >= 176u) return MaskDecision::SparseDensity;
    return MaskDecision::Allowed;
}

inline SurfaceDecision ClassifySurface(bool hit, float normalY, bool submerged, int32_t bgId) {
    if (!hit) return SurfaceDecision::MissingFloor;
    if (!std::isfinite(normalY)) return SurfaceDecision::InvalidNormal;
    if (bgId != SCENE_BG_ID) return SurfaceDecision::DynamicSurface;
    if (submerged) return SurfaceDecision::Submerged;
    if (normalY < MIN_FLOOR_NORMAL_Y) return SurfaceDecision::TooSteep;
    return SurfaceDecision::Eligible;
}

inline bool InActiveRadius(int32_t chunkX, int32_t chunkZ, int32_t anchorX, int32_t anchorZ, int radius) {
    return std::abs(chunkX - anchorX) <= radius && std::abs(chunkZ - anchorZ) <= radius;
}

inline bool IsGameplayState(int32_t gameMode, int32_t fileNum) {
    return gameMode == 0 && fileNum != 0xFF;
}

inline uint8_t SelectLod(float distance, uint8_t previous, const Preset& preset) {
    if (!std::isfinite(distance) || distance < 0.0f) return 2;
    if (previous == 0) return distance > preset.lodNear + LOD_HYSTERESIS ? 1 : 0;
    if (previous == 2) return distance < preset.lodFar - LOD_HYSTERESIS ? 1 : 2;
    if (distance < preset.lodNear - LOD_HYSTERESIS) return 0;
    if (distance > preset.lodFar + LOD_HYSTERESIS) return 2;
    return 1;
}

// 0.9.11: troca de LOD sem salto (playtest de 12/11, "a grama fica mudando o tempo todo enquanto anda"). Cada lâmina
// que a malha seguinte não tem some sozinha, pela distância da raiz dela ao olho, antes do ponto em que o chunk troca
// de malha; e o chunk troca pela distância do ponto dele mais perto do olho. Quando a troca acontece, nenhuma planta
// do chunk ainda mostra o que a outra malha não tem, então não há histerese: a troca não aparece.
enum BladeFadeClass : uint8_t { FADE_KEEP = 0, FADE_NEAR = 1, FADE_FAR = 2 };
constexpr float NEAR_FADE_WIDTH = 130.0f;
constexpr float FAR_FADE_WIDTH = 160.0f;
constexpr float EXTRA_FADE_WIDTH = 160.0f;

inline float SmoothStep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float NearFadeEnd(const Preset& preset) { return preset.lodNear - LOD_HYSTERESIS; }
inline float FarFadeEnd(const Preset& preset) { return preset.lodFar - LOD_HYSTERESIS; }

inline uint8_t SeamlessLod(float nearest, const Preset& preset) {
    if (!std::isfinite(nearest) || nearest < 0.0f) return 2;
    if (nearest < NearFadeEnd(preset)) return 0;
    return nearest < FarFadeEnd(preset) ? 1 : 2;
}

// FADE_NEAR: lâminas só do LOD0 (curta e rasteira). FADE_FAR: lateral e flor, que o LOD2 não tem.
inline float BladeFade(uint8_t fadeClass, float distance, const Preset& preset) {
    if (fadeClass == FADE_NEAR)
        return 1.0f - SmoothStep(NearFadeEnd(preset) - NEAR_FADE_WIDTH, NearFadeEnd(preset), distance);
    if (fadeClass == FADE_FAR)
        return 1.0f - SmoothStep(FarFadeEnd(preset) - FAR_FADE_WIDTH, FarFadeEnd(preset), distance);
    return 1.0f;
}

// Plantas além das que a cobertura distante desenha no mesmo chunk (índice >= coveragePlantsPerCell) crescem com a
// proximidade do jogador e zeram antes da borda da janela de detalhe, que fica sempre além de
// activeRadius * CHUNK_SIZE dele. A janela anda de chunk em chunk; sem isto a densidade pulava onde ela passava.
inline float ExtraGrowth(uint32_t candidateIndex, float playerDistance, const Preset& preset) {
    if (candidateIndex < preset.coveragePlantsPerCell) return 1.0f;
    const float edge = static_cast<float>(preset.activeRadius) * CHUNK_SIZE;
    return 1.0f - SmoothStep(edge - EXTRA_FADE_WIDTH, edge, playerDistance);
}

// Distância XZ do olho ao quadrado do chunk (zero dentro dele). Toda planta do chunk fica a essa distância ou mais.
inline float ChunkNearestDistance(int32_t chunkX, int32_t chunkZ, float eyeX, float eyeZ) {
    const float x0 = ChunkOrigin(chunkX);
    const float z0 = ChunkOrigin(chunkZ);
    const float dx = std::max(std::max(x0 - eyeX, eyeX - (x0 + CHUNK_SIZE)), 0.0f);
    const float dz = std::max(std::max(z0 - eyeZ, eyeZ - (z0 + CHUNK_SIZE)), 0.0f);
    return std::sqrt(dx * dx + dz * dz);
}

// Material do chão = som de passo (SurfaceType.material): 0 terra, 1 areia, 2 pedra, 6 capim alto, 8 grama,
// 9 ponte, 10 madeira, 11 terra fofa. A grama só nasce em 6 e 8 (0.9.11; antes nascia nos caminhos e em muros).
constexpr uint8_t UNKNOWN_FLOOR_MATERIAL = 0xFFu;
constexpr uint8_t MATERIAL_TALL_GRASS = 6u;
constexpr uint8_t MATERIAL_GRASS = 8u;
inline bool GrassMaterial(uint8_t material) { return material == MATERIAL_GRASS || material == MATERIAL_TALL_GRASS; }
// Borda do gramado: cada um dos quatro vizinhos fora da grama tira 0,1375 da escala (0,45 com todos de fora).
inline float EdgeScale(int outsideNeighbors) {
    return 1.0f - 0.1375f * static_cast<float>(std::clamp(outsideNeighbors, 0, 4));
}

inline bool VisibleChunk(float centerX, float centerZ, float eyeX, float eyeZ, float atX, float atZ, float fov,
                         float drawDistance, bool cameraValid, float radius = 0.0f) {
    const float dx = centerX - eyeX;
    const float dz = centerZ - eyeZ;
    const float distanceSquared = dx * dx + dz * dz;
    const float reach = drawDistance + radius;
    if (!std::isfinite(distanceSquared) || distanceSquared > reach * reach) return false;
    if (!cameraValid || distanceSquared <= std::max(1.0f, radius * radius)) return true;
    const float fx = atX - eyeX;
    const float fz = atZ - eyeZ;
    const float forwardLength = std::sqrt(fx * fx + fz * fz);
    const float distance = std::sqrt(distanceSquared);
    if (forwardLength < 0.001f) return true;
    const float dot = (dx * fx + dz * fz) / (distance * forwardLength);
    constexpr float degreesToRadians = 0.017453292519943295f;
    const float halfAngle = std::clamp(fov * 0.5f + 18.0f, 20.0f, 88.0f) * degreesToRadians;
    return dot >= std::cos(halfAngle + std::asin(radius / distance));
}

inline WindOffset ComputeWind(float seconds, float worldX, float worldZ, uint8_t phase, float strength) {
    const float wave = seconds * 1.35f - worldX * 0.013f - worldZ * 0.006f;
    const float flutter = static_cast<float>(phase) * 0.0245436926f + seconds * 2.3f;
    const float gust = strength * (1.5f + 1.15f * std::sin(wave) + 0.3f * std::sin(flutter));
    return {gust, gust * 0.46f};
}

inline WindOffset ComputeSceneWind(const SceneWindFrame& frame, float seconds, float worldX, float worldZ,
                                   uint8_t phase, float strength, float gust) {
    // Chamada direta: fallback idêntico bit a bit, sem teto nem rajada adicional.
    if (!frame.active) return ComputeWind(seconds, worldX, worldZ, phase, strength);
    const float spatialFrequency = std::sqrt(0.013f * 0.013f + 0.006f * 0.006f);
    const float along = worldX * frame.dirX + worldZ * frame.dirZ;
    const float wave = seconds * 1.35f - along * spatialFrequency;
    const float flutter = static_cast<float>(phase) * 0.0245436926f + seconds * 2.3f;
    const float amplitude = strength * (1.5f + 1.15f * std::sin(wave) + 0.3f * std::sin(flutter));
    const float legacyLength = std::sqrt(1.0f + 0.46f * 0.46f);
    const float magnitude = std::clamp(amplitude * legacyLength * frame.scale * gust, 0.0f, WIND_MAX_OFFSET);
    return {frame.dirX * magnitude, frame.dirZ * magnitude};
}

inline bool IsFlower(uint8_t flowerRoll, uint8_t colorVariation) {
    return flowerRoll < static_cast<uint8_t>(7u + colorVariation * 2u);
}

inline int PresetIndex(std::string_view name) {
    for (uint8_t i = 0; i < PRESET_COUNT; ++i) {
        if (name == PRESETS[i].name) return i;
    }
    return -1;
}

} // namespace grassv
