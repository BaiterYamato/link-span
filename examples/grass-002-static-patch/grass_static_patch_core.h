#pragma once

#include <cmath>
#include <cstdint>

namespace grass002 {

constexpr int GRID_WIDTH = 5;
constexpr int CANDIDATE_COUNT = GRID_WIDTH * GRID_WIDTH;
constexpr float GRID_SPACING = 42.0f;
constexpr float MIN_FLOOR_NORMAL_Y = 0.70f;

struct Candidate {
    float x;
    float z;
    float scale;
    int16_t yaw;
};

inline uint32_t Mix(uint32_t value) {
    value ^= value >> 16u;
    value *= 0x7FEB352Du;
    value ^= value >> 15u;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16u);
}

inline Candidate MakeCandidate(int index) {
    const int row = index / GRID_WIDTH;
    const int column = index % GRID_WIDTH;
    const uint32_t hash = Mix(static_cast<uint32_t>(index) + 0x47524153u);
    const float jitterX = (static_cast<float>(hash & 0xFFu) / 255.0f - 0.5f) * 16.0f;
    const float jitterZ = (static_cast<float>((hash >> 8u) & 0xFFu) / 255.0f - 0.5f) * 16.0f;
    const float scale = 0.85f + static_cast<float>((hash >> 16u) & 0xFFu) / 255.0f * 0.30f;
    return {
        (static_cast<float>(column) - 2.0f) * GRID_SPACING + jitterX,
        (static_cast<float>(row) - 2.0f) * GRID_SPACING + jitterZ,
        scale,
        static_cast<int16_t>(hash & 0xFFFFu),
    };
}

inline bool SurfaceIsEligible(float normalY, bool submerged) {
    return std::isfinite(normalY) && normalY >= MIN_FLOOR_NORMAL_Y && !submerged;
}

} // namespace grass002
