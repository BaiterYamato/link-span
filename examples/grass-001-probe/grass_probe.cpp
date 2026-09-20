// GRASS-001: probe somente-leitura da superfície disponível para vegetação dinâmica.
// Não desenha nem altera estado: resolve Hyrule Field e amostra colisão/água em uma grade
// ao redor do Link. O resultado delimita o trabalho visual de GRASS-002 em diante.
#include <cstdio>
#include <cstring>
#include <new>

#include "grass_probe_core.h"
#include "oot_engine.h"
#include "oot_hooks.h"
#include "oot_layout_id.h"
#include "oot_render.h"
#include "oot_scenes.h"
#include "oot_world.h"
#include "z64.h"

namespace {

constexpr float SAMPLE_SPACING = 160.0f;
constexpr float SAMPLE_HEIGHT = 800.0f;
constexpr uint32_t SAMPLE_INTERVAL = 20u;

struct Probe {
    const ShipOotEngineV1* engine = nullptr;
    const ShipOotWorldV1* world = nullptr;
    const ShipOotScenesV2* scenes = nullptr;
    const ShipOotRenderV1* render = nullptr;
    int32_t hyruleFieldScene = -1;
    int32_t currentScene = -1;
    uint32_t frames = 0;
    uint32_t rounds = 0;
    uint32_t samples = 0;
    uint32_t floors = 0;
    uint32_t eligible = 0;
    uint32_t water = 0;
    uint32_t worldFailures = 0;
    int32_t chunkX = 0;
    int32_t chunkZ = 0;
    uint32_t chunkSeed = 0;
    bool active = false;
};

const void* Service(const ShipNativeRuntime* runtime, const char* name, uint32_t version, uint32_t size) {
    return runtime->get_service(runtime->context, name, version, size);
}

void ResolveHyruleField(Probe& probe) {
    if (probe.hyruleFieldScene >= 0) {
        return;
    }
    int32_t scene = -1;
    if (probe.scenes->find_scene("SCENE_HYRULE_FIELD", &scene) == SHIP_NATIVE_OK) {
        probe.hyruleFieldScene = scene;
    }
}

void SampleTerrain(Probe& probe, const Player& player) {
    const auto& center = player.actor.world.pos;
    probe.samples = 0;
    probe.floors = 0;
    probe.eligible = 0;
    probe.water = 0;
    probe.worldFailures = 0;
    probe.chunkX = grass001::ChunkCoordinate(center.x);
    probe.chunkZ = grass001::ChunkCoordinate(center.z);
    probe.chunkSeed = grass001::ChunkSeed(probe.currentScene, probe.chunkX, probe.chunkZ);

    for (int z = -1; z <= 1; ++z) {
        for (int x = -1; x <= 1; ++x) {
            const float sampleX = center.x + static_cast<float>(x) * SAMPLE_SPACING;
            const float sampleZ = center.z + static_cast<float>(z) * SAMPLE_SPACING;
            ++probe.samples;

            ShipOotWorldHitV1 floor{ sizeof(ShipOotWorldHitV1) };
            const ShipNativeStatus floorStatus =
                probe.world->raycast_floor(sampleX, center.y + SAMPLE_HEIGHT, sampleZ, &floor);
            if (floorStatus != SHIP_NATIVE_OK) {
                ++probe.worldFailures;
                continue;
            }
            if (!floor.hit) {
                continue;
            }
            ++probe.floors;

            float waterY = 0.0f;
            const bool submerged = probe.world->water_surface(sampleX, sampleZ, &waterY) == SHIP_NATIVE_OK &&
                                   waterY > floor.pos[1] + 1.0f;
            if (submerged) {
                ++probe.water;
            }
            if (grass001::SurfaceIsEligible(floor.normal[1], submerged)) {
                ++probe.eligible;
            }
        }
    }
    ++probe.rounds;
}

ShipNativeStatus SHIP_NATIVE_CALL OnFrame(void* user, const ShipNativeHookCall* call) {
    auto& probe = *static_cast<Probe*>(user);
    const auto* payload = static_cast<const ShipOotPlayHookV1*>(call->payload);
    const auto* play = static_cast<const PlayState*>(payload->play_state);
    const auto* player = static_cast<const Player*>(probe.engine->get_player());
    if (!play || !player) {
        probe.active = false;
        return SHIP_NATIVE_OK;
    }

    ResolveHyruleField(probe);
    probe.currentScene = play->sceneNum;
    probe.active = probe.hyruleFieldScene >= 0 && probe.currentScene == probe.hyruleFieldScene;
    ++probe.frames;
    if (probe.active && probe.frames % SAMPLE_INTERVAL == 0u) {
        SampleTerrain(probe, *player);
    }
    return SHIP_NATIVE_OK;
}

ShipNativeStatus SHIP_NATIVE_CALL Status(void* user, const char*, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    if (length != 0u) {
        return SHIP_NATIVE_INVALID_ARGUMENT;
    }
    const auto& probe = *static_cast<const Probe*>(user);
    char text[384];
    const int count = std::snprintf(
        text, sizeof(text),
        "mode=inventory scene=%d hyrule_field=%d active=%u rounds=%u samples=%u floor=%u eligible=%u water=%u "
        "world_fail=%u chunk=%d,%d seed=%08X render=display_list_scoped",
        probe.currentScene, probe.hyruleFieldScene, probe.active ? 1u : 0u, probe.rounds, probe.samples,
        probe.floors, probe.eligible, probe.water, probe.worldFailures, probe.chunkX, probe.chunkZ,
        probe.chunkSeed);
    if (count < 0 || static_cast<size_t>(count) >= sizeof(text)) {
        return SHIP_NATIVE_FAILURE;
    }
    return write(writer, text, static_cast<uint32_t>(count));
}

ShipNativeStatus SHIP_NATIVE_CALL Init(const ShipNativeRuntime* runtime, void** instance) {
    if (!runtime || !instance || runtime->size < sizeof(ShipNativeRuntime) || runtime->abi_major != 1u ||
        runtime->abi_minor < 2u || !runtime->get_service || !runtime->register_function ||
        !runtime->register_hook) {
        return SHIP_NATIVE_UNSUPPORTED;
    }

    const auto* engine = static_cast<const ShipOotEngineV1*>(
        Service(runtime, LINKSPAN_OOT_ENGINE_SERVICE, LINKSPAN_OOT_ENGINE_VERSION, sizeof(ShipOotEngineV1)));
    if (!engine || !engine->layout_id || std::strcmp(engine->layout_id, LINKSPAN_OOT_LAYOUT_ID) != 0) {
        return SHIP_NATIVE_UNSUPPORTED;
    }
    const auto* world = static_cast<const ShipOotWorldV1*>(
        Service(runtime, LINKSPAN_OOT_WORLD_SERVICE, LINKSPAN_OOT_WORLD_VERSION, sizeof(ShipOotWorldV1)));
    const auto* scenes = static_cast<const ShipOotScenesV2*>(
        Service(runtime, LINKSPAN_OOT_SCENES_SERVICE, LINKSPAN_OOT_SCENES_VERSION_2, sizeof(ShipOotScenesV2)));
    const auto* render = static_cast<const ShipOotRenderV1*>(
        Service(runtime, LINKSPAN_OOT_RENDER_SERVICE, LINKSPAN_OOT_RENDER_VERSION, sizeof(ShipOotRenderV1)));
    if (!world || !scenes || !render) {
        return SHIP_NATIVE_UNSUPPORTED;
    }

    auto* probe = new (std::nothrow) Probe;
    if (!probe) {
        return SHIP_NATIVE_FAILURE;
    }
    probe->engine = engine;
    probe->world = world;
    probe->scenes = scenes;
    probe->render = render;
    *instance = probe;

    const ShipNativeHookSpec hook{ sizeof(ShipNativeHookSpec), LINKSPAN_OOT_HOOK_PLAY_UPDATE,
                                   LINKSPAN_OOT_HOOKS_VERSION, sizeof(ShipOotPlayHookV1),
                                   SHIP_NATIVE_HOOK_OBSERVE, SHIP_NATIVE_HOOK_AFTER, 0, OnFrame, probe };
    uint64_t handle = 0;
    ShipNativeStatus result = runtime->register_hook(runtime->context, &hook, &handle);
    if (result == SHIP_NATIVE_OK) {
        result = runtime->register_function(runtime->context, "status", Status, probe);
    }
    return result;
}

void SHIP_NATIVE_CALL Shutdown(void* instance) {
    delete static_cast<Probe*>(instance);
}

} // namespace

extern "C" SHIP_NATIVE_EXPORT const ShipNativeDescriptor* SHIP_NATIVE_CALL ShipNative_Query(void) {
    static const ShipNativeDescriptor descriptor{ sizeof(ShipNativeDescriptor), SHIP_NATIVE_ABI_MAJOR, 2u, Init,
                                                  Shutdown };
    return &descriptor;
}
