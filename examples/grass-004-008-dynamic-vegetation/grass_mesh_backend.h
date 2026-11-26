#pragma once

#include "oot_render.h"

// Detectar ANTES de declarar os limites locais: as duas V3 nao sao intercambiaveis.
#if defined(LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES)
#define GRASS_MESH_HOST_DRAW_MESH 1
#else
#define GRASS_MESH_HOST_DRAW_MESH 0
#define LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES 4096u
#define LINKSPAN_OOT_RENDER_MAX_MESH_TRIANGLES 4096u
#define LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED 0x01u

// Contrato privado do mod, com os mesmos campos/layout da V3 do host da grama.
struct ShipOotRenderVertexV3 {
    float position[3];
    uint8_t color[4];
};
struct ShipOotRenderTriangleV3 {
    uint16_t indices[3];
};
struct ShipOotRenderMeshV3 {
    uint32_t size;
    const ShipOotRenderVertexV3* vertices;
    uint32_t vertex_count;
    const ShipOotRenderTriangleV3* triangles;
    uint32_t triangle_count;
    uint8_t layer;
    uint8_t flags;
    uint16_t reserved;
};
#endif

#include <memory>
#include "grass_mesh_batches.h"
#include "grass_phase_v_core.h"
#include "grass_cut.h"
#include "grass_drift.h"

namespace grassmesh {

// Um draw do provider: um detalhe + um contato por chunk, e cobertura em blocos.
constexpr uint32_t COVERAGE_FULL_LISTS = grassv::COVERAGE_FRAME_TRIANGLES / grassv::COVERAGE_BATCH_TRIANGLES;
constexpr uint32_t COVERAGE_REMAINDER = grassv::COVERAGE_FRAME_TRIANGLES % grassv::COVERAGE_BATCH_TRIANGLES;
constexpr uint32_t FRAME_TRIANGLES = grassv::MAX_CACHED_CHUNKS *
    (grassv::MAX_MESH_TRIANGLES + grassv::MAX_CONTACT_TRIANGLES) + grassv::COVERAGE_FRAME_TRIANGLES +
    static_cast<uint32_t>(grasscut::ClippingCapacity + grassdrift::Capacity);
constexpr uint32_t FRAME_VERTICES = 3 * FRAME_TRIANGLES; // Inclui duplicacao entre lotes.
constexpr uint32_t FRAME_COMMANDS = grassv::MAX_CACHED_CHUNKS *
    (CommandBound(grassv::MAX_MESH_TRIANGLES) + CommandBound(grassv::MAX_CONTACT_TRIANGLES)) +
    COVERAGE_FULL_LISTS * CommandBound(grassv::COVERAGE_BATCH_TRIANGLES) +
    (COVERAGE_REMAINDER ? CommandBound(COVERAGE_REMAINDER) : 0) +
    CommandBound(static_cast<uint32_t>(grasscut::ClippingCapacity + grassdrift::Capacity));

class Backend {
public:
    Backend();
    ~Backend();
    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;
    // Aloca o anel uma unica vez, no Init; nenhuma alocacao em SubmitMesh.
    bool Initialize();
    static bool Supported(const ShipOotRenderV3* render);
    static constexpr const char* Name() {
        return GRASS_MESH_HOST_DRAW_MESH ? "host_draw_mesh" : "native_dl";
    }
    uint64_t OverflowCount() const { return overflow; }
    // prepared e privado do mod: construir com PartitionMesh e reconstruir ao alterar indices.
    // Posicoes/cores nao invalidam a topologia; contagens sao conferidas no envio.
    ShipNativeStatus SubmitMesh(const ShipOotRenderV3* render, void* play, const ShipOotRenderMeshV3& mesh,
                                const Partition* prepared = nullptr);

private:
#if !GRASS_MESH_HOST_DRAW_MESH
    struct Storage;
    std::unique_ptr<Storage> storage;
#endif
    uint64_t overflow = 0;
};

} // namespace grassmesh
