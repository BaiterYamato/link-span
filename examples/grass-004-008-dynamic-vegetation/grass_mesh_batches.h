#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <type_traits>

// Particionamento puro, sem SDK/GBI. Segue o DrawMesh de ref/host_drawmesh.diff,
// inclusive a contagem conservadora de cantos repetidos em triangulos degenerados.
namespace grassmesh {

// Mesma conversao de std::round(double(float)), com guarda antes do cast.
// Float -> double deixa margem exata para somar 0,5 nos SDKs s16/s32.
template<typename Coordinate>
bool RoundCoordinate(float source, Coordinate& target) {
    static_assert(std::is_integral_v<Coordinate> && std::is_signed_v<Coordinate> && sizeof(Coordinate) <= 4);
    const double value = static_cast<double>(source);
    if (!(value > double(std::numeric_limits<Coordinate>::lowest()) - 0.5 &&
          value < double(std::numeric_limits<Coordinate>::max()) + 0.5)) return false;
    target = static_cast<Coordinate>(value + std::copysign(0.5, value));
    return true;
}

constexpr uint32_t SOURCE_VERTEX_LIMIT = 4096;
constexpr uint32_t SOURCE_TRIANGLE_LIMIT = 4096;
constexpr uint32_t BATCH_VERTEX_LIMIT = 30;
constexpr uint32_t BatchBound(uint32_t triangles) { return (triangles + 9) / 10; }
// Cada lote nao final contem pelo menos dez triangulos (cada um acrescenta <= 3 vertices).
// Um comando de vertices por lote, ceil(triangulos/2) comandos de triangulos.
constexpr uint32_t LIST_FIXED_COMMANDS = 7;
constexpr uint32_t CommandBound(uint32_t triangles) {
    return LIST_FIXED_COMMANDS + BatchBound(triangles) + (triangles + BatchBound(triangles)) / 2;
}

struct Batch {
    uint32_t vertexOffset = 0;
    uint32_t triangleOffset = 0;
    uint16_t vertexCount = 0;
    uint16_t triangleCount = 0;
};

struct Partition {
    std::array<uint16_t, 3 * SOURCE_TRIANGLE_LIMIT> globals{};
    std::array<std::array<uint8_t, 3>, SOURCE_TRIANGLE_LIMIT> triangles{};
    std::array<Batch, BatchBound(SOURCE_TRIANGLE_LIMIT)> batches{};
    uint32_t sourceVertexCount = 0;
    uint32_t vertexCount = 0;
    uint32_t triangleCount = 0;
    uint32_t batchCount = 0;

    uint32_t CommandCount() const {
        uint32_t count = LIST_FIXED_COMMANDS;
        for (uint32_t i = 0; i < batchCount; ++i)
            count += 1 + (batches[i].triangleCount + 1) / 2;
        return count;
    }
};

template <typename Triangle>
bool PartitionMesh(const Triangle* triangles, uint32_t triangleCount, uint32_t vertexCount, Partition& out) {
    out.sourceVertexCount = out.vertexCount = out.triangleCount = out.batchCount = 0;
    if (!triangles || !triangleCount || triangleCount > SOURCE_TRIANGLE_LIMIT ||
        !vertexCount || vertexCount > SOURCE_VERTEX_LIMIT) return false;
    // Validar tudo antes de escrever ou enviar qualquer lote.
    for (uint32_t i = 0; i < triangleCount; ++i)
        for (const uint16_t index : triangles[i].indices)
            if (index >= vertexCount) return false;

    out.sourceVertexCount = vertexCount;
    std::array<uint16_t, SOURCE_VERTEX_LIMIT> localByGlobal{};
    std::array<uint16_t, SOURCE_VERTEX_LIMIT> generation{};
    uint16_t stamp = 0;
    while (out.triangleCount < triangleCount) {
        ++stamp;
        auto& batch = out.batches[out.batchCount++];
        batch = {out.vertexCount, out.triangleCount, 0, 0};
        while (out.triangleCount < triangleCount) {
            const auto& source = triangles[out.triangleCount];
            uint16_t missing = 0;
            for (const uint16_t index : source.indices)
                if (generation[index] != stamp) ++missing;
            if (batch.triangleCount && batch.vertexCount + missing > BATCH_VERTEX_LIMIT) break;
            auto& local = out.triangles[out.triangleCount];
            for (size_t corner = 0; corner < local.size(); ++corner) {
                const uint16_t index = source.indices[corner];
                if (generation[index] != stamp) {
                    generation[index] = stamp;
                    localByGlobal[index] = batch.vertexCount++;
                    out.globals[out.vertexCount++] = index;
                }
                local[corner] = static_cast<uint8_t>(localByGlobal[index]);
            }
            ++batch.triangleCount;
            ++out.triangleCount;
        }
    }
    return true;
}

// Avanca por mudanca observada, nao por frame % 3: sobrevive a wrap e reinicio de cena.
struct FrameRing {
    uint32_t frame = 0;
    size_t slice = 2;
    bool primed = false;

    bool Begin(uint32_t nextFrame) {
        if (primed && frame == nextFrame) return false;
        frame = nextFrame;
        slice = (slice + 1) % 3;
        primed = true;
        return true;
    }
};

} // namespace grassmesh
