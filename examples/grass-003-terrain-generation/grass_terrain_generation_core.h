#pragma once

#include <cmath>
#include <cstdint>

namespace grass003 {

constexpr uint32_t SEED_SCHEMA_VERSION = 1u;
constexpr float CHUNK_SIZE = 96.0f;
constexpr int PATCH_CHUNK_RADIUS = 1;
constexpr int PATCH_CHUNK_DIAMETER = PATCH_CHUNK_RADIUS * 2 + 1;
constexpr int CANDIDATES_PER_CHUNK = 3;
constexpr int CANDIDATE_COUNT = PATCH_CHUNK_DIAMETER * PATCH_CHUNK_DIAMETER * CANDIDATES_PER_CHUNK;
constexpr int MAX_RENDERED = 25;
constexpr float MIN_FLOOR_NORMAL_Y = 0.70f;
// Valor vivo de BGCHECK_SCENE no layout ce528052. O comentário público de
// oot_world.h ainda menciona 50, mas z64bgcheck.h define 0x7FFF.
constexpr int32_t SCENE_BG_ID = 0x7FFF;
constexpr float PATH_HALF_WIDTH = 18.0f;
constexpr float PATCH_HALF_EXTENT = CHUNK_SIZE * 1.5f;
constexpr float SPARSE_RADIUS = CHUNK_SIZE * 1.10f;
constexpr uint8_t SPARSE_DENSITY_THRESHOLD = 166u; // ~65% de 256 valores.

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
};

enum class MaskDecision : uint8_t {
    Allowed,
    Path,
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

inline uint32_t Mix(uint32_t value) {
    value ^= value >> 16u;
    value *= 0x7FEB352Du;
    value ^= value >> 15u;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16u);
}

inline uint32_t SeedForChunk(uint32_t schemaVersion, int32_t sceneId, int32_t chunkX, int32_t chunkZ) {
    uint32_t seed = Mix(0x47524153u ^ schemaVersion);
    seed = Mix(seed ^ static_cast<uint32_t>(sceneId));
    seed = Mix(seed ^ (static_cast<uint32_t>(chunkX) * 0x9E3779B9u));
    return Mix(seed ^ (static_cast<uint32_t>(chunkZ) * 0x85EBCA6Bu));
}

inline int32_t ChunkCoordinate(float worldCoordinate) {
    if (!std::isfinite(worldCoordinate)) {
        return 0;
    }
    return static_cast<int32_t>(std::floor(worldCoordinate / CHUNK_SIZE));
}

inline float ChunkOrigin(int32_t chunkCoordinate) {
    return static_cast<float>(chunkCoordinate) * CHUNK_SIZE;
}

inline float ChunkCenter(int32_t chunkCoordinate) {
    return ChunkOrigin(chunkCoordinate) + CHUNK_SIZE * 0.5f;
}

inline float Unit16(uint32_t value) {
    return static_cast<float>(value & 0xFFFFu) / 65536.0f;
}

inline Candidate MakeCandidate(int32_t sceneId, int32_t chunkX, int32_t chunkZ, int localIndex) {
    const uint32_t seed = SeedForChunk(SEED_SCHEMA_VERSION, sceneId, chunkX, chunkZ);
    const uint32_t first = Mix(seed ^ (static_cast<uint32_t>(localIndex) + 1u) * 0x9E3779B9u);
    const uint32_t second = Mix(first ^ 0xA511E9B3u);
    const uint32_t third = Mix(second ^ 0x63D83595u);
    constexpr float margin = 10.0f;
    constexpr float span = CHUNK_SIZE - margin * 2.0f;
    return {
        ChunkOrigin(chunkX) + margin + Unit16(first) * span,
        ChunkOrigin(chunkZ) + margin + Unit16(second) * span,
        0.85f + Unit16(third) * 0.30f,
        static_cast<int16_t>(second & 0xFFFFu),
        chunkX,
        chunkZ,
        static_cast<uint8_t>((third >> 16u) % 3u),
        static_cast<uint8_t>((first >> 16u) & 0xFFu),
        static_cast<uint8_t>((second >> 24u) & 0xFFu),
    };
}

inline MaskDecision ClassifyMask(float worldX, float worldZ, float patchCenterX, float patchCenterZ,
                                 uint8_t densityRoll) {
    if (!std::isfinite(worldX) || !std::isfinite(worldZ) || !std::isfinite(patchCenterX) ||
        !std::isfinite(patchCenterZ)) {
        return MaskDecision::InvalidCoordinate;
    }
    const float relativeX = worldX - patchCenterX;
    const float relativeZ = worldZ - patchCenterZ;
    if (std::abs(relativeX) <= PATH_HALF_WIDTH && std::abs(relativeZ) <= PATCH_HALF_EXTENT) {
        return MaskDecision::Path;
    }
    const float distanceSquared = relativeX * relativeX + relativeZ * relativeZ;
    if (distanceSquared > SPARSE_RADIUS * SPARSE_RADIUS && densityRoll >= SPARSE_DENSITY_THRESHOLD) {
        return MaskDecision::SparseDensity;
    }
    return MaskDecision::Allowed;
}

inline SurfaceDecision ClassifySurface(bool hit, float normalY, bool submerged, int32_t bgId) {
    if (!hit) {
        return SurfaceDecision::MissingFloor;
    }
    if (!std::isfinite(normalY)) {
        return SurfaceDecision::InvalidNormal;
    }
    if (bgId != SCENE_BG_ID) {
        return SurfaceDecision::DynamicSurface;
    }
    if (submerged) {
        return SurfaceDecision::Submerged;
    }
    if (normalY < MIN_FLOOR_NORMAL_Y) {
        return SurfaceDecision::TooSteep;
    }
    return SurfaceDecision::Eligible;
}

} // namespace grass003
