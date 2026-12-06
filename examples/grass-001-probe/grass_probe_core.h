#pragma once

#include <cmath>
#include <cstdint>

namespace grass001 {

constexpr uint32_t GENERATOR_VERSION = 1u;
constexpr float MIN_FLOOR_NORMAL_Y = 0.70f;
constexpr float CHUNK_SIZE = 512.0f;

inline uint32_t Mix(uint32_t hash, uint32_t value) {
    hash ^= value;
    hash *= 16777619u;
    hash ^= value >> 16u;
    hash *= 16777619u;
    return hash;
}

inline uint32_t ChunkSeed(int32_t sceneId, int32_t chunkX, int32_t chunkZ,
                          uint32_t generatorVersion = GENERATOR_VERSION) {
    uint32_t hash = 2166136261u;
    hash = Mix(hash, generatorVersion);
    hash = Mix(hash, static_cast<uint32_t>(sceneId));
    hash = Mix(hash, static_cast<uint32_t>(chunkX));
    return Mix(hash, static_cast<uint32_t>(chunkZ));
}

inline int32_t ChunkCoordinate(float worldPosition, float chunkSize = CHUNK_SIZE) {
    return static_cast<int32_t>(std::floor(worldPosition / chunkSize));
}

inline bool SurfaceIsEligible(float normalY, bool submerged) {
    return std::isfinite(normalY) && normalY >= MIN_FLOOR_NORMAL_Y && !submerged;
}

} // namespace grass001
