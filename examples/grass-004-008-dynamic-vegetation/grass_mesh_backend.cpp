#include "grass_mesh_backend.h"

#if !GRASS_MESH_HOST_DRAW_MESH
#include <cmath>
#include <limits>
#include <type_traits>
#include <libultraship/libultra.h>
#ifndef F3DEX_GBI_2
#error "O backend native_dl exige as definicoes OOT_NATIVE_COMPILE_DEFINITIONS do SDK (F3DEX_GBI_2)."
#endif
#endif

namespace grassmesh {

#if !GRASS_MESH_HOST_DRAW_MESH
using Coordinate = std::remove_reference_t<decltype(Vtx{}.v.ob[0])>;

struct Backend::Storage {
    struct Slice {
        std::array<Vtx, FRAME_VERTICES> vertices;
        std::array<Gfx, FRAME_COMMANDS> commands;
        uint32_t usedVertices = 0;
        uint32_t usedCommands = 0;
    };
    std::array<Slice, 3> slices;
    std::array<std::array<Coordinate, 3>, SOURCE_VERTEX_LIMIT> roundedPositions;
    Partition partition; // Scratch: so vertices/Gfx sao retidos pelo renderer.
    FrameRing ring;
};

// O SDK fornecido usa GBI_S32_VTX e GBI_FLOAT_MTX, nao o layout N64 de s16/fixed.
// Usar o tipo efetivo de ob evita truncar para s16 em SDKs com vertices s32.
static_assert(std::is_integral_v<Coordinate> && std::is_signed_v<Coordinate>);
#if defined(GBI_S32_VTX)
static_assert(sizeof(Coordinate) == 4);
#endif
static_assert(SOURCE_VERTEX_LIMIT == LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES);
static_assert(SOURCE_TRIANGLE_LIMIT == LINKSPAN_OOT_RENDER_MAX_MESH_TRIANGLES);
static_assert(3 * grassv::COVERAGE_BATCH_TRIANGLES <= SOURCE_VERTEX_LIMIT);
static_assert(grassv::COVERAGE_BATCH_TRIANGLES <= SOURCE_TRIANGLE_LIMIT);
#endif

Backend::Backend() = default;
Backend::~Backend() = default;

bool Backend::Initialize() {
#if !GRASS_MESH_HOST_DRAW_MESH
    if (!storage) {
        try {
            storage.reset(new Storage); // Inicializacao unica no Init, sem zerar buffers por frame.
        } catch (...) {
            return false;
        }
    }
#endif
    return true;
}

bool Backend::Supported(const ShipOotRenderV3* render) {
    if (!render || render->size < sizeof(ShipOotRenderV3)) return false;
#if GRASS_MESH_HOST_DRAW_MESH
    return true; // Preserva a negociacao original do host da grama.
#else
    return render->export_current_matrix && render->draw_native_display_list && render->get_frame_info;
#endif
}

ShipNativeStatus Backend::SubmitMesh(const ShipOotRenderV3* render, void* play, const ShipOotRenderMeshV3& mesh, const Partition* prepared) {
#if GRASS_MESH_HOST_DRAW_MESH
    (void)prepared;
    return render->draw_mesh(play, &mesh);
#else
    (void)play;
    if (!storage) return SHIP_NATIVE_FAILURE;
    if (!mesh.vertices || !mesh.triangles || !mesh.vertex_count || mesh.vertex_count > SOURCE_VERTEX_LIMIT ||
        !mesh.triangle_count || mesh.triangle_count > SOURCE_TRIANGLE_LIMIT || mesh.size < sizeof(mesh) ||
        (prepared && (prepared->sourceVertexCount != mesh.vertex_count || prepared->triangleCount != mesh.triangle_count)) ||
        mesh.layer > LINKSPAN_OOT_RENDER_TRANSLUCENT ||
        (mesh.flags & ~LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED) || mesh.reserved ||
        (!prepared && !PartitionMesh(mesh.triangles, mesh.triangle_count, mesh.vertex_count, storage->partition)))
        return SHIP_NATIVE_INVALID_ARGUMENT;
    // Checar antes de arredondar; lround/cast fora do intervalo nao pode cruzar a ABI.
    for (uint32_t i = 0; i < mesh.vertex_count; ++i) {
        for (size_t axis = 0; axis < 3; ++axis) {
            if (!RoundCoordinate(mesh.vertices[i].position[axis], storage->roundedPositions[i][axis]))
                return SHIP_NATIVE_INVALID_ARGUMENT;
        }
    }

    ShipOotRenderFrameInfoV1 info{};
    info.size = sizeof(info);
    const auto frameStatus = render->get_frame_info(&info);
    if (frameStatus != SHIP_NATIVE_OK) return frameStatus;
    const bool changed = storage->ring.Begin(info.frame);
    auto& slice = storage->slices[storage->ring.slice];
    if (changed) slice.usedVertices = slice.usedCommands = 0;
    // Topologia privada preparada pelo provider; invalida/reconstroi junto da malha.
    const auto& part = prepared ? *prepared : storage->partition;
    const uint32_t commands = part.CommandCount();
    if (part.vertexCount > FRAME_VERTICES - slice.usedVertices || commands > FRAME_COMMANDS - slice.usedCommands) {
        ++overflow;
        return SHIP_NATIVE_FAILURE;
    }
    const void* matrix = nullptr;
    const auto matrixStatus = render->export_current_matrix(&matrix);
    if (matrixStatus != SHIP_NATIVE_OK) return matrixStatus;
    if (!matrix) return SHIP_NATIVE_FAILURE;

    Vtx* vertices = slice.vertices.data() + slice.usedVertices;
    for (uint32_t i = 0; i < part.vertexCount; ++i) {
        const auto& source = mesh.vertices[part.globals[i]];
        auto& target = vertices[i];
        target = {};
        for (size_t axis = 0; axis < 3; ++axis)
            target.v.ob[axis] = storage->roundedPositions[part.globals[i]][axis];
        // flag/tc = 0; cn e alpha sao os valores calculados pelo provider.
        for (size_t c = 0; c < 4; ++c) target.v.cn[c] = source.color[c];
    }

    Gfx* const list = slice.commands.data() + slice.usedCommands;
    Gfx* head = list;
    gDPPipeSync(head++);
    // z_rcp.c, sSetupDL[25]: restaurar TODO OtherMode para nao herdar alpha compare,
    // depth source, dither, pipeline etc. Adaptacoes do DrawMesh: 1 ciclo/SHADE/sem textura.
    const uint32_t mode0 = G_AD_NOTPATTERN | G_CD_MAGICSQ | G_CK_NONE | G_TC_FILT | G_TF_BILERP |
        G_TT_NONE | G_TL_TILE | G_TD_CLAMP | G_TP_PERSP | G_CYC_1CYCLE | G_PM_NPRIMITIVE;
    const uint32_t mode1 = G_AC_NONE | G_ZS_PIXEL |
        (mesh.layer == LINKSPAN_OOT_RENDER_TRANSLUCENT
            ? (G_RM_AA_ZB_XLU_SURF | G_RM_AA_ZB_XLU_SURF2)
            : (G_RM_AA_ZB_OPA_SURF | G_RM_AA_ZB_OPA_SURF2));
    gDPSetOtherMode(head++, mode0, mode1);
    gSPTexture(head++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetCombineMode(head++, G_CC_SHADE, G_CC_SHADE);
    gSPLoadGeometryMode(head++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH |
        ((mesh.flags & LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED) ? 0 : G_CULL_BACK));
    // Ponteiro Mtx do host: nao copiar nem converter; Matrix_NewMtx registrou a interpolacao.
    gSPMatrix(head++, matrix, G_MTX_MODELVIEW | G_MTX_LOAD);
    for (uint32_t i = 0; i < part.batchCount; ++i) {
        const auto& batch = part.batches[i];
        __gSPVertex(head++, vertices + batch.vertexOffset, batch.vertexCount, 0);
        uint32_t triangle = batch.triangleOffset;
        const uint32_t end = triangle + batch.triangleCount;
        while (triangle + 1 < end) {
            const auto& a = part.triangles[triangle++];
            const auto& b = part.triangles[triangle++];
            gSP2Triangles(head++, a[0], a[1], a[2], 0, b[0], b[1], b[2], 0);
        }
        if (triangle < end) {
            const auto& a = part.triangles[triangle];
            gSP1Triangle(head++, a[0], a[1], a[2], 0);
        }
    }
    gSPEndDisplayList(head++);
    // Consumir antes da chamada: nem uma falha do envio pode reutilizar memoria ja exposta.
    slice.usedVertices += part.vertexCount;
    slice.usedCommands += commands;
    return render->draw_native_display_list(list, mesh.layer);
#endif
}

} // namespace grassmesh
