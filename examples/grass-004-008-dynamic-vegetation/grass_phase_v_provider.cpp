// GRASS-004..008: cache persistente, mesh combinada, assets originais, vento, LOD e profiling.
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <limits>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

#include "grass_phase_v_core.h"
#include "grass_roads.h"
#include "grass_cut.h"
#include "grass_light.h"
#include "grass_drift.h"
#include "grass_profile.h"
#include "oot_actors.h"
#include "oot_camera.h"
#include "oot_engine.h"
#include "oot_hooks.h"
#include "oot_layout_id.h"
#include "oot_render.h"
#include "grass_mesh_backend.h"
#include "oot_scenes.h"
#include "oot_world.h"
#include "z64.h"

namespace {

constexpr const char* ACTOR_NAME = "linkspan.hyrule_field_dynamic_vegetation.phase_v";
constexpr float RAYCAST_HEIGHT = 1400.0f;
constexpr uint16_t INVALID_INDEX = 0xFFFFu;
constexpr float DETAIL_BOUND = grassv::CHUNK_SIZE * 0.70710679f + 17.0f;
static_assert(grassv::MAX_MESH_VERTICES <= LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES);
static_assert(grassv::MAX_MESH_TRIANGLES <= LINKSPAN_OOT_RENDER_MAX_MESH_TRIANGLES);
static_assert(grassv::MAX_CONTACT_VERTICES <= grassv::MAX_MESH_VERTICES);
static_assert(grassv::MAX_CONTACT_TRIANGLES <= LINKSPAN_OOT_RENDER_MAX_MESH_TRIANGLES);
static_assert(3 * (grasscut::ClippingCapacity + grassdrift::Capacity) <= LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES);
static_assert(grasscut::ClippingCapacity + grassdrift::Capacity <= LINKSPAN_OOT_RENDER_MAX_MESH_TRIANGLES);

struct Plant {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    grass::Vec3 floorNormal{0.0f, 1.0f, 0.0f};
    float scale = 1.0f;
    int16_t yaw = 0;
    uint8_t colorVariation = 0;
    uint8_t windPhase = 0;
    uint8_t flower = 0;
    uint32_t candidateIndex = 0;
};

struct MeshData {
    std::array<ShipOotRenderVertexV3, grassv::MAX_MESH_VERTICES> vertices{};
    std::array<ShipOotRenderTriangleV3, grassv::MAX_MESH_TRIANGLES> triangles{};
    std::array<grassv::BladeVertex, grassv::MAX_MESH_VERTICES> deformation{};
    std::array<uint8_t, grassv::MAX_MESH_VERTICES> windPhase{};
    std::array<uint16_t, grassv::MAX_MESH_VERTICES> plantIndex{};
    std::array<bool, grassv::MAX_MESH_VERTICES> petal{};
    std::array<uint8_t, grassv::MAX_MESH_VERTICES> fade{}; // grassv::BladeFadeClass da lâmina do vértice.
    // Chave exata (RGB, altura), criada junto com o chunk; sem cache entre frames.
    struct Material { std::array<uint8_t, 3> rgb{}; float height = 0; };
    std::array<Material, 32> materials{};
    std::array<uint8_t, grassv::MAX_MESH_VERTICES> materialIndex{};
    struct BladeRun { grassv::BladeRest rest{}; uint16_t begin = 0, end = 0; bool point = false; uint8_t fade = 0; };
    struct AnimatedVertex { grass::Vec3 side{}; float t = 0; };
    std::array<AnimatedVertex, grassv::MAX_MESH_VERTICES> animated{};
    // Ate quatro laminas e uma flor por planta; grupos contiguos, incluindo petalas.
    std::array<BladeRun, 5 * grassv::MAX_PLANTS_PER_CHUNK> blades{};
    uint16_t runCount = 0;
    grassmesh::Partition partition{};
    uint8_t materialCount = 0;
    uint16_t vertexCount = 0;
    uint16_t triangleCount = 0;
    uint16_t bladeCount = 0;
};

constexpr auto MakeContactTriangles() {
    std::array<ShipOotRenderTriangleV3, grassv::MAX_CONTACT_TRIANGLES> triangles{};
    for (uint16_t plant = 0; plant < grassv::MAX_PLANTS_PER_CHUNK; ++plant) {
        const auto center = static_cast<uint16_t>(plant * grassv::CONTACT_VERTICES);
        for (uint16_t side = 0; side < grassv::CONTACT_SIDES; ++side) {
            const auto a = static_cast<uint16_t>(center + 1 + side);
            const auto b = static_cast<uint16_t>(center + 1 + (side + 1) % grassv::CONTACT_SIDES);
            triangles[plant * grassv::CONTACT_SIDES + side] = {{center, a, b}};
        }
    }
    return triangles;
}

constexpr auto CONTACT_TRIANGLES = MakeContactTriangles();

struct ContactMesh {
    std::array<ShipOotRenderVertexV3, grassv::MAX_CONTACT_VERTICES> vertices{};
    std::array<uint16_t, grassv::MAX_PLANTS_PER_CHUNK> plant{}; // Planta de cada grupo de CONTACT_VERTICES.
    uint16_t vertexCount = 0;
};

struct Chunk {
    std::array<Plant, grassv::MAX_PLANTS_PER_CHUNK> plants{};
    std::array<MeshData, 3> lod{};
    ContactMesh contact{};
    int32_t x = 0;
    int32_t z = 0;
    float centerY = 0.0f;
    uint32_t plantCount = 0;
    uint32_t touchedFrame = 0;
    uint8_t lastLod = 1;
    bool occupied = false;
    bool ready = false;
    bool cutActive = false; // Uma consulta por chunk; fatores por planta, nunca por vertice.
};

struct CoverageCell {
    std::array<Plant, grassv::MAX_COVERAGE_PLANTS_PER_CELL> plants{};
    uint8_t count = 0;
};

struct CoverageTile {
    std::array<CoverageCell, grassv::COVERAGE_TILE_CELLS * grassv::COVERAGE_TILE_CELLS> cells{};
    int32_t x = 0;
    int32_t z = 0;
    bool ready = false;
};

// Reserva fixa do layout distante. Apenas selecao/posicoes estaticas; nunca vento/luz.
struct CoveragePlacement {
    grass::Vec3 left{}, right{}, root{};
    float height = 0, lean = 0, fade = 1, distance = 0;
    uint8_t base = 0, tip = 0;
};
struct CoverageVisibleTile {
    const CoverageTile* tile = nullptr;
    float distanceSquared = 0;
    uint32_t begin = 0, end = 0;
};
struct CoverageLayout {
    std::array<CoveragePlacement, grassv::COVERAGE_FRAME_TRIANGLES> placements{};
    std::array<CoverageVisibleTile, grassv::COVERAGE_CACHE_TILES> tiles{};
    std::array<float, 10> key{};
    size_t tileCount = 0;
    uint32_t count = 0;
    bool dirty = true;
    grassmesh::Partition fullPartition{}, tailPartition{};
};

struct PatchActor {
    Actor actor;
};

struct Patch {
    // Construído por new Patch e destruído por delete; nunca memset/calloc/patch = {}.
    grass::BendField bendField{};
    grasscut::State cut{};
    grassdrift::State drift{};
    bool driftEnabled = true;
    grassprofile::Window profile{};
    bool cutEnabled = true;
    std::array<ShipOotRenderVertexV3, 3 * (grasscut::ClippingCapacity + grassdrift::Capacity)> clippingVertices{};
    std::array<ShipOotRenderTriangleV3, grasscut::ClippingCapacity + grassdrift::Capacity> clippingTriangles{};
    grass::Vec2 previousPlayer{};
    const PlayState* bendPlay = nullptr;
    uint32_t bendTick = 0;
    uint64_t bendSteps = 0;
    uint64_t bendArcs = 0;
    uint64_t bendDiscardedTicks = 0;
    float previousSwordFrame = 0.0f;
    int previousSwordAnimation = -1;
    bool bendPrimed = false;
    bool swordActive = false;
    bool bendEnabled = grassv::BEND_ENABLED;
    const ShipOotEngineV1* engine = nullptr;
    const ShipOotMovementV1* movement = nullptr; // Opcional: só consulta CVars.
    grassv::SceneWindFrame wind{};
    grasswind::Clock windClock;  // Fase da rajada igual à do host (pausa, cena, campo desligado).
    float windSeconds = 0.0f;
    const ShipOotActorsV1* actors = nullptr;
    const ShipOotRenderV3* render = nullptr;
    grassmesh::Backend meshBackend;
    const ShipOotCameraV1* camera = nullptr;
    const ShipOotScenesV2* scenes = nullptr;
    const ShipOotWorldV1* world = nullptr;
    std::vector<Chunk> chunks = std::vector<Chunk>(grassv::MAX_CACHED_CHUNKS);
    std::array<ShipOotRenderVertexV3, grassv::MAX_MESH_VERTICES> scratchVertices{};
    std::array<grass::Vec3, grassv::MAX_MESH_VERTICES> scratchNormals{};
    std::vector<CoverageTile> coverageTiles = std::vector<CoverageTile>(grassv::COVERAGE_CACHE_TILES);
    std::array<ShipOotRenderVertexV3, 3 * grassv::COVERAGE_BATCH_TRIANGLES> coverageVertices{};
    std::array<ShipOotRenderTriangleV3, grassv::COVERAGE_BATCH_TRIANGLES> coverageTriangles{};
    CoverageLayout coverageLayout{}; // Alocado com Patch no Init.
    uint64_t coverageBuilds = 0;
    uint32_t visibleCoverageTiles = 0;
    uint32_t drawnCoverageTriangles = 0;
    uint32_t coverageSubmissions = 0;
    float coverageFurthest = 0.0f;
    bool coverageBudgetHit = false;
    PatchActor* actor = nullptr;
    int16_t actorId = -1;
    int32_t hyruleFieldScene = -1;
    int32_t currentScene = -1;
    int32_t anchorChunkX = 0;
    int32_t anchorChunkZ = 0;
    uint32_t lastPlayFrames = 0;
    uint32_t updateFrame = 0;
    uint32_t spawnAttempts = 0;
    uint32_t spawnFailures = 0;
    uint64_t cacheHits = 0;
    uint64_t cacheMisses = 0;
    uint64_t chunkBuilds = 0;
    uint64_t evictions = 0;
    uint64_t sampled = 0;
    uint64_t maskedPath = 0;
    uint64_t maskedStructure = 0;
    uint64_t maskedDrawbridge = 0;
    uint64_t maskedSparse = 0;
    uint64_t maskedMaterial = 0;
    uint64_t edgePlants = 0;
    uint64_t maskedRoad = 0;   // Máscara das estradas (0.9.12): centro na estrada ou 3+ vizinhos próximos nela.
    uint64_t roadEdge = 0;     // Plantas afinadas na beira da estrada.
    uint64_t roadUnknown = 0;  // Fora das capturas: vale o material e, sem ele, os segmentos antigos.
    // Material do chão em cada acerto elegível; a última posição conta "desconhecido".
    std::array<uint64_t, 17> floorMaterials{};
    struct FloorTypeSample {
        uint64_t count = 0;
        SurfaceType attributes{};
    };
    std::array<FloorTypeSample, 64> floorTypes{};
    uint64_t lingering = 0;
    uint64_t worldQueries = 0;
    uint64_t missingFloor = 0;
    uint64_t invalidNormal = 0;
    uint64_t dynamicSurface = 0;
    uint64_t submerged = 0;
    uint64_t tooSteep = 0;
    uint64_t plantsBuilt = 0;
    uint64_t flowersBuilt = 0;
    uint64_t drawFrames = 0;
    uint64_t meshSubmissions = 0;
    uint64_t windVertexUpdates = 0;
    uint64_t renderFailures = 0;
    uint32_t visibleChunks = 0;
    std::array<uint32_t, 3> detailTriangles{};
    uint32_t contactTriangles = 0;
    uint32_t distanceCulled = 0;
    uint32_t frustumCulled = 0;
    float sunHeight = 0.0f;
    float sunsetRim = 0.0f;
    std::array<uint32_t, 3> lodDraws{};
    uint8_t presetIndex = 2;
    bool enabled = true;
    bool debug = false;
    bool gameplay = false;
    bool active = false;
    bool spawned = false;
};

struct Color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

constexpr Color GRASS_ROOT[] = {
    {74, 100, 43, 255}, {86, 109, 48, 255}, {93, 108, 48, 255}, {67, 95, 45, 255},
};
constexpr Color GRASS_TIP[] = {
    {139, 167, 75, 255}, {154, 175, 82, 255}, {170, 173, 87, 255}, {122, 156, 73, 255},
};
constexpr Color FLOWER_PETAL[] = {
    {235, 208, 120, 255}, {220, 174, 184, 255}, {179, 189, 221, 255}, {237, 229, 204, 255},
};

using GrassLight = grasslight::Light;

GrassLight ReadGrassLight(const PlayState& play) {
    const auto& sun = play.envCtx.dirLight1.params.dir;
    GrassLight light;
    light.sun = grassv::UnitDirection({static_cast<float>(sun.x), static_cast<float>(sun.y),
                                       static_cast<float>(sun.z)});
    for (size_t c = 0; c < light.ambient.size(); ++c) {
        light.ambient[c] = play.lightCtx.ambientColor[c] / 255.0f;
        light.direct[c] = sun.color[c] / 255.0f;
    }
    return light;
}

void ShadeGrassVertex(ShipOotRenderVertexV3& vertex, float height,
                      const GrassLight& light, grasslight::Terms terms, float density) {
    const auto rgb = grasslight::Shade({float(vertex.color[0]), float(vertex.color[1]), float(vertex.color[2])},
                                       light, terms, height, density);
    for (size_t c = 0; c < rgb.size(); ++c) vertex.color[c] = grasslight::Byte(rgb[c]);
}

const void* Service(const ShipNativeRuntime* runtime, const char* name, uint32_t version, uint32_t size) {
    return runtime->get_service(runtime->context, name, version, size);
}

bool Equals(const char* value, uint32_t length, const char* expected) {
    const size_t expectedLength = std::strlen(expected);
    return value && length == expectedLength && std::memcmp(value, expected, length) == 0;
}

ShipNativeStatus WriteText(ShipNativeWriteFn write, void* writer, const char* text) {
    return write(writer, text, static_cast<uint32_t>(std::strlen(text)));
}

const grassv::Preset& CurrentPreset(const Patch& patch) {
    return grassv::PRESETS[patch.presetIndex];
}

void ClearCache(Patch& patch) {
    patch.coverageLayout.dirty = true;
    for (auto& chunk : patch.chunks) chunk.occupied = false;
    for (auto& tile : patch.coverageTiles) tile.ready = false;
    patch.visibleCoverageTiles = 0;
    patch.drawnCoverageTriangles = 0;
    patch.coverageSubmissions = 0;
    patch.coverageFurthest = 0.0f;
    patch.coverageBudgetHit = false;
    patch.visibleChunks = 0;
    patch.distanceCulled = 0;
    patch.frustumCulled = 0;
    patch.lodDraws = {};
    patch.detailTriangles = {};
    patch.contactTriangles = 0;
}

void ResetBend(Patch& patch, const PlayState* play = nullptr, const Player* player = nullptr) {
    patch.previousPlayer = player ? grass::Vec2{player->actor.world.pos.x, player->actor.world.pos.z}
                                  : grass::Vec2{};
    patch.bendField.Reset(patch.previousPlayer.x, patch.previousPlayer.z);
    patch.bendPlay = play;
    patch.bendTick = play ? play->gameplayFrames : 0;
    patch.bendPrimed = false;
    patch.swordActive = false;
    patch.previousSwordAnimation = -1;
    patch.previousSwordFrame = 0.0f;
}

void CutArc(Patch& patch, const Player& player, float dirX, float dirZ, float radius, float angle) {
    if (!patch.cutEnabled || !patch.actor) return;
    ++patch.cut.events;
    const auto& origin = patch.actor->actor.world.pos;
    const auto& pos = player.actor.world.pos;
    const grasscut::Vec3 link{pos.x, pos.y, pos.z};
    for (auto& chunk : patch.chunks) {
        if (!chunk.occupied || !chunk.ready) continue;
        if (std::abs(grassv::ChunkCenter(chunk.x) - pos.x) > radius + grassv::CHUNK_SIZE * 0.5f ||
            std::abs(grassv::ChunkCenter(chunk.z) - pos.z) > radius + grassv::CHUNK_SIZE * 0.5f) continue;
        for (uint32_t i = 0; i < chunk.plantCount; ++i) {
            const auto& plant = chunk.plants[i];
            const grasscut::Vec3 root{plant.x + origin.x, plant.y + origin.y, plant.z + origin.z};
            if (!grasscut::InSector(root, link, dirX, dirZ, radius, angle)) continue;
            const grasscut::Key key{chunk.x, chunk.z, plant.candidateIndex};
            const float height = grassv::MAIN_BLADE.height * plant.scale * patch.cut.table.Scale(key, patch.cut.ticks);
            if (patch.cut.table.Cut(key, patch.cut.ticks)) {
                const Color color = plant.flower ? FLOWER_PETAL[plant.colorVariation % 4u]
                                                 : GRASS_TIP[plant.colorVariation];
                const uint32_t seed = grassv::Mix(static_cast<uint32_t>(chunk.x) ^
                    grassv::Mix(static_cast<uint32_t>(chunk.z)) ^ grassv::Mix(plant.candidateIndex) ^
                    static_cast<uint32_t>(patch.cut.ticks));
                patch.cut.clippings.Spawn(root, link, height, {color.r, color.g, color.b, color.a}, seed);
            }
        }
    }
}

void AdvanceBend(Patch& patch, const PlayState& play, const Player& player) {
    const grass::Vec2 position{player.actor.world.pos.x, player.actor.world.pos.z};
    const bool sword = player.meleeWeaponState > 0 && player.heldItemAction >= PLAYER_IA_SWORD_MASTER &&
                       player.heldItemAction <= PLAYER_IA_SWORD_BIGGORON;
    const bool running = patch.enabled && patch.active && (patch.bendEnabled || patch.cutEnabled) &&
                         play.pauseCtx.state == 0 && play.pauseCtx.debugState == 0 &&
                         play.transitionMode == 0 && play.gameOverCtx.state == 0;
    if (!running || !patch.bendPrimed) {
        // Pausa/inatividade não acumulam tempo nem uma trajetória através de menus.
        patch.bendTick = play.gameplayFrames;
        patch.previousPlayer = position;
        patch.swordActive = sword;
        patch.previousSwordAnimation = player.meleeWeaponAnimation;
        patch.previousSwordFrame = player.skelAnime.curFrame;
        patch.bendPrimed = running;
        return;
    }
    if (patch.bendTick == play.gameplayFrames) return; // Hook/render repetido no mesmo tick.
    const uint32_t elapsed = play.gameplayFrames - patch.bendTick;
    patch.bendTick = play.gameplayFrames;
    // Orçamento: só o tick observado. Sem replay fictício de contatos/golpes perdidos.
    patch.bendDiscardedTicks += elapsed - 1u;
    grass::Vec2 start = patch.previousPlayer;
    grass::Vec2 velocity{(position.x - start.x) * 20.0f, (position.z - start.z) * 20.0f};
    const float distance = std::hypot(position.x - start.x, position.z - start.z);
    if (elapsed != 1u || distance > 128.0f) {
        start = position;
        velocity = {};
        if (distance > 128.0f) patch.bendField.Reset(position.x, position.z);
    }
    patch.bendField.Follow(position.x, position.z);
    const bool strike = sword && (!patch.swordActive ||
        player.meleeWeaponAnimation != patch.previousSwordAnimation ||
        player.skelAnime.curFrame < patch.previousSwordFrame);
    if (strike) {
        const float yaw = static_cast<float>(player.actor.shape.rot.y) * 0.000095873799f;
        const bool spin = player.meleeWeaponAnimation >= PLAYER_MWA_SPIN_ATTACK_1H;
        CutArc(patch, player, std::sin(yaw), std::cos(yaw), spin ? 90.0f : 64.0f,
               spin ? 6.28318530718f : 2.4f);
        if (patch.bendEnabled) {
            patch.bendField.PushArc(position, {std::sin(yaw), std::cos(yaw)}, spin ? 90.0f : 64.0f,
                                    spin ? 6.28318530718f : 2.4f, spin ? 180.0f : 130.0f);
            ++patch.bendArcs; // Um impulso por início/animação, nunca por subpasso.
        }
    }
    // TODO(R047): PushRadial quando houver evento de explosão no SDK; sem varrer atores/bombas.
    for (unsigned sub = 0; patch.bendEnabled && sub < grassv::BEND_SUBSTEPS; ++sub) {
        const float t = static_cast<float>(sub + 1u) / static_cast<float>(grassv::BEND_SUBSTEPS);
        const grass::Vec2 contact{start.x + (position.x - start.x) * t,
                                 start.z + (position.z - start.z) * t};
        if (player.actor.bgCheckFlags & BGCHECKFLAG_GROUND) { // Cápsula só com apoio no chão.
            patch.bendField.PushCapsule(contact, 24.0f, velocity);
        }
        patch.bendField.Step();
        ++patch.bendSteps;
    }
    patch.previousPlayer = position;
    patch.swordActive = sword;
    patch.previousSwordAnimation = player.meleeWeaponAnimation;
    patch.previousSwordFrame = player.skelAnime.curFrame;
}

void ResolveHyruleField(Patch& patch) {
    if (patch.hyruleFieldScene >= 0) return;
    int32_t scene = -1;
    if (patch.scenes->find_scene("SCENE_HYRULE_FIELD", &scene) == SHIP_NATIVE_OK) patch.hyruleFieldScene = scene;
}

void CountSurface(Patch& patch, grassv::SurfaceDecision decision) {
    switch (decision) {
        case grassv::SurfaceDecision::MissingFloor: ++patch.missingFloor; break;
        case grassv::SurfaceDecision::InvalidNormal: ++patch.invalidNormal; break;
        case grassv::SurfaceDecision::DynamicSurface: ++patch.dynamicSurface; break;
        case grassv::SurfaceDecision::Submerged: ++patch.submerged; break;
        case grassv::SurfaceDecision::TooSteep: ++patch.tooSteep; break;
        case grassv::SurfaceDecision::Eligible: break;
    }
}

uint16_t AddVertex(MeshData& mesh, float x, float y, float z, Color color, float t, uint8_t windPhase,
                   const grass::Blade& blade) {
    if (mesh.vertexCount >= mesh.vertices.size()) return INVALID_INDEX;
    const uint16_t index = mesh.vertexCount++;
    auto& vertex = mesh.vertices[index];
    vertex.position[0] = x;
    vertex.position[1] = y;
    vertex.position[2] = z;
    vertex.color[0] = color.r;
    vertex.color[1] = color.g;
    vertex.color[2] = color.b;
    vertex.color[3] = color.a;
    mesh.deformation[index] = {blade,
        {x - blade.root.x - t * (blade.tip.x - blade.root.x),
         y - blade.root.y - t * (blade.tip.y - blade.root.y),
         z - blade.root.z - t * (blade.tip.z - blade.root.z)}, t};
    mesh.windPhase[index] = windPhase;
    return index;
}

bool AddTriangle(MeshData& mesh, uint16_t a, uint16_t b, uint16_t c) {
    if (a == INVALID_INDEX || b == INVALID_INDEX || c == INVALID_INDEX ||
        mesh.triangleCount >= mesh.triangles.size()) return false;
    mesh.triangles[mesh.triangleCount++].indices[0] = a;
    mesh.triangles[mesh.triangleCount - 1].indices[1] = b;
    mesh.triangles[mesh.triangleCount - 1].indices[2] = c;
    return true;
}

grass::Blade AddGrassBlade(MeshData& mesh, const Plant& plant, grass::Vec3 root, float angle,
                           grassv::BladeForm form, unsigned segments) {
    ++mesh.bladeCount;
    const float sideX = std::cos(angle);
    const float sideZ = std::sin(angle);
    const float height = form.height * plant.scale;
    const float leanX = -sideZ * form.lean * plant.scale;
    const float leanZ = sideX * form.lean * plant.scale;
    const Color base = GRASS_ROOT[plant.colorVariation];
    const Color tip = GRASS_TIP[plant.colorVariation];
    const grass::Blade blade{root, {root.x + leanX, root.y + height, root.z + leanZ}};
    uint16_t previousLeft = INVALID_INDEX;
    uint16_t previousRight = INVALID_INDEX;
    for (unsigned row = 0; row < segments; ++row) {
        const float t = static_cast<float>(row) / static_cast<float>(segments);
        const float curve = t * t;
        // O host arredonda as coordenadas para inteiros antes de emitir Fast3D.
        const float halfWidth = std::max(0.9f, form.halfWidth * plant.scale * (1.0f - 0.60f * t));
        const grass::Vec3 center{root.x + leanX * curve, root.y + height * t, root.z + leanZ * curve};
        const auto left = grassv::OffsetRoot(center, plant.floorNormal, -sideX * halfWidth, -sideZ * halfWidth);
        const auto right = grassv::OffsetRoot(center, plant.floorNormal, sideX * halfWidth, sideZ * halfWidth);
        const Color color{static_cast<uint8_t>(std::lerp(base.r, tip.r, t)),
                          static_cast<uint8_t>(std::lerp(base.g, tip.g, t)),
                          static_cast<uint8_t>(std::lerp(base.b, tip.b, t)), 255};
        const uint16_t a = AddVertex(mesh, left.x, std::lerp(left.y, center.y, t), left.z,
                                     color, t, plant.windPhase, blade);
        const uint16_t b = AddVertex(mesh, right.x, std::lerp(right.y, center.y, t), right.z,
                                     color, t, plant.windPhase, blade);
        if (row != 0) {
            AddTriangle(mesh, previousLeft, previousRight, b);
            AddTriangle(mesh, previousLeft, b, a);
        }
        previousLeft = a;
        previousRight = b;
    }
    const uint16_t point = AddVertex(mesh, blade.tip.x, blade.tip.y, blade.tip.z, tip, 1.0f, plant.windPhase, blade);
    AddTriangle(mesh, previousLeft, previousRight, point);
    return blade;
}

void AddFlower(MeshData& mesh, const Plant& plant, const grass::Blade& blade) {
    const uint16_t firstPetal = mesh.vertexCount;
    const Color petal = FLOWER_PETAL[plant.colorVariation % 4u];
    const Color center{223, 180, 65, 255};
    const auto& [x, y, z] = blade.tip;
    const float radius = grassv::FLOWER_RADIUS * plant.scale;
    const uint16_t c = AddVertex(mesh, x, y, z, center, 1.0f, plant.windPhase, blade);
    const uint16_t e = AddVertex(mesh, x + radius, y + 0.6f, z, petal, 1.0f, plant.windPhase, blade);
    const uint16_t n = AddVertex(mesh, x, y + 0.6f, z + radius, petal, 1.0f, plant.windPhase, blade);
    const uint16_t w = AddVertex(mesh, x - radius, y + 0.6f, z, petal, 1.0f, plant.windPhase, blade);
    const uint16_t s = AddVertex(mesh, x, y + 0.6f, z - radius, petal, 1.0f, plant.windPhase, blade);
    AddTriangle(mesh, c, e, n);
    AddTriangle(mesh, c, n, w);
    AddTriangle(mesh, c, w, s);
    AddTriangle(mesh, c, s, e);
    for (uint16_t i = firstPetal; i < mesh.vertexCount; ++i) mesh.petal[i] = true;
}

void AddContactShadow(ContactMesh& mesh, const Plant& plant, uint16_t index, float axisX, float axisZ) {
    if (plant.floorNormal.y < 0.84f) return;
    mesh.plant[mesh.vertexCount / grassv::CONTACT_VERTICES] = index;
    constexpr std::array<grass::Vec2, grassv::CONTACT_SIDES> outline{{
        {1.0f, 0.0f}, {0.5f, 0.8660254f}, {-0.5f, 0.8660254f},
        {-1.0f, 0.0f}, {-0.5f, -0.8660254f}, {0.5f, -0.8660254f},
    }};
    const grass::Vec3 root{plant.x, plant.y + 1.35f, plant.z};
    const float radius = 8.1f * plant.scale;
    mesh.vertices[mesh.vertexCount++] = {{root.x, root.y, root.z}, {28, 38, 16, 65}};
    for (const auto& direction : outline) {
        const float u = direction.x * radius;
        const float v = direction.z * radius * 0.74f;
        const auto edge = grassv::OffsetRoot(root, plant.floorNormal, axisX * u - axisZ * v, axisZ * u + axisX * v);
        mesh.vertices[mesh.vertexCount++] = {{edge.x, edge.y, edge.z}, {28, 38, 16, 0}};
    }
}

void BuildMeshes(Chunk& chunk) {
    for (auto& mesh : chunk.lod) {
        mesh.vertexCount = 0;
        mesh.triangleCount = 0;
        mesh.bladeCount = 0;
        mesh.petal.fill(false);
    }
    chunk.contact.vertexCount = 0;
    for (uint32_t i = 0; i < chunk.plantCount; ++i) {
        const Plant& plant = chunk.plants[i];
        const std::array<uint16_t, 3> starts{chunk.lod[0].vertexCount, chunk.lod[1].vertexCount,
                                            chunk.lod[2].vertexCount};
        const float angle = static_cast<float>(static_cast<uint16_t>(plant.yaw)) * 0.000095873799f;
        const grass::Vec3 root{plant.x, plant.y - 1.15f, plant.z};
        // Classe de esmaecimento das lâminas que cada malha tem a mais que a seguinte (0.9.11).
        const auto mark = [](MeshData& mesh, uint16_t from, uint8_t fade) {
            for (uint16_t v = from; v < mesh.vertexCount; ++v) mesh.fade[v] = fade;
        };
        const auto nearBlade = AddGrassBlade(chunk.lod[0], plant, root, angle, grassv::MAIN_BLADE,
                                            grassv::NEAR_SEGMENTS);
        const auto middleBlade = AddGrassBlade(chunk.lod[1], plant, root, angle, grassv::MAIN_BLADE,
                                              grassv::MIDDLE_SEGMENTS);
        mark(chunk.lod[0], starts[0], grassv::FADE_KEEP);
        mark(chunk.lod[1], starts[1], grassv::FADE_KEEP);
        const float axisX = std::cos(angle);
        const float axisZ = std::sin(angle);
        const float spacing = 5.5f * plant.scale;
        const auto left = grassv::OffsetRoot(root, plant.floorNormal, -axisX * spacing, -axisZ * spacing);
        const auto right = grassv::OffsetRoot(root, plant.floorNormal, axisX * spacing, axisZ * spacing);
        uint16_t from = chunk.lod[0].vertexCount;
        AddGrassBlade(chunk.lod[0], plant, left, angle + 1.8f, grassv::SIDE_BLADE, grassv::FAR_SEGMENTS);
        mark(chunk.lod[0], from, grassv::FADE_FAR);
        from = chunk.lod[0].vertexCount;
        AddGrassBlade(chunk.lod[0], plant, right, angle - 1.1f, grassv::SHORT_BLADE, grassv::FAR_SEGMENTS);
        mark(chunk.lod[0], from, grassv::FADE_NEAR);
        from = chunk.lod[1].vertexCount;
        AddGrassBlade(chunk.lod[1], plant, left, angle + 1.8f, grassv::SIDE_BLADE, grassv::FAR_SEGMENTS);
        mark(chunk.lod[1], from, grassv::FADE_FAR);
        if (plant.flower) {
            from = chunk.lod[0].vertexCount;
            AddFlower(chunk.lod[0], plant, nearBlade);
            mark(chunk.lod[0], from, grassv::FADE_FAR);
            from = chunk.lod[1].vertexCount;
            AddFlower(chunk.lod[1], plant, middleBlade);
            mark(chunk.lod[1], from, grassv::FADE_FAR);
        } else {
            const auto low = grassv::OffsetRoot(root, plant.floorNormal, -axisZ * spacing, axisX * spacing);
            from = chunk.lod[0].vertexCount;
            AddGrassBlade(chunk.lod[0], plant, low, angle + 0.7f, grassv::UNDERGROWTH_BLADE, grassv::FAR_SEGMENTS);
            mark(chunk.lod[0], from, grassv::FADE_NEAR);
        }
        // LOD2 = a lâmina principal de cada planta, com um segmento: a do LOD1 sem a curva. Antes era uma lâmina de
        // outra forma (DETAIL_FAR_BLADE) em 3 de cada 4 plantas, e a troca 1<->2 aparecia.
        AddGrassBlade(chunk.lod[2], plant, root, angle, grassv::MAIN_BLADE, grassv::FAR_SEGMENTS);
        mark(chunk.lod[2], starts[2], grassv::FADE_KEEP);
        AddContactShadow(chunk.contact, plant, static_cast<uint16_t>(i), axisX, axisZ);
        for (size_t lod = 0; lod < chunk.lod.size(); ++lod)
            for (uint16_t v = starts[lod]; v < chunk.lod[lod].vertexCount; ++v)
                chunk.lod[lod].plantIndex[v] = static_cast<uint16_t>(i);
    }
    for (auto& mesh : chunk.lod) {
        grassmesh::PartitionMesh(mesh.triangles.data(), mesh.triangleCount, mesh.vertexCount, mesh.partition);
        mesh.runCount = 0;
        for (uint16_t begin = 0; begin < mesh.vertexCount;) {
            uint16_t end = static_cast<uint16_t>(begin + 1u);
            while (end < mesh.vertexCount && mesh.windPhase[begin] == mesh.windPhase[end] &&
                   mesh.plantIndex[begin] == mesh.plantIndex[end] && mesh.fade[begin] == mesh.fade[end] &&
                   mesh.petal[begin] == mesh.petal[end] &&
                   grassv::SameBlade(mesh.deformation[begin].blade, mesh.deformation[end].blade)) ++end;
            uint16_t first = begin;
            while (first < end && mesh.deformation[first].t == 0.0f) ++first;
            const auto& tip = mesh.deformation[end - 1u];
            const bool point = first + 1u == end && tip.t == 1.0f &&
                               tip.sideOffset.x == 0.0f && tip.sideOffset.y == 0.0f && tip.sideOffset.z == 0.0f;
            if (first != end)
                mesh.blades[mesh.runCount++] = {grassv::PrepareBladeRest(mesh.deformation[begin].blade), first, end,
                                                point, mesh.fade[begin]};
            for (uint16_t i = begin; i < end; ++i) mesh.animated[i] = {mesh.deformation[i].sideOffset, mesh.deformation[i].t};
            begin = end;
        }
        mesh.materialCount = 0;
        for (uint16_t i = 0; i < mesh.vertexCount; ++i) {
            const auto& color = mesh.vertices[i].color;
            const MeshData::Material key{{color[0],color[1],color[2]}, mesh.deformation[i].t};
            uint8_t index = 0;
            while (index < mesh.materialCount &&
                   (mesh.materials[index].rgb != key.rgb || mesh.materials[index].height != key.height)) ++index;
            if (index == mesh.materialCount) {
                // Paletas futuras maiores usam Shade diretamente, sem acesso fora da reserva.
                if (mesh.materialCount == mesh.materials.size()) { mesh.materialIndex[i] = 255; continue; }
                mesh.materials[mesh.materialCount++] = key;
            }
            mesh.materialIndex[i] = index;
        }
    }
}

Chunk* FindChunk(Patch& patch, int32_t x, int32_t z) {
    for (auto& chunk : patch.chunks) {
        if (chunk.occupied && chunk.x == x && chunk.z == z) return &chunk;
    }
    return nullptr;
}

Chunk* AllocateChunk(Patch& patch) {
    for (auto& chunk : patch.chunks) {
        if (!chunk.occupied) return &chunk;
    }
    auto* oldest = &patch.chunks[0];
    for (auto& chunk : patch.chunks) {
        if (chunk.touchedFrame < oldest->touchedFrame) oldest = &chunk;
    }
    ++patch.evictions;
    return oldest;
}

constexpr u32 STATIC_LIST_END = 0xFFFFFFFFu; // SS_NULL do SoH Unbound (índices de 32 bits).

// Material do polígono estático de chão em (x, y, z), lido direto da colisão da cena com a mesma busca do jogo:
// célula da tabela estática que contém o ponto e a lista de chãos dela. Vale o polígono que contém (x, z) com o
// plano mais perto de y (até `tolerance`). Só leitura; sem tabela ou sem polígono, UNKNOWN_FLOOR_MATERIAL.
struct FloorSurface {
    uint8_t material = grassv::UNKNOWN_FLOOR_MATERIAL;
    int32_t type = -1; // Índice em surfaceTypeList.
    const SurfaceType* attributes = nullptr;
};

FloorSurface StaticFloorSurface(const CollisionContext& col, float x, float y, float z, float tolerance) {
    FloorSurface found;
    const CollisionHeader* header = col.colHeader;
    if (!header || !header->polyList || !header->vtxList || !header->surfaceTypeList || !col.lookupTbl ||
        !col.polyNodes.tbl || col.subdivAmount.x <= 0 || col.subdivAmount.y <= 0 || col.subdivAmount.z <= 0)
        return found;
    const auto sector = [](float p, float minimum, float inverse, s32 amount) {
        const float s = (p - minimum) * inverse;
        if (!(s >= 0.0f)) return 0;
        return s >= static_cast<float>(amount) ? amount - 1 : std::min(static_cast<s32>(s), amount - 1);
    };
    const s32 sx = sector(x, col.minBounds.x, col.subdivLengthInv.x, col.subdivAmount.x);
    const s32 sy = sector(y, col.minBounds.y, col.subdivLengthInv.y, col.subdivAmount.y);
    const s32 sz = sector(z, col.minBounds.z, col.subdivLengthInv.z, col.subdivAmount.z);
    const StaticLookup& lookup =
        col.lookupTbl[sx + sy * col.subdivAmount.x + sz * col.subdivAmount.x * col.subdivAmount.y];
    float best = tolerance;
    u32 node = lookup.floor.head;
    for (u32 guard = 0; node != STATIC_LIST_END && node < col.polyNodes.max && guard < col.polyNodes.max; ++guard) {
        const SSNode& entry = col.polyNodes.tbl[node];
        node = entry.next;
        if (entry.polyId < 0 || static_cast<u32>(entry.polyId) >= header->numPolygons) continue;
        const CollisionPoly& poly = header->polyList[entry.polyId];
        const float ny = COLPOLY_GET_NORMAL(poly.normal.y);
        if (ny <= 0.1f) continue;
        const u32 ia = COLPOLY_VTX_INDEX(poly.flags_vIA);
        const u32 ib = COLPOLY_VTX_INDEX(poly.flags_vIB);
        const u32 ic = COLPOLY_VTX_INDEX(poly.vIC);
        if (ia >= header->numVertices || ib >= header->numVertices || ic >= header->numVertices) continue;
        const Vec3i& a = header->vtxList[ia];
        const Vec3i& b = header->vtxList[ib];
        const Vec3i& c = header->vtxList[ic];
        // (x, z) dentro do triângulo projetado, com meia unidade de folga nas arestas compartilhadas.
        const auto edge = [x, z](const Vec3i& p, const Vec3i& q) {
            const float ex = static_cast<float>(q.x - p.x), ez = static_cast<float>(q.z - p.z);
            const float length = std::sqrt(ex * ex + ez * ez);
            return length > 0.0f ? (ex * (z - static_cast<float>(p.z)) - ez * (x - static_cast<float>(p.x))) / length
                                 : 0.0f;
        };
        const float e0 = edge(a, b), e1 = edge(b, c), e2 = edge(c, a);
        const bool inside = (e0 >= -0.5f && e1 >= -0.5f && e2 >= -0.5f) || (e0 <= 0.5f && e1 <= 0.5f && e2 <= 0.5f);
        if (!inside) continue;
        const float height = -(COLPOLY_GET_NORMAL(poly.normal.x) * x + COLPOLY_GET_NORMAL(poly.normal.z) * z +
                               static_cast<float>(poly.dist)) / ny;
        const float gap = std::fabs(height - y);
        if (gap < best) {
            best = gap;
            found.attributes = &header->surfaceTypeList[poly.type];
            found.material = found.attributes->material;
            found.type = poly.type;
        }
    }
    return found;
}

uint8_t StaticFloorMaterial(const CollisionContext& col, float x, float y, float z, float tolerance) {
    return StaticFloorSurface(col, x, y, z, tolerance).material;
}

const CollisionContext* SceneCollision(const Patch& patch) {
    const auto* play = patch.engine ? static_cast<const PlayState*>(patch.engine->get_play_state()) : nullptr;
    return play ? &play->colCtx : nullptr;
}

bool SamplePlant(Patch& patch, const grassv::Candidate& candidate, Plant& plant) {
    ++patch.sampled;
    // Os segmentos retos de caminho só valem quando o material do chão não pode ser lido (fica para depois do raio).
    const auto mask = grassv::ClassifyMask(candidate.worldX, candidate.worldZ, candidate.maskRoll, false);
    if (mask != grassv::MaskDecision::Allowed) {
        if (mask == grassv::MaskDecision::Structure) ++patch.maskedStructure;
        else ++patch.maskedSparse;
        return false;
    }

    ++patch.worldQueries;
    ShipOotWorldHitV1 floor{sizeof(ShipOotWorldHitV1)};
    const float rayY = patch.actor->actor.world.pos.y + RAYCAST_HEIGHT;
    const ShipNativeStatus raycast = patch.world->raycast_floor(candidate.worldX, rayY, candidate.worldZ, &floor);
    if (raycast != SHIP_NATIVE_OK || !floor.hit) {
        ++patch.missingFloor;
        return false;
    }
    float waterY = 0.0f;
    const bool underwater = patch.world->water_surface(candidate.worldX, candidate.worldZ, &waterY) ==
                                SHIP_NATIVE_OK && waterY > floor.pos[1] + 1.0f;
    const auto surface = grassv::ClassifySurface(true, floor.normal[1], underwater, floor.bg_id);
    if (surface != grassv::SurfaceDecision::Eligible) {
        CountSurface(patch, surface);
        return false;
    }

    // Chão de terra (caminhos), pedra (muros, pontes) e madeira não recebem grama (0.9.11).
    const auto* col = SceneCollision(patch);
    const FloorSurface center = col ? StaticFloorSurface(*col, candidate.worldX, floor.pos[1], candidate.worldZ, 4.0f)
                                    : FloorSurface{};
    const uint8_t material = center.material;
    ++patch.floorMaterials[material < 16u ? material : 16u];
    if (center.attributes && center.type >= 0 && center.type < static_cast<int32_t>(patch.floorTypes.size())) {
        auto& sample = patch.floorTypes[center.type];
        ++sample.count;
        sample.attributes = *center.attributes;
    }
    int outside = 0;
    if (material != grassv::UNKNOWN_FLOOR_MATERIAL && !grassv::GrassMaterial(material)) {
        ++patch.maskedMaterial;
        return false;
    }
    if (material != grassv::UNKNOWN_FLOOR_MATERIAL) {
        constexpr float reach = 14.0f;
        constexpr float offsets[4][2] = {{reach, 0.0f}, {-reach, 0.0f}, {0.0f, reach}, {0.0f, -reach}};
        for (const auto& offset : offsets) {
            const uint8_t neighbor = StaticFloorMaterial(*col, candidate.worldX + offset[0], floor.pos[1],
                                                         candidate.worldZ + offset[1], 24.0f);
            if (neighbor != grassv::UNKNOWN_FLOOR_MATERIAL && !grassv::GrassMaterial(neighbor)) ++outside;
        }
        if (outside) ++patch.edgePlants;
    }

    // Estradas (0.9.12): mesmo material da grama na colisão; a máscara vem da textura vista de cima.
    const auto road = grassv::roads::SampleEdge(candidate.worldX, floor.pos[1], candidate.worldZ);
    if (road.center == grassv::roads::RoadSample::Road || grassv::roads::EdgeRejects(road)) {
        ++patch.maskedRoad;
        return false;
    }
    float roadScale = 1.0f;
    if (road.center == grassv::roads::RoadSample::Unknown) {
        ++patch.roadUnknown;
        if (material == grassv::UNKNOWN_FLOOR_MATERIAL &&
            grassv::ClassifyMask(candidate.worldX, candidate.worldZ, candidate.maskRoll) == grassv::MaskDecision::Path) {
            ++patch.maskedPath;
            return false;
        }
    } else if (road.nearRoad || road.farRoad) {
        ++patch.roadEdge;
        roadScale = grassv::roads::EdgeScale(road);
    }

    if (grassv::IsDrawbridgeStone(candidate.worldX, floor.pos[1], candidate.worldZ)) {
        ++patch.maskedDrawbridge;
        return false;
    }
    const auto& origin = patch.actor->actor.world.pos;
    plant.x = candidate.worldX - origin.x;
    plant.y = floor.pos[1] - origin.y;
    plant.z = candidate.worldZ - origin.z;
    plant.floorNormal = {floor.normal[0], floor.normal[1], floor.normal[2]};
    plant.scale = candidate.scale * grassv::EdgeScale(outside) * roadScale;
    plant.yaw = candidate.yaw;
    plant.colorVariation = candidate.colorVariation;
    plant.windPhase = candidate.windPhase;
    return true;
}

void BuildChunk(Patch& patch, Chunk& chunk, int32_t chunkX, int32_t chunkZ) {
    patch.coverageLayout.dirty = true;
    chunk.occupied = true;
    chunk.ready = false;
    chunk.plantCount = 0;
    chunk.lastLod = 1;
    chunk.x = chunkX;
    chunk.z = chunkZ;
    chunk.touchedFrame = patch.updateFrame;
    ++patch.chunkBuilds;

    const auto& preset = CurrentPreset(patch);
    float heightTotal = 0.0f;
    for (uint32_t index = 0; index < preset.plantsPerChunk; ++index) {
        const auto candidate = grassv::MakeCandidate(patch.currentScene, chunkX, chunkZ, static_cast<int>(index));
        Plant& plant = chunk.plants[chunk.plantCount];
        if (!SamplePlant(patch, candidate, plant)) continue;
        plant.candidateIndex = index;
        ++chunk.plantCount;
        plant.flower = grassv::IsFlower(candidate.flowerRoll, candidate.colorVariation) ? 1u : 0u;
        heightTotal += plant.y + patch.actor->actor.world.pos.y;
        ++patch.plantsBuilt;
        if (plant.flower) ++patch.flowersBuilt;
    }
    chunk.centerY = chunk.plantCount ? heightTotal / static_cast<float>(chunk.plantCount) : patch.actor->actor.world.pos.y;
    BuildMeshes(chunk);
    chunk.ready = true;
    chunk.cutActive = patch.cut.table.HasChunk(chunk.x, chunk.z);
}

void BuildCoverageTile(Patch& patch, CoverageTile& tile, int32_t x, int32_t z) {
    patch.coverageLayout.dirty = true;
    tile.x = x;
    tile.z = z;
    const auto& preset = CurrentPreset(patch);
    constexpr int cells = grassv::COVERAGE_TILE_CELLS;
    for (int index = 0; index < static_cast<int>(tile.cells.size()); ++index) {
        auto& cell = tile.cells[index];
        cell.count = 0;
        const int32_t chunkX = x * cells + index % cells;
        const int32_t chunkZ = z * cells + index / cells;
        for (int i = 0; i < preset.coveragePlantsPerCell; ++i) {
            const auto candidate = grassv::MakeCandidate(patch.currentScene, chunkX, chunkZ, i);
            if (SamplePlant(patch, candidate, cell.plants[cell.count])) ++cell.count;
        }
    }
    tile.ready = true;
    ++patch.coverageBuilds;
}

float CoverageCenter(int32_t coordinate) {
    return (static_cast<float>(coordinate) + 0.5f) * grassv::COVERAGE_TILE_SIZE;
}

bool CoverageVisible(int32_t x, int32_t z, const ShipOotCameraViewV1& view, float distance) {
    return grassv::VisibleChunk(CoverageCenter(x), CoverageCenter(z), view.eye[0], view.eye[2],
                                view.at[0], view.at[2], view.fov, distance, true, grassv::COVERAGE_TILE_BOUND);
}

void MaintainCoverage(Patch& patch, const Player& player) {
    ShipOotCameraViewV1 view{sizeof(ShipOotCameraViewV1)};
    if (patch.camera->get_view(&view) != SHIP_NATIVE_OK) return;
    const auto& preset = CurrentPreset(patch);
    const int32_t anchorX = grassv::CoverageTileCoordinate(player.actor.world.pos.x);
    const int32_t anchorZ = grassv::CoverageTileCoordinate(player.actor.world.pos.z);
    const int radius = preset.coverageRadius;
    int32_t wantedX = 0;
    int32_t wantedZ = 0;
    float bestDistance = std::numeric_limits<float>::infinity();
    CoverageTile* next = nullptr;
    for (int32_t z = anchorZ - radius; z <= anchorZ + radius; ++z) {
        for (int32_t x = anchorX - radius; x <= anchorX + radius; ++x) {
            constexpr int cells = grassv::COVERAGE_TILE_CELLS;
            const int32_t firstX = x * cells;
            const int32_t firstZ = z * cells;
            if (grassv::InActiveRadius(firstX, firstZ, patch.anchorChunkX, patch.anchorChunkZ, preset.activeRadius) &&
                grassv::InActiveRadius(firstX + cells - 1, firstZ + cells - 1, patch.anchorChunkX,
                                      patch.anchorChunkZ, preset.activeRadius))
                continue;
            auto& tile = patch.coverageTiles[grassv::CoverageTileSlot(x, z)];
            if ((tile.ready && tile.x == x && tile.z == z) || !CoverageVisible(x, z, view, preset.drawDistance))
                continue;
            const float dx = CoverageCenter(x) - view.eye[0];
            const float dz = CoverageCenter(z) - view.eye[2];
            const float distance = dx * dx + dz * dz;
            if (distance < bestDistance) {
                bestDistance = distance;
                wantedX = x;
                wantedZ = z;
                next = &tile;
            }
        }
    }
    if (next) BuildCoverageTile(patch, *next, wantedX, wantedZ);
}

bool CoverageReadyFor(const Patch& patch, int32_t chunkX, int32_t chunkZ) {
    constexpr int32_t cells = grassv::COVERAGE_TILE_CELLS;
    const auto tileOf = [](int32_t c) { return c >= 0 ? c / cells : -((-c + cells - 1) / cells); };
    const int32_t x = tileOf(chunkX);
    const int32_t z = tileOf(chunkZ);
    const auto& tile = patch.coverageTiles[grassv::CoverageTileSlot(x, z)];
    return tile.ready && tile.x == x && tile.z == z;
}

void MaintainCache(Patch& patch) {
    if (!patch.actor) return;
    auto* player = static_cast<Player*>(patch.engine->get_player());
    if (!player) return;
    const auto& preset = CurrentPreset(patch);
    patch.anchorChunkX = grassv::ChunkCoordinate(player->actor.world.pos.x);
    patch.anchorChunkZ = grassv::ChunkCoordinate(player->actor.world.pos.z);
    ++patch.updateFrame;

    for (auto& chunk : patch.chunks) {
        if (!chunk.occupied) continue;
        if (grassv::InActiveRadius(chunk.x, chunk.z, patch.anchorChunkX, patch.anchorChunkZ, preset.activeRadius)) {
            chunk.touchedFrame = patch.updateFrame;
        } else if (chunk.ready && !CoverageReadyFor(patch, chunk.x, chunk.z)) {
            // Fica desenhado (sem tocar: é o primeiro a ceder a vaga) até a cobertura do lugar existir. Antes o
            // chunk saía na hora e a cobertura dele só nascia quadros depois: buraco atrás do Link (0.9.11).
            ++patch.lingering;
        } else {
            chunk.occupied = false;
            patch.coverageLayout.dirty = true;
            ++patch.evictions;
        }
    }
    if (patch.updateFrame % preset.generationInterval != 0u) return;

    int32_t wantedX = 0;
    int32_t wantedZ = 0;
    int bestDistance = 999;
    bool missing = false;
    for (int dz = -preset.activeRadius; dz <= preset.activeRadius; ++dz) {
        for (int dx = -preset.activeRadius; dx <= preset.activeRadius; ++dx) {
            const int32_t x = patch.anchorChunkX + dx;
            const int32_t z = patch.anchorChunkZ + dz;
            if (auto* existing = FindChunk(patch, x, z)) {
                existing->touchedFrame = patch.updateFrame;
                ++patch.cacheHits;
                continue;
            }
            ++patch.cacheMisses;
            const int distance = std::abs(dx) + std::abs(dz);
            if (distance < bestDistance) {
                bestDistance = distance;
                wantedX = x;
                wantedZ = z;
                missing = true;
            }
        }
    }
    if (missing) BuildChunk(patch, *AllocateChunk(patch), wantedX, wantedZ);
    else MaintainCoverage(patch, *player);
}

void SHIP_NATIVE_CALL PatchInit(void* user, void* actor, void*) {
    auto& patch = *static_cast<Patch*>(user);
    patch.actor = static_cast<PatchActor*>(actor);
    patch.actor->actor.scale = {1.0f, 1.0f, 1.0f};
    patch.actor->actor.uncullZoneForward = 6000.0f;
    patch.actor->actor.uncullZoneScale = 6000.0f;
    patch.actor->actor.uncullZoneDownward = 6000.0f;
    ShipOotWorldHitV1 center{sizeof(ShipOotWorldHitV1)};
    if (patch.world->raycast_floor(patch.actor->actor.world.pos.x,
                                   patch.actor->actor.world.pos.y + RAYCAST_HEIGHT,
                                   patch.actor->actor.world.pos.z, &center) == SHIP_NATIVE_OK && center.hit) {
        patch.actor->actor.world.pos.y = center.pos[1];
        patch.actor->actor.home.pos.y = center.pos[1];
    }
    ClearCache(patch);
}

void SHIP_NATIVE_CALL PatchDestroy(void* user, void*, void*) {
    auto& patch = *static_cast<Patch*>(user);
    patch.actor = nullptr;
    patch.spawned = false;
    ClearCache(patch);
}

void SHIP_NATIVE_CALL PatchUpdate(void* user, void*, void*) {
    auto& patch = *static_cast<Patch*>(user);
    if (patch.enabled && patch.active) {
        auto* play = static_cast<PlayState*>(patch.engine->get_play_state());
        if (!play) return;
        patch.profile.Begin(play->state.frames);
        grassprofile::Timer total(patch.profile, grassprofile::Total);
        grassprofile::Timer cache(patch.profile, grassprofile::Cache);
        MaintainCache(patch);
    }
}

Color CoverageColor(Color base, const GrassLight& light, const uint8_t* fogColor,
                    grasslight::Terms terms, float height, float density, float fog) {
    const auto rgb = grasslight::Shade({float(base.r), float(base.g), float(base.b)}, light, terms, height, density);
    std::array<uint8_t, 3> output{};
    for (size_t c = 0; c < rgb.size(); ++c)
        output[c] = grasslight::Byte(std::lerp(rgb[c], static_cast<float>(fogColor[c]), fog));
    return {output[0], output[1], output[2], base.a};
}

ShipOotRenderVertexV3 CoverageVertex(grass::Vec3 position, Color color) {
    return {{position.x, position.y, position.z}, {color.r, color.g, color.b, color.a}};
}

void PrepareCoverageLayout(Patch& patch, const ShipOotCameraViewV1& view, float limit, grass::Vec3 sideways) {
    auto& layout = patch.coverageLayout;
    const auto& origin = patch.actor->actor.world.pos;
    const std::array<float, 10> key{view.eye[0], view.eye[1], view.eye[2], view.at[0], view.at[2],
                                    view.fov, limit, origin.x, origin.y, origin.z};
    // Igualdade exata: nem movimentos subpixel reutilizam selecao antiga.
    if (!layout.dirty && layout.key == key) return;
    layout.key = key;
    layout.dirty = false;
    layout.tileCount = 0;
    layout.count = 0;
    for (const auto& tile : patch.coverageTiles) {
        if (!tile.ready || !CoverageVisible(tile.x, tile.z, view, limit)) continue;
        const float dx = CoverageCenter(tile.x) - view.eye[0];
        const float dz = CoverageCenter(tile.z) - view.eye[2];
        layout.tiles[layout.tileCount++] = {&tile, dx * dx + dz * dz, 0, 0};
    }
    std::sort(layout.tiles.begin(), layout.tiles.begin() + layout.tileCount,
        [](const CoverageVisibleTile& a, const CoverageVisibleTile& b) { return a.distanceSquared < b.distanceSquared; });
    const auto append = [&](grass::Vec3 root, const Plant& plant, float width, float height,
                            float lean, float fade, float distance, uint8_t tip) {
        const float sideX = sideways.x * width, sideZ = sideways.z * width;
        layout.placements[layout.count++] = {
            grassv::OffsetRoot(root, plant.floorNormal, -sideX, -sideZ),
            grassv::OffsetRoot(root, plant.floorNormal, sideX, sideZ), root,
            height, lean, fade, distance, plant.colorVariation, tip};
    };
    size_t processed = 0;
    for (; processed < layout.tileCount && layout.count < grassv::COVERAGE_FRAME_TRIANGLES; ++processed) {
        auto& visible = layout.tiles[processed];
        const auto& tile = *visible.tile;
        visible.begin = layout.count;
        constexpr int cells = grassv::COVERAGE_TILE_CELLS;
        for (int c = 0; c < static_cast<int>(tile.cells.size()); ++c) {
            const auto* detail = FindChunk(patch, tile.x * cells + c % cells, tile.z * cells + c / cells);
            if (detail && detail->ready) continue;
            const auto& cell = tile.cells[c];
            for (uint8_t j = 0; j < cell.count && layout.count < grassv::COVERAGE_FRAME_TRIANGLES; ++j) {
                const auto& plant = cell.plants[j];
                const float px = plant.x + origin.x - view.eye[0], pz = plant.z + origin.z - view.eye[2];
                const float distance = std::sqrt(px * px + pz * pz);
                const float fade = grassv::CoverageFade(distance, limit);
                if (fade < 0.09f || !grassv::KeepCoveragePlant(distance, limit, plant.windPhase)) continue;
                const float width = std::min(3.8f, 1.55f + distance * 0.0014f) * plant.scale * fade;
                const float height = (8.0f + 5.0f * plant.scale) * fade;
                const grass::Vec3 root{plant.x, plant.y - 0.5f, plant.z};
                append(root, plant, width, height, static_cast<float>(plant.windPhase % 13u) - 6.0f,
                       fade, distance, plant.colorVariation);
                const auto sideRoll = static_cast<uint8_t>(plant.yaw);
                if (layout.count < grassv::COVERAGE_FRAME_TRIANGLES && grassv::KeepCoverageSideBlade(distance, sideRoll)) {
                    const float offset = (sideRoll % 2u == 0u ? 1.55f : -1.55f) * width;
                    const auto side = grassv::OffsetRoot(root, plant.floorNormal, sideways.x * offset, sideways.z * offset);
                    append(side, plant, width * 0.68f, height * 0.70f, offset, 1.0f, distance,
                           static_cast<uint8_t>((plant.colorVariation + 1u) % 4u));
                }
            }
        }
        visible.end = layout.count;
    }
    layout.tileCount = processed;
}

void DrawCoverage(Patch& patch, PlayState& play, const ShipOotCameraViewV1& view, const GrassLight& light) {
    grassprofile::Timer cover(patch.profile, grassprofile::Cover);
    const float range = CurrentPreset(patch).drawDistance;
    const float limit = play.lightCtx.zFar > 0.0f ? std::min(range, play.lightCtx.zFar) : range;
    const auto& origin = patch.actor->actor.world.pos;
    const auto forward = grassv::UnitDirection({view.at[0] - view.eye[0], 0.0f, view.at[2] - view.eye[2]});
    const auto sideways = forward.x == 0.0f && forward.z == 0.0f
        ? grass::Vec3{1.0f, 0.0f, 0.0f} : grass::Vec3{forward.z, 0.0f, -forward.x};
    PrepareCoverageLayout(patch, view, limit, sideways);
    auto& layout = patch.coverageLayout;
    if (!layout.fullPartition.triangleCount) {
        for (uint16_t i = 0; i < grassv::COVERAGE_BATCH_TRIANGLES; ++i) {
            const auto index = static_cast<uint16_t>(3u * i);
            patch.coverageTriangles[i] = {{index, static_cast<uint16_t>(index + 1u), static_cast<uint16_t>(index + 2u)}};
        }
        grassmesh::PartitionMesh(patch.coverageTriangles.data(), grassv::COVERAGE_BATCH_TRIANGLES,
                                3u * grassv::COVERAGE_BATCH_TRIANGLES, layout.fullPartition);
    }
    uint16_t count = 0;
    float furthest = 0.0f;
    const auto submit = [&]() {
        if (!count) return;
        auto* partition = &layout.fullPartition;
        if (count != grassv::COVERAGE_BATCH_TRIANGLES) {
            partition = &layout.tailPartition;
            if (partition->triangleCount != count)
                grassmesh::PartitionMesh(patch.coverageTriangles.data(), count, 3u * count, *partition);
        }
        const ShipOotRenderMeshV3 mesh{sizeof(ShipOotRenderMeshV3), patch.coverageVertices.data(), 3u * count,
            patch.coverageTriangles.data(), count, LINKSPAN_OOT_RENDER_OPAQUE, LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED, 0};
        if (patch.meshBackend.SubmitMesh(patch.render, &play, mesh, partition) == SHIP_NATIVE_OK) {
            ++patch.meshSubmissions; ++patch.coverageSubmissions;
            patch.drawnCoverageTriangles += count;
            patch.profile.Drawn(3u * count, count);
            patch.coverageFurthest = std::max(patch.coverageFurthest, furthest);
        } else ++patch.renderFailures;
        count = 0; furthest = 0;
    };
    const float seconds = static_cast<float>(patch.lastPlayFrames) / 20.0f;
    for (size_t i = 0; i < layout.tileCount; ++i) {
        const auto& visible = layout.tiles[i];
        const auto& tile = *visible.tile;
        const float dx = CoverageCenter(tile.x) - view.eye[0], dz = CoverageCenter(tile.z) - view.eye[2];
        const float centerDistance = std::sqrt(visible.distanceSquared);
        const float gust = grasswind::Gust(CoverageCenter(tile.x), CoverageCenter(tile.z), patch.windSeconds, patch.wind.base);
        const auto wind = grassv::ComputeSceneWind(patch.wind, seconds, CoverageCenter(tile.x), CoverageCenter(tile.z),
                                                  0, CurrentPreset(patch).windStrength, gust);
        const float tileY = tile.cells[0].count ? tile.cells[0].plants[0].y + origin.y : origin.y;
        const auto frame = grasslight::Prepare(light.sun, {dx, tileY - view.eye[1], dz});
        const auto terms = grasslight::CoverageTerms(frame, {wind.x, wind.z});
        const float density = static_cast<float>(CurrentPreset(patch).plantsPerChunk) / grassv::MAX_PLANTS_PER_CHUNK;
        const float fog = 0.36f * (1.0f - grassv::CoverageFade(centerDistance, limit));
        std::array<Color, 4> roots{}, tips{};
        for (size_t c = 0; c < roots.size(); ++c) {
            roots[c] = CoverageColor(GRASS_ROOT[c], light, play.lightCtx.fogColor, terms, 0.0f, density, fog);
            tips[c] = CoverageColor(GRASS_TIP[c], light, play.lightCtx.fogColor, terms, 1.0f, density, fog);
        }
        const float sway = (sideways.x * wind.x + sideways.z * wind.z) * 0.55f;
        for (uint32_t j = visible.begin; j < visible.end; ++j) {
            const auto& placement = layout.placements[j];
            const float lean = (placement.lean + sway) * placement.fade;
            const grass::Vec3 tip{placement.root.x + sideways.x * lean,
                                  placement.root.y + placement.height, placement.root.z + sideways.z * lean};
            const auto index = static_cast<uint16_t>(3u * count);
            patch.coverageVertices[index] = CoverageVertex(placement.left, roots[placement.base]);
            patch.coverageVertices[index + 1] = CoverageVertex(placement.right, roots[placement.base]);
            patch.coverageVertices[index + 2] = CoverageVertex(tip, tips[placement.tip]);
            furthest = std::max(furthest, placement.distance);
            ++count;
            if (count == grassv::COVERAGE_BATCH_TRIANGLES) submit();
        }
        if (visible.end > visible.begin) ++patch.visibleCoverageTiles;
    }
    submit();
}

void DrawContactShadows(Patch& patch, void* play, const ContactMesh& source, float distance,
                        float eyeX, float eyeZ, const float* growth) {
    if (distance >= grassv::CONTACT_MAX_DISTANCE + DETAIL_BOUND) return;
    const auto& origin = patch.actor->actor.world.pos;
    uint16_t written = 0;
    for (uint16_t first = 0; first < source.vertexCount; first += grassv::CONTACT_VERTICES) {
        const auto& center = source.vertices[first];
        const float dx = center.position[0] + origin.x - eyeX;
        const float dz = center.position[2] + origin.z - eyeZ;
        const float plantGrowth = growth[source.plant[first / grassv::CONTACT_VERTICES]];
        const auto alpha = static_cast<uint8_t>(center.color[3] * plantGrowth *
                                                grassv::ContactOpacity(std::sqrt(dx * dx + dz * dz)));
        if (alpha == 0) continue;
        std::copy_n(source.vertices.begin() + first, grassv::CONTACT_VERTICES, patch.scratchVertices.begin() + written);
        patch.scratchVertices[written].color[3] = alpha;
        written += grassv::CONTACT_VERTICES;
    }
    if (written == 0) return;
    const uint32_t triangles = written / grassv::CONTACT_VERTICES * grassv::CONTACT_SIDES;
    const ShipOotRenderMeshV3 mesh{
        sizeof(ShipOotRenderMeshV3), patch.scratchVertices.data(), written, CONTACT_TRIANGLES.data(),
        triangles, LINKSPAN_OOT_RENDER_TRANSLUCENT, LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED, 0,
    };
    if (patch.meshBackend.SubmitMesh(patch.render, play, mesh) == SHIP_NATIVE_OK) {
        ++patch.meshSubmissions;
        patch.contactTriangles += triangles;
        patch.profile.Drawn(written);
    } else {
        ++patch.renderFailures;
    }
}

int WindSetting(const Patch& patch, const char* key, int fallback) {
    return patch.movement && patch.movement->get_setting_int
        ? patch.movement->get_setting_int(key, fallback) : fallback;
}

// Vento da cena compartilhado pelo detalhe, cobertura e tick das aparas.
void ReadSceneWind(Patch& patch, const PlayState& play) {
    const auto setting = [&patch](const char* key, int fallback) { return WindSetting(patch, key, fallback); };
    grasswind::Scene scene;
    scene.hostWind = setting("gDeveloperTools.WindField", 1) != 0;
    scene.direction = {float(play.envCtx.windDirection.x), float(play.envCtx.windDirection.y),
                       float(play.envCtx.windDirection.z)};
    scene.speed = float(play.envCtx.windSpeed);
    scene.skybox = play.skyboxId;
    scene.ambient = float(setting("gDeveloperTools.WindAmbient", 40));
    scene.override = setting("gDeveloperTools.WindSpeedOverride", -1);
    patch.wind = grassv::MakeSceneWindFrame(scene);
}

// Apenas chunks efetivamente enviados podem emitir. Hash barato antes da física por planta.
void EmitDrift(Patch& patch, const Chunk& chunk, const ShipOotCameraViewV1& view, float seconds,
               const float* growth) {
    const auto& origin = patch.actor->actor.world.pos;
    for (uint32_t i = 0; i < chunk.plantCount; ++i) {
        if (growth[i] < 0.95f) continue; // Planta extra ainda encolhida perto da borda da janela.
        const auto& plant = chunk.plants[i];
        const auto seed = grassdrift::Seed(chunk.x, chunk.z, plant.candidateIndex, patch.drift.ticks);
        if ((seed & 1023u) >= 3u) continue;
        const grassdrift::Vec3 root{plant.x + origin.x, plant.y - 1.15f + origin.y, plant.z + origin.z};
        if (!grassv::VisibleChunk(root.x, root.z, view.eye[0], view.eye[2], view.at[0], view.at[2],
                                 view.fov, grassdrift::Radius, true, 0.0f)) continue;
        const float scale = patch.cutEnabled && chunk.cutActive
            ? patch.cut.table.Scale({chunk.x, chunk.z, plant.candidateIndex}, patch.cut.ticks) : 1.0f;
        if (scale < 0.95f) continue; // Toco ou flor ainda em rebrota não solta material.
        const float angle = static_cast<float>(static_cast<uint16_t>(plant.yaw)) * 0.000095873799f;
        const float gust = grasswind::Gust(root.x, root.z, patch.windSeconds, patch.wind.base);
        const auto wind = grassv::ComputeSceneWind(patch.wind, seconds, root.x, root.z, plant.windPhase,
                                                  CurrentPreset(patch).windStrength, gust);
        const auto bend = patch.bendEnabled ? patch.bendField.Sample(root.x, root.z) : grass::Vec2{};
        const grass::Blade blade{{root.x, root.y, root.z},
            {root.x - std::sin(angle) * grassv::MAIN_BLADE.lean * plant.scale,
             root.y + grassv::MAIN_BLADE.height * plant.scale,
             root.z + std::cos(angle) * grassv::MAIN_BLADE.lean * plant.scale}};
        const auto tip = grass::ApplyToBlade(blade, 1.0f, {wind.x + bend.x, wind.z + bend.z});
        const Color color = plant.flower ? FLOWER_PETAL[plant.colorVariation % 4u] : Color{225, 215, 170, 255};
        patch.drift.TrySpawn({tip.x, root.y, tip.z}, tip.y - root.y,
            {view.eye[0], view.eye[1], view.eye[2]}, plant.flower != 0, {color.r, color.g, color.b, color.a},
            seed, patch.wind.base, patch.windSeconds);
    }
}

void DrawClippings(Patch& patch, void* play, const GrassLight& light, grass::Vec3 eye) {
    uint16_t count = 0;
    const auto& origin = patch.actor->actor.world.pos;
    const auto append = [&](const auto& p, bool shade) {
        if (!p.live) return;
        const float size = p.size * p.Fade();
        const float sine = std::sin(p.angle), cosine = std::cos(p.angle);
        // Sementes e pétalas tombam em volta do eixo local X enquanto giram; deitadas pareciam lascas de papel
        // (prova de 11/11). As aparas do corte (shade == false) mantêm o triângulo de antes.
        const float pitch = shade ? 1.1f * std::sin(1.7f * p.angle) : 0.0f;
        const float pitchSine = std::sin(pitch), pitchCosine = std::cos(pitch);
        ShipOotRenderVertexV3 lit{};
        std::copy(p.color.begin(), p.color.end(), lit.color);
        if (shade) {
            const auto frame = grasslight::Prepare(light.sun,
                {p.position.x - eye.x, p.position.y - eye.y, p.position.z - eye.z});
            ShadeGrassVertex(lit, 1.0f, light, grasslight::Evaluate({0.7f * sine, 1.5f, -0.7f * cosine}, frame), 0);
        }
        constexpr std::array<grasscut::Vec3, 3> corners{{{-1, 0, -0.5f}, {1, 0, -0.5f}, {0, 0.7f, 1}}};
        for (uint16_t c = 0; c < 3; ++c) {
            const grasscut::Vec3 v{corners[c].x, corners[c].y * pitchCosine - corners[c].z * pitchSine,
                                   corners[c].y * pitchSine + corners[c].z * pitchCosine};
            auto& out = patch.clippingVertices[3u * count + c];
            out.position[0] = p.position.x - origin.x + size * (v.x * cosine - v.z * sine);
            out.position[1] = p.position.y - origin.y + 0.3f + size * v.y;
            out.position[2] = p.position.z - origin.z + size * (v.x * sine + v.z * cosine);
            std::copy(std::begin(lit.color), std::end(lit.color), out.color);
            patch.clippingTriangles[count].indices[c] = static_cast<uint16_t>(3u * count + c);
        }
        ++count;
    };
    if (patch.cutEnabled) for (const auto& p : patch.cut.clippings.Pieces()) append(p, false);
    if (patch.driftEnabled) for (const auto& p : patch.drift.Pieces()) append(p, true);
    if (!count) return;
    // Como as aparas, fade geométrico no lote opaco: preserva o contrato visual existente.
    const ShipOotRenderMeshV3 mesh{sizeof(ShipOotRenderMeshV3), patch.clippingVertices.data(), 3u * count,
        patch.clippingTriangles.data(), count, LINKSPAN_OOT_RENDER_OPAQUE, LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED, 0};
    if (patch.meshBackend.SubmitMesh(patch.render, play, mesh) == SHIP_NATIVE_OK) {
        ++patch.meshSubmissions;
        patch.profile.Drawn(3u * count);
    } else ++patch.renderFailures;
}

void SHIP_NATIVE_CALL PatchDraw(void* user, void*, void* play) {
    auto& patch = *static_cast<Patch*>(user);
    if (!patch.enabled || !patch.active || !patch.actor) return;

    patch.profile.Begin(static_cast<PlayState*>(play)->state.frames);
    grassprofile::Timer total(patch.profile, grassprofile::Total);
    ShipOotCameraViewV1 view{sizeof(ShipOotCameraViewV1)};
    const bool cameraValid = patch.camera->get_view(&view) == SHIP_NATIVE_OK;
    auto* player = static_cast<Player*>(patch.engine->get_player());
    if (!cameraValid && !player) return;
    const float eyeX = cameraValid ? view.eye[0] : player->actor.world.pos.x;
    const float eyeZ = cameraValid ? view.eye[2] : player->actor.world.pos.z;
    const float atX = cameraValid ? view.at[0] : eyeX;
    const float atZ = cameraValid ? view.at[2] : eyeZ + 1.0f;
    const float fov = cameraValid ? view.fov : 60.0f;
    const float seconds = static_cast<float>(patch.lastPlayFrames) / 20.0f;
    const auto& preset = CurrentPreset(patch);
    auto& playState = *static_cast<PlayState*>(play);
    ReadSceneWind(patch, playState);
    const auto light = ReadGrassLight(playState);

    const auto preparedLight = grasslight::PrepareLight(light);
    patch.sunHeight = light.sun.y;
    patch.sunsetRim = 0.0f;
    patch.visibleChunks = 0;
    patch.distanceCulled = 0;
    patch.frustumCulled = 0;
    patch.lodDraws = {};
    patch.detailTriangles = {};
    patch.contactTriangles = 0;
    const bool emitDrift = cameraValid && patch.driftEnabled && patch.drift.BeginEmission();
    for (auto& chunk : patch.chunks) {
        if (!chunk.occupied || !chunk.ready || chunk.plantCount == 0u) continue;
        const float centerX = grassv::ChunkCenter(chunk.x);
        const float centerZ = grassv::ChunkCenter(chunk.z);
        const float dx = centerX - eyeX;
        const float dz = centerZ - eyeZ;
        const float distance = std::sqrt(dx * dx + dz * dz);
        if (distance > preset.drawDistance + DETAIL_BOUND) {
            ++patch.distanceCulled;
            continue;
        }
        if (!grassv::VisibleChunk(centerX, centerZ, eyeX, eyeZ, atX, atZ, fov, preset.drawDistance,
                                  cameraValid, DETAIL_BOUND)) {
            ++patch.frustumCulled;
            continue;
        }

        grassprofile::Timer section(patch.profile, grassprofile::Deform);
        chunk.lastLod = grassv::SeamlessLod(grassv::ChunkNearestDistance(chunk.x, chunk.z, eyeX, eyeZ), preset);
        std::array<float, grassv::MAX_PLANTS_PER_CHUNK> cutScales;
        if (patch.cutEnabled && chunk.cutActive) {
            for (uint32_t i = 0; i < chunk.plantCount; ++i)
                cutScales[i] = patch.cut.table.Scale({chunk.x, chunk.z, chunk.plants[i].candidateIndex}, patch.cut.ticks);
        }
        // Escala de cada planta (extras somem antes da borda da janela) e distância da raiz ao olho (lâminas que a
        // malha seguinte não tem somem antes da troca). Ver grassv::SeamlessLod.
        std::array<float, grassv::MAX_PLANTS_PER_CHUNK> growth;
        std::array<float, grassv::MAX_PLANTS_PER_CHUNK> plantDistance;
        {
            const auto& origin = patch.actor->actor.world.pos;
            for (uint32_t i = 0; i < chunk.plantCount; ++i) {
                const auto& plant = chunk.plants[i];
                const float worldX = plant.x + origin.x, worldZ = plant.z + origin.z;
                const float ex = worldX - eyeX, ez = worldZ - eyeZ;
                plantDistance[i] = std::sqrt(ex * ex + ez * ez);
                growth[i] = 1.0f;
                if (player) {
                    const float px = worldX - player->actor.world.pos.x, pz = worldZ - player->actor.world.pos.z;
                    growth[i] = grassv::ExtraGrowth(plant.candidateIndex, std::sqrt(px * px + pz * pz), preset);
                }
            }
        }
        const MeshData& source = chunk.lod[chunk.lastLod];
        if (!source.vertexCount || !source.triangleCount) continue;
        const float eyeY = cameraValid ? view.eye[1] : player->actor.world.pos.y;
        const auto frame = grasslight::Prepare(light.sun, {dx, chunk.centerY - eyeY, dz});
        patch.sunsetRim = std::max(patch.sunsetRim, frame.transmission);
        const float density = static_cast<float>(preset.plantsPerChunk) / grassv::MAX_PLANTS_PER_CHUNK;
        grass::Vec2 animatedRoot{};
        grass::Vec2 motion{};
        uint8_t animatedPhase = 0;
        bool sampledMotion = false;
        const float gust = grasswind::Gust(centerX, centerZ, patch.windSeconds, patch.wind.base);
        std::copy_n(source.vertices.begin(), source.vertexCount, patch.scratchVertices.begin());
        for (uint16_t run = 0; run < source.runCount; ++run) {
            const auto& blade = source.blades[run];
            const auto& root = blade.rest.blade.root;
            const uint8_t phase = source.windPhase[blade.begin];
            if (!sampledMotion || animatedRoot.x != root.x || animatedRoot.z != root.z || animatedPhase != phase) {
                const float worldX = root.x + patch.actor->actor.world.pos.x;
                const float worldZ = root.z + patch.actor->actor.world.pos.z;
                const auto wind = grassv::ComputeSceneWind(patch.wind, seconds, worldX, worldZ, phase,
                                                          preset.windStrength, gust);
                const auto bend = patch.bendEnabled ? patch.bendField.Sample(worldX, worldZ) : grass::Vec2{};
                motion = {wind.x + bend.x, wind.z + bend.z};
                animatedRoot = {root.x, root.z};
                animatedPhase = phase;
                sampledMotion = true;
            }
            const auto transform = grassv::PrepareBlade(blade.rest, motion);
            const uint16_t plantIndex = source.plantIndex[blade.begin];
            const float plantGrowth = growth[plantIndex];
            const float bladeScale = plantGrowth * grassv::BladeFade(blade.fade, plantDistance[plantIndex], preset);
            const bool flower = source.petal[blade.begin];
            // Flor encolhe em volta da ponta da lâmina principal, que por sua vez encolhe com a planta.
            const grass::Vec3 anchor = flower
                ? grass::Vec3{root.x + (transform.tip.x - root.x) * plantGrowth,
                              root.y + (transform.tip.y - root.y) * plantGrowth,
                              root.z + (transform.tip.z - root.z) * plantGrowth}
                : root;
            for (uint16_t i = blade.begin; i < blade.end; ++i) {
                const auto& vertex = source.animated[i];
                const grassv::BladeVertex meta{blade.rest.blade, vertex.side, vertex.t};
                auto deformed = blade.point ? transform.tip : grassv::DeformPreparedVertex(meta, transform);
                if (bladeScale < 1.0f) {
                    const grass::Vec3 pivot = flower ? transform.tip : root;
                    deformed = {anchor.x + (deformed.x - pivot.x) * bladeScale,
                                anchor.y + (deformed.y - pivot.y) * bladeScale,
                                anchor.z + (deformed.z - pivot.z) * bladeScale};
                }
                if (patch.cutEnabled && chunk.cutActive) {
                    const float scale = cutScales[source.plantIndex[i]];
                    const auto tip = source.petal[i] ? (bladeScale < 1.0f ? anchor : transform.tip) : deformed;
                    const auto cut = grasscut::Shape({root.x, root.y, root.z},
                        {deformed.x, deformed.y, deformed.z}, {tip.x, tip.y, tip.z}, scale, source.petal[i]);
                    deformed = {cut.x, cut.y, cut.z};
                }
                patch.scratchVertices[i].position[0] = deformed.x;
                patch.scratchVertices[i].position[1] = deformed.y;
                patch.scratchVertices[i].position[2] = deformed.z;
                ++patch.windVertexUpdates;
            }
        }
        section.Next(grassprofile::Light);
        // Mesma aproximação média de vento/iluminação no limite detalhe-cobertura.
        const auto meanWind = grassv::ComputeSceneWind(patch.wind, seconds, centerX, centerZ, 0,
                                                      preset.windStrength, gust);
        const auto mean = grasslight::CoverageTerms(frame, {meanWind.x, meanWind.z});
        const float blend = grasslight::CoverageBlend(distance);
        if (blend < 1.0f) {
            // R051: normais da geometria final (vento, dobra, corte e largura no terreno).
            std::fill_n(patch.scratchNormals.begin(), source.vertexCount, grass::Vec3{});
            const auto position = [&](uint16_t index) -> grass::Vec3 {
                const auto& v = patch.scratchVertices[index].position;
                return {v[0], v[1], v[2]};
            };
            for (uint16_t i = 0; i < source.triangleCount; ++i) {
                const auto& tri = source.triangles[i].indices;
                const auto n = grasslight::TriangleNormal(position(tri[0]), position(tri[1]), position(tri[2]));
                for (const auto index : tri) {
                    auto& sum = patch.scratchNormals[index];
                    sum = {sum.x+n.x, sum.y+n.y, sum.z+n.z};
                }
            }
        }
        std::array<grasslight::Material, 32> materials;
        for (uint8_t m = 0; m < source.materialCount; ++m) {
            const auto& material = source.materials[m];
            materials[m] = grasslight::PrepareMaterial(
                {float(material.rgb[0]),float(material.rgb[1]),float(material.rgb[2])}, material.height, density);
        }
        if (blend == 1.0f) {
            // A 0.9.8 ja usa a normal media neste intervalo: mesma Shade por material.
            std::array<std::array<uint8_t, 3>, 32> colors;
            for (uint8_t m = 0; m < source.materialCount; ++m) {
                const auto rgb = grasslight::ShadePrepared(materials[m], preparedLight, mean);
                for (size_t c = 0; c < 3; ++c) colors[m][c] = grasslight::Byte(rgb[c]);
            }
            for (uint16_t i = 0; i < source.vertexCount; ++i) {
                const auto m = source.materialIndex[i];
                if (m < source.materialCount) {
                    for (size_t c = 0; c < 3; ++c) patch.scratchVertices[i].color[c] = colors[m][c];
                } else ShadeGrassVertex(patch.scratchVertices[i], source.deformation[i].t, light, mean, density);
            }
        } else {
            grass::Vec3 previousNormal{};
            grasslight::Terms terms{};
            std::array<uint8_t, 3> previousColor{};
            uint8_t previousMaterial = 255;
            bool haveNormal = false;
            for (uint16_t i = 0; i < source.vertexCount; ++i) {
                const auto& normal = patch.scratchNormals[i];
                // Raizes pareadas e triangulos isolados repetem a mesma soma exata.
                // Reutilizar apenas entradas identicas, sem quantizar ou aproximar normais.
                if (!haveNormal || previousNormal.x != normal.x || previousNormal.y != normal.y || previousNormal.z != normal.z) {
                    terms = grasslight::Blend(grasslight::Evaluate(normal, frame), mean, blend);
                    previousNormal = normal;
                    haveNormal = true;
                    previousMaterial = 255;
                }
                const auto m = source.materialIndex[i];
                if (m < source.materialCount) {
                    if (m != previousMaterial) {
                        const auto rgb = grasslight::ShadePrepared(materials[m], preparedLight, terms);
                        for (size_t c = 0; c < 3; ++c) previousColor[c] = grasslight::Byte(rgb[c]);
                        previousMaterial = m;
                    }
                    for (size_t c = 0; c < 3; ++c) patch.scratchVertices[i].color[c] = previousColor[c];
                } else {
                    ShadeGrassVertex(patch.scratchVertices[i], source.deformation[i].t, light, terms, density);
                    previousMaterial = 255;
                }
            }
        }
        section.Next(grassprofile::Mesh);
        const ShipOotRenderMeshV3 mesh{
            sizeof(ShipOotRenderMeshV3), patch.scratchVertices.data(), source.vertexCount,
            source.triangles.data(), source.triangleCount, LINKSPAN_OOT_RENDER_OPAQUE,
            LINKSPAN_OOT_RENDER_MESH_DOUBLE_SIDED, 0,
        };
        if (patch.meshBackend.SubmitMesh(patch.render, play, mesh, &source.partition) == SHIP_NATIVE_OK) {
            ++patch.visibleChunks;
            patch.profile.Drawn(source.vertexCount, source.bladeCount);
            if (emitDrift) EmitDrift(patch, chunk, view, seconds, growth.data());
            ++patch.meshSubmissions;
            ++patch.lodDraws[chunk.lastLod];
            patch.detailTriangles[chunk.lastLod] += source.triangleCount;
            DrawContactShadows(patch, play, chunk.contact, distance, eyeX, eyeZ, growth.data());
        } else {
            ++patch.renderFailures;
        }
    }
    patch.visibleCoverageTiles = 0;
    patch.drawnCoverageTriangles = 0;
    patch.coverageSubmissions = 0;
    patch.coverageFurthest = 0.0f;
    patch.coverageBudgetHit = false;
    if (cameraValid) DrawCoverage(patch, playState, view, light);
    {
        grassprofile::Timer mesh(patch.profile, grassprofile::Mesh);
        DrawClippings(patch, play, light, {eyeX, cameraValid ? view.eye[1] : player->actor.world.pos.y, eyeZ});
    }
    if (patch.visibleChunks || patch.coverageSubmissions) ++patch.drawFrames;
}

ShipNativeStatus SHIP_NATIVE_CALL OnFrame(void* user, const ShipNativeHookCall* call) {
    auto& patch = *static_cast<Patch*>(user);
    const auto* payload = static_cast<const ShipOotPlayHookV1*>(call->payload);
    auto* play = payload ? static_cast<PlayState*>(payload->play_state) : nullptr;
    auto* player = static_cast<Player*>(patch.engine->get_player());
    auto* save = static_cast<SaveContext*>(patch.engine->get_save_context());
    if (!play || !player) {
        patch.gameplay = false;
        patch.active = false;
        patch.spawned = false;
        patch.actor = nullptr;
        ClearCache(patch);
        ResetBend(patch);
        patch.cut.Reset();
        patch.drift.Reset();
        return SHIP_NATIVE_OK;
    }

    patch.profile.Begin(play->state.frames);
    grassprofile::Timer total(patch.profile, grassprofile::Total);
    grassprofile::Timer tick(patch.profile, grassprofile::Tick);
    ResolveHyruleField(patch);
    const bool newPlayState = play->state.frames < patch.lastPlayFrames;
    const bool sceneChanged = patch.currentScene != play->sceneNum;
    if (newPlayState || sceneChanged || patch.bendPlay != play || play->gameplayFrames < patch.bendTick) {
        patch.spawned = false;
        patch.actor = nullptr;
        ClearCache(patch);
        ResetBend(patch, play, player);
        patch.cut.Reset();
        patch.drift.Reset();
    }
    patch.lastPlayFrames = play->state.frames;
    patch.currentScene = play->sceneNum;
    // Mesmo tick do WindField_Tick do host (gameplayFrames, guarda de pausa), antes de qualquer retorno.
    patch.windSeconds = patch.windClock.Step(
        reinterpret_cast<std::uintptr_t>(play), play->sceneNum, play->gameplayFrames,
        play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0,
        WindSetting(patch, "gDeveloperTools.WindField", 1) != 0);
    patch.gameplay = save && grassv::IsGameplayState(save->gameMode, save->fileNum);
    patch.active = patch.gameplay && patch.hyruleFieldScene >= 0 && patch.currentScene == patch.hyruleFieldScene;
    // Antes do retorno de patch já criado: a simulação independe de draw, LOD e cache.
    ReadSceneWind(patch, *play);
    patch.cut.Step(reinterpret_cast<std::uintptr_t>(play), play->sceneNum, play->gameplayFrames,
                   play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0,
                   patch.enabled && patch.active && patch.cutEnabled, patch.wind.base, patch.windSeconds);
    patch.drift.Step(reinterpret_cast<std::uintptr_t>(play), play->sceneNum, play->gameplayFrames,
                     play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0,
                     patch.enabled && patch.active && patch.driftEnabled, patch.wind.base, patch.windSeconds);
    AdvanceBend(patch, *play, *player);
    for (auto& chunk : patch.chunks)
        if (chunk.occupied && chunk.ready)
            chunk.cutActive = patch.cutEnabled && patch.cut.table.HasChunk(chunk.x, chunk.z);
    if (!patch.enabled || !patch.active || patch.spawned || play->state.frames <= 40u) return SHIP_NATIVE_OK;

    ++patch.spawnAttempts;
    const int32_t chunkX = grassv::ChunkCoordinate(player->actor.world.pos.x);
    const int32_t chunkZ = grassv::ChunkCoordinate(player->actor.world.pos.z);
    if (patch.engine->spawn_actor(patch.actorId, grassv::ChunkCenter(chunkX), player->actor.world.pos.y,
                                  grassv::ChunkCenter(chunkZ), 0, 0, 0, 0)) {
        patch.spawned = true;
    } else {
        ++patch.spawnFailures;
    }
    return SHIP_NATIVE_OK;
}

ShipNativeStatus SHIP_NATIVE_CALL Status(void* user, const char*, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    if (length != 0u) return SHIP_NATIVE_INVALID_ARGUMENT;
    auto& patch = *static_cast<Patch*>(user);
    const auto cpu = patch.profile.Read();
    uint32_t occupied = 0;
    uint32_t ready = 0;
    for (const auto& chunk : patch.chunks) {
        if (!chunk.occupied) continue;
        ++occupied;
        if (chunk.ready) ++ready;
    }
    // Histograma do material do chão nos acertos elegíveis ("16" = desconhecido), só as posições usadas.
    char materials[256] = "";
    {
        size_t used = 0;
        for (size_t m = 0; m < patch.floorMaterials.size() && used + 32 < sizeof(materials); ++m) {
            if (!patch.floorMaterials[m]) continue;
            const int wrote = std::snprintf(materials + used, sizeof(materials) - used, "%s%zu:%llu", used ? "," : "",
                                            m, static_cast<unsigned long long>(patch.floorMaterials[m]));
            if (wrote > 0) used += static_cast<size_t>(wrote);
        }
        if (!used) std::snprintf(materials, sizeof(materials), "none");
    }
    // Diagnóstico de caminhos: tipos de superfície vistos (índice:contagem:material/floorProperty/echo/luz/câmera/
    // isSoft/cavalo) e a superfície sob o Link.
    char types[1024] = "none";
    char under[160] = "none";
    const auto* play = patch.active ? static_cast<const PlayState*>(patch.engine->get_play_state()) : nullptr;
    if (play && play->sceneNum == patch.hyruleFieldScene) {
        const auto describe = [](char* out, size_t size, int32_t index, uint64_t count, const SurfaceType& s) {
            return std::snprintf(out, size, "%d:%llu:%u/%u/%u/%d/%d/%u/%u", static_cast<int>(index),
                                 static_cast<unsigned long long>(count), static_cast<unsigned>(s.material),
                                 static_cast<unsigned>(s.floorProperty), static_cast<unsigned>(s.echo),
                                 static_cast<int>(s.lightSetting), static_cast<int>(s.camera),
                                 static_cast<unsigned>(s.isSoft), static_cast<unsigned>(s.isHorseBlocked));
        };
        size_t used = 0;
        for (size_t t = 0; t < patch.floorTypes.size() && used + 64 < sizeof(types); ++t) {
            const auto& sample = patch.floorTypes[t];
            if (!sample.count) continue;
            if (used) types[used++] = ',';
            const int wrote = describe(types + used, sizeof(types) - used, static_cast<int32_t>(t), sample.count,
                                       sample.attributes);
            if (wrote > 0) used += static_cast<size_t>(wrote);
        }
        if (auto* player = static_cast<Player*>(patch.engine->get_player()); player && patch.world) {
            ShipOotWorldHitV1 hit{sizeof(ShipOotWorldHitV1)};
            const auto& p = player->actor.world.pos;
            if (patch.world->raycast_floor(p.x, p.y + 40.0f, p.z, &hit) == SHIP_NATIVE_OK && hit.hit) {
                const auto surface = StaticFloorSurface(play->colCtx, p.x, hit.pos[1], p.z, 4.0f);
                if (surface.attributes) {
                    const int road = static_cast<int>(grassv::roads::Sample(p.x, hit.pos[1], p.z));
                    const int wrote = std::snprintf(under, sizeof(under), "%.0f,%.0f,%.0f/road%d=", p.x, hit.pos[1],
                                                    p.z, road);
                    if (wrote > 0) {
                        describe(under + wrote, sizeof(under) - static_cast<size_t>(wrote), surface.type, 0,
                                 *surface.attributes);
                    }
                }
            }
        }
    }
    char text[4096];
    const int count = std::snprintf(
        text, sizeof(text),
        "mode=phase_v version=0.9.12 materials=%s types=%s under=%s mask_material=%llu edge_plants=%llu "
        "mask_road=%llu road_edge=%llu road_unknown=%llu lingering=%llu "
        "enabled=%u preset=%s debug=%u gameplay=%u scene=%d hyrule_field=%d active=%u "
        "spawned=%u anchor=%d,%d chunks=%u ready=%u cache_hit=%llu cache_miss=%llu builds=%llu evictions=%llu "
        "build_budget=1 full_rebuilds=0 sampled=%llu mask_path=%llu mask_structure=%llu mask_sparse=%llu "
        "world_queries=%llu missing_floor=%llu invalid_normal=%llu dynamic_surface=%llu submerged=%llu steep=%llu "
        "plants=%llu flowers=%llu visible=%u cull_distance=%u cull_frustum=%u lod0=%u lod1=%u lod2=%u "
        "mesh_submissions=%llu draw_per_plant=0 wind_vertices=%llu draw_frames=%llu render_fail=%llu "
        "spawn_attempts=%u spawn_fail=%u bend=%u bend_steps=%llu bend_arcs=%llu bend_discarded_ticks=%llu "
        "cut=%u cut_events=%llu cut_active=%u clippings=%u detail_tris=%u,%u,%u contact_tris=%u mask_drawbridge=%llu "
        "cover_builds=%llu cover_tiles=%u cover_triangles=%u cover_submissions=%u cover_furthest=%.0f "
        "cover_budget_hit=%u cover_draw_us=%.1f "
        "cpu_us_avg=%.1f cpu_us_max=%.1f cpu_frames=%llu us_tick=%.1f us_cache=%.1f "
        "us_deform=%.1f us_light=%.1f us_mesh=%.1f us_cover=%.1f verts=%u blades=%u "
        "drift=%u drift_active=%u drift_spawned=%llu "
        "sun_y=%.3f sunset_rim=%.3f windbase=%d,%d windscale=%d "
        "mesh_backend=%s mesh_overflow=%llu "
        "assets=original_vertex_palette atlas=source_svg save_dependency=0 layout=%s",
        materials, types, under, static_cast<unsigned long long>(patch.maskedMaterial),
        static_cast<unsigned long long>(patch.edgePlants), static_cast<unsigned long long>(patch.maskedRoad),
        static_cast<unsigned long long>(patch.roadEdge), static_cast<unsigned long long>(patch.roadUnknown),
        static_cast<unsigned long long>(patch.lingering),
        patch.enabled ? 1u : 0u, CurrentPreset(patch).name, patch.debug ? 1u : 0u, patch.gameplay ? 1u : 0u,
        patch.currentScene,
        patch.hyruleFieldScene, patch.active ? 1u : 0u, patch.spawned ? 1u : 0u, patch.anchorChunkX,
        patch.anchorChunkZ, occupied, ready, static_cast<unsigned long long>(patch.cacheHits),
        static_cast<unsigned long long>(patch.cacheMisses), static_cast<unsigned long long>(patch.chunkBuilds),
        static_cast<unsigned long long>(patch.evictions), static_cast<unsigned long long>(patch.sampled),
        static_cast<unsigned long long>(patch.maskedPath), static_cast<unsigned long long>(patch.maskedStructure),
        static_cast<unsigned long long>(patch.maskedSparse), static_cast<unsigned long long>(patch.worldQueries),
        static_cast<unsigned long long>(patch.missingFloor), static_cast<unsigned long long>(patch.invalidNormal),
        static_cast<unsigned long long>(patch.dynamicSurface), static_cast<unsigned long long>(patch.submerged),
        static_cast<unsigned long long>(patch.tooSteep), static_cast<unsigned long long>(patch.plantsBuilt),
        static_cast<unsigned long long>(patch.flowersBuilt), patch.visibleChunks, patch.distanceCulled,
        patch.frustumCulled, patch.lodDraws[0], patch.lodDraws[1], patch.lodDraws[2],
        static_cast<unsigned long long>(patch.meshSubmissions),
        static_cast<unsigned long long>(patch.windVertexUpdates), static_cast<unsigned long long>(patch.drawFrames),
        static_cast<unsigned long long>(patch.renderFailures), patch.spawnAttempts, patch.spawnFailures,
        patch.bendEnabled ? 1u : 0u, static_cast<unsigned long long>(patch.bendSteps),
        static_cast<unsigned long long>(patch.bendArcs), static_cast<unsigned long long>(patch.bendDiscardedTicks),
        patch.cutEnabled ? 1u : 0u, static_cast<unsigned long long>(patch.cut.events),
        static_cast<unsigned>(patch.cut.table.Count()), static_cast<unsigned>(patch.cut.clippings.Count()),
        patch.detailTriangles[0], patch.detailTriangles[1], patch.detailTriangles[2], patch.contactTriangles,
        static_cast<unsigned long long>(patch.maskedDrawbridge),
        static_cast<unsigned long long>(patch.coverageBuilds), patch.visibleCoverageTiles,
        patch.drawnCoverageTriangles, patch.coverageSubmissions, patch.coverageFurthest,
        patch.coverageBudgetHit ? 1u : 0u,
        cpu.us[grassprofile::Cover], cpu.us[grassprofile::Total], cpu.maximum,
        static_cast<unsigned long long>(cpu.frames), cpu.us[grassprofile::Tick], cpu.us[grassprofile::Cache],
        cpu.us[grassprofile::Deform], cpu.us[grassprofile::Light], cpu.us[grassprofile::Mesh], cpu.us[grassprofile::Cover],
        cpu.vertices, cpu.blades, patch.driftEnabled ? 1u : 0u, static_cast<unsigned>(patch.drift.Count()),
        static_cast<unsigned long long>(patch.drift.spawned),
        patch.sunHeight, patch.sunsetRim, static_cast<int>(patch.wind.base[0] * 10.0f),
        static_cast<int>(patch.wind.base[2] * 10.0f), static_cast<int>(patch.wind.scale * 100.0f),
        grassmesh::Backend::Name(), static_cast<unsigned long long>(patch.meshBackend.OverflowCount()),
        LINKSPAN_OOT_LAYOUT_ID);
    if (count < 0 || static_cast<size_t>(count) >= sizeof(text)) return SHIP_NATIVE_FAILURE;
    return write(writer, text, static_cast<uint32_t>(count));
}

ShipNativeStatus SHIP_NATIVE_CALL Toggle(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) patch.enabled = !patch.enabled;
    else if (Equals(data, length, "on")) patch.enabled = true;
    else if (Equals(data, length, "off")) patch.enabled = false;
    else return SHIP_NATIVE_INVALID_ARGUMENT;
    if (!patch.enabled) { ClearCache(patch); patch.cut.Reset(); patch.drift.Reset(); }
    return WriteText(write, writer, patch.enabled ? "enabled=1" : "enabled=0 baseline=vanilla");
}

ShipNativeStatus SHIP_NATIVE_CALL Preset(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    int index = -1;
    if (Equals(data, length, "cycle")) index = (patch.presetIndex + 1u) % grassv::PRESET_COUNT;
    else if (data) index = grassv::PresetIndex(std::string_view(data, length));
    if (index < 0) return SHIP_NATIVE_INVALID_ARGUMENT;
    if (patch.presetIndex != static_cast<uint8_t>(index)) {
        patch.presetIndex = static_cast<uint8_t>(index);
        ClearCache(patch);
    }
    char text[64];
    std::snprintf(text, sizeof(text), "preset=%s", CurrentPreset(patch).name);
    return WriteText(write, writer, text);
}

ShipNativeStatus SHIP_NATIVE_CALL Debug(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                        void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) patch.debug = !patch.debug;
    else if (Equals(data, length, "on")) patch.debug = true;
    else if (Equals(data, length, "off")) patch.debug = false;
    else return SHIP_NATIVE_INVALID_ARGUMENT;
    return WriteText(write, writer, patch.debug ? "debug=1" : "debug=0");
}

ShipNativeStatus SHIP_NATIVE_CALL Bend(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                      void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) patch.bendEnabled = !patch.bendEnabled;
    else if (Equals(data, length, "on")) patch.bendEnabled = true;
    else if (Equals(data, length, "off")) patch.bendEnabled = false;
    else return SHIP_NATIVE_INVALID_ARGUMENT;
    ResetBend(patch, static_cast<PlayState*>(patch.engine->get_play_state()),
              static_cast<Player*>(patch.engine->get_player())); // Sem impulsos antigos nem rebuild de cache.
    return WriteText(write, writer, patch.bendEnabled ? "bend=1" : "bend=0");
}

ShipNativeStatus SHIP_NATIVE_CALL Cut(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                     void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) patch.cutEnabled = !patch.cutEnabled;
    else if (Equals(data, length, "on")) patch.cutEnabled = true;
    else if (Equals(data, length, "off")) patch.cutEnabled = false;
    else return SHIP_NATIVE_INVALID_ARGUMENT;
    if (!patch.cutEnabled) patch.cut.Reset();
    return WriteText(write, writer, patch.cutEnabled ? "cut=1" : "cut=0");
}

ShipNativeStatus SHIP_NATIVE_CALL Drift(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                       void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) patch.driftEnabled = !patch.driftEnabled;
    else if (Equals(data, length, "on")) patch.driftEnabled = true;
    else if (Equals(data, length, "off")) patch.driftEnabled = false;
    else return SHIP_NATIVE_INVALID_ARGUMENT;
    if (!patch.driftEnabled) patch.drift.Reset();
    return WriteText(write, writer, patch.driftEnabled ? "drift=1" : "drift=0");
}

ShipNativeStatus SHIP_NATIVE_CALL Init(const ShipNativeRuntime* runtime, void** instance) {
    if (!runtime || !instance || runtime->size < sizeof(ShipNativeRuntime) || runtime->abi_major != 1u ||
        runtime->abi_minor < 2u || !runtime->get_service || !runtime->register_function || !runtime->register_hook)
        return SHIP_NATIVE_UNSUPPORTED;

    const auto* engine = static_cast<const ShipOotEngineV1*>(
        Service(runtime, LINKSPAN_OOT_ENGINE_SERVICE, LINKSPAN_OOT_ENGINE_VERSION, sizeof(ShipOotEngineV1)));
    if (!engine || !engine->layout_id || std::strcmp(engine->layout_id, LINKSPAN_OOT_LAYOUT_ID) != 0)
        return SHIP_NATIVE_UNSUPPORTED;
    const auto* actors = static_cast<const ShipOotActorsV1*>(
        Service(runtime, LINKSPAN_OOT_ACTORS_SERVICE, LINKSPAN_OOT_ACTORS_VERSION, sizeof(ShipOotActorsV1)));
    const auto* render = static_cast<const ShipOotRenderV3*>(
        Service(runtime, LINKSPAN_OOT_RENDER_SERVICE, LINKSPAN_OOT_RENDER_VERSION_3, sizeof(ShipOotRenderV3)));
    const auto* camera = static_cast<const ShipOotCameraV1*>(
        Service(runtime, LINKSPAN_OOT_CAMERA_SERVICE, LINKSPAN_OOT_CAMERA_VERSION, sizeof(ShipOotCameraV1)));
    const auto* scenes = static_cast<const ShipOotScenesV2*>(
        Service(runtime, LINKSPAN_OOT_SCENES_SERVICE, LINKSPAN_OOT_SCENES_VERSION_2, sizeof(ShipOotScenesV2)));
    const auto* world = static_cast<const ShipOotWorldV1*>(
        Service(runtime, LINKSPAN_OOT_WORLD_SERVICE, LINKSPAN_OOT_WORLD_VERSION, sizeof(ShipOotWorldV1)));
    if (!actors || !render || !camera || !scenes || !world) return SHIP_NATIVE_UNSUPPORTED;
#if !GRASS_MESH_HOST_DRAW_MESH
    if (!grassmesh::Backend::Supported(render)) return SHIP_NATIVE_UNSUPPORTED;
#endif
    const auto* movement = static_cast<const ShipOotMovementV1*>(
        Service(runtime, LINKSPAN_OOT_MOVEMENT_SERVICE, LINKSPAN_OOT_MOVEMENT_VERSION, sizeof(ShipOotMovementV1)));

    Patch* patch = nullptr;
    try {
        patch = new Patch; // Também constrói o vector do BendField.
    } catch (...) {
        return SHIP_NATIVE_FAILURE; // Nenhuma exceção cruza a ABI C, inclusive bad_alloc do vector.
    }
    if (!patch) return SHIP_NATIVE_FAILURE;
    if (!patch->meshBackend.Initialize()) {
        delete patch;
        return SHIP_NATIVE_FAILURE;
    }
    patch->engine = engine;
    patch->movement = movement;
    patch->actors = actors;
    patch->render = render;
    patch->camera = camera;
    patch->scenes = scenes;
    patch->world = world;

    const ShipOotActorTypeSpecV1 actorSpec{
        sizeof(ShipOotActorTypeSpecV1), ACTOR_NAME, ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, OBJECT_GAMEPLAY_KEEP,
        sizeof(PatchActor), PatchInit, PatchDestroy, PatchUpdate, PatchDraw, patch,
    };
    ShipNativeStatus result = patch->actors->register_actor_type(&actorSpec, &patch->actorId);
    if (result == SHIP_NATIVE_OK) {
        const ShipNativeHookSpec hook{sizeof(ShipNativeHookSpec), LINKSPAN_OOT_HOOK_PLAY_UPDATE,
                                      LINKSPAN_OOT_HOOKS_VERSION, sizeof(ShipOotPlayHookV1),
                                      SHIP_NATIVE_HOOK_OBSERVE, SHIP_NATIVE_HOOK_AFTER, 0, OnFrame, patch};
        uint64_t handle = 0;
        result = runtime->register_hook(runtime->context, &hook, &handle);
    }
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "status", Status, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "toggle", Toggle, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "preset", Preset, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "debug", Debug, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "bend", Bend, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "cut", Cut, patch);
    if (result == SHIP_NATIVE_OK) result = runtime->register_function(runtime->context, "drift", Drift, patch);
    if (result != SHIP_NATIVE_OK) {
        if (patch->actorId >= 0) patch->actors->unregister_actor_type(patch->actorId);
        delete patch;
        return result;
    }
    *instance = patch;
    return SHIP_NATIVE_OK;
}

void SHIP_NATIVE_CALL Shutdown(void* instance) {
    auto* patch = static_cast<Patch*>(instance);
    if (!patch) return;
    if (patch->actorId >= 0) patch->actors->unregister_actor_type(patch->actorId);
    ClearCache(*patch);
    delete patch;
}

} // namespace

extern "C" SHIP_NATIVE_EXPORT const ShipNativeDescriptor* SHIP_NATIVE_CALL ShipNative_Query(void) {
    // SDK v1 D15: ABI 1.4 (host_layout_id no manifesto).
    static const ShipNativeDescriptor descriptor{sizeof(ShipNativeDescriptor), SHIP_NATIVE_ABI_MAJOR, 4u, Init,
                                                  Shutdown};
    return &descriptor;
}
