// Máscara das estradas do Hyrule Field (0.9.12).
//
// O chão das estradas e o da grama têm o mesmo tipo de superfície na colisão, então a estrada só se
// distingue pela textura. A máscara vem de capturas aéreas de dia (grass_road_mask.h, gerado por
// logs/gfx-unify-001/grass-paths/export_mask.py): cada captura guarda a câmera e a máscara no próprio
// espaço de tela. Um ponto do mundo, com a altura real do chão, é projetado na captura de nadir mais
// próximo cujo pixel é válido (fora do HUD e das bordas), sem erro de paralaxe.
#pragma once

#include <cmath>
#include <cstdint>

#include "grass_road_mask.h"

namespace grassv::roads {

enum class RoadSample : uint8_t { Unknown = 0, Grass = 1, Road = 2 };

struct View {
    double eye[3];
    double forward[3];
    double right[3];
    double up[3];
};

inline View MakeView(const CaptureData& capture) {
    View view{};
    double forward[3] = {capture.at[0] - capture.eye[0], capture.at[1] - capture.eye[1],
                         capture.at[2] - capture.eye[2]};
    const double length = std::sqrt(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
    for (double& value : forward) value /= length;
    // right = forward x (0, 1, 0); up = right x forward (como no numpy do exportador).
    double right[3] = {-forward[2], 0.0, forward[0]};
    const double rightLength = std::sqrt(right[0] * right[0] + right[2] * right[2]);
    right[0] /= rightLength;
    right[2] /= rightLength;
    const double up[3] = {right[1] * forward[2] - right[2] * forward[1], right[2] * forward[0] - right[0] * forward[2],
                          right[0] * forward[1] - right[1] * forward[0]};
    for (int i = 0; i < 3; ++i) {
        view.eye[i] = capture.eye[i];
        view.forward[i] = forward[i];
        view.right[i] = right[i];
        view.up[i] = up[i];
    }
    return view;
}

inline const View* Views() {
    static const struct Table {
        View views[CAPTURE_COUNT];
        Table() {
            for (int i = 0; i < CAPTURE_COUNT; ++i) views[i] = MakeView(CAPTURES[i]);
        }
    } table;
    return table.views;
}

inline bool PixelValid(int x, int y) {
    if (x < EDGE || y < EDGE || x >= CAPTURE_WIDTH - EDGE || y >= CAPTURE_HEIGHT - EDGE) return false;
    for (const auto& rect : HUD) {
        if (x >= rect[0] && x < rect[2] && y >= rect[1] && y < rect[3]) return false;
    }
    return true;
}

inline bool Project(const View& view, double x, double y, double z, int& px, int& py) {
    const double d[3] = {x - view.eye[0], y - view.eye[1], z - view.eye[2]};
    const double depth = d[0] * view.forward[0] + d[1] * view.forward[1] + d[2] * view.forward[2];
    if (!(depth > 0.0)) return false;
    const double tanHalf = std::tan(FOVY_DEGREES * 0.5 * 3.14159265358979323846 / 180.0);
    const double aspect = static_cast<double>(CAPTURE_WIDTH) / static_cast<double>(CAPTURE_HEIGHT);
    const double sx = (d[0] * view.right[0] + d[1] * view.right[1] + d[2] * view.right[2]) / (depth * tanHalf * aspect);
    const double sy = (d[0] * view.up[0] + d[1] * view.up[1] + d[2] * view.up[2]) / (depth * tanHalf);
    const double u = (sx * 0.5 + 0.5) * CAPTURE_WIDTH;
    const double v = (0.5 - sy * 0.5) * CAPTURE_HEIGHT;
    if (!(u >= 0.0 && u < CAPTURE_WIDTH && v >= 0.0 && v < CAPTURE_HEIGHT)) return false;
    px = static_cast<int>(std::floor(u));
    py = static_cast<int>(std::floor(v));
    return true;
}

inline bool CellIsRoad(int capture, int px, int py) {
    const int cx = px / CELL;
    const int cy = py / CELL;
    const int row = capture * (MASK_HEIGHT + 1) + cy;
    const uint32_t base = CAPTURES[capture].runOffset;
    for (uint32_t k = ROW_RUNS[row]; k < ROW_RUNS[row + 1]; ++k) {
        const int start = RUNS[2u * (base + k)];
        const int end = RUNS[2u * (base + k) + 1u];
        if (cx < start) return false;
        if (cx < end) return true;
    }
    return false;
}

inline RoadSample Sample(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return RoadSample::Unknown;
    const View* views = Views();
    int best = -1;
    int bestX = 0;
    int bestY = 0;
    double bestDistance = INFINITY;
    for (int i = 0; i < CAPTURE_COUNT; ++i) {
        const double dx = static_cast<double>(x) - views[i].eye[0];
        const double dz = static_cast<double>(z) - views[i].eye[2];
        const double distance = std::sqrt(dx * dx + dz * dz);
        if (!(distance < bestDistance)) continue;
        int px = 0;
        int py = 0;
        if (!Project(views[i], x, y, z, px, py) || !PixelValid(px, py)) continue;
        best = i;
        bestDistance = distance;
        bestX = px;
        bestY = py;
    }
    if (best < 0) return RoadSample::Unknown;
    return CellIsRoad(best, bestX, bestY) ? RoadSample::Road : RoadSample::Grass;
}

// Vizinhança para afinar a grama na beira da estrada: 4 amostras perto e 4 mais longe.
constexpr float EDGE_NEAR = 24.0f;
constexpr float EDGE_FAR = 56.0f;

struct EdgeCount {
    RoadSample center = RoadSample::Unknown;
    int nearRoad = 0;
    int farRoad = 0;
};

inline EdgeCount SampleEdge(float x, float y, float z) {
    EdgeCount count;
    count.center = Sample(x, y, z);
    if (count.center != RoadSample::Grass) return count;
    constexpr float axes[4][2] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
    for (const auto& axis : axes) {
        if (Sample(x + axis[0] * EDGE_NEAR, y, z + axis[1] * EDGE_NEAR) == RoadSample::Road) ++count.nearRoad;
        if (Sample(x + axis[0] * EDGE_FAR, y, z + axis[1] * EDGE_FAR) == RoadSample::Road) ++count.farRoad;
    }
    return count;
}

// Escala da planta perto da estrada; NaN-safe. Três ou mais vizinhos próximos na estrada = sem planta.
inline bool EdgeRejects(const EdgeCount& count) { return count.nearRoad >= 3; }

inline float EdgeScale(const EdgeCount& count) {
    const float scale = 1.0f - 0.14f * static_cast<float>(count.nearRoad) - 0.07f * static_cast<float>(count.farRoad);
    return scale < 0.3f ? 0.3f : scale;
}

}  // namespace grassv::roads
