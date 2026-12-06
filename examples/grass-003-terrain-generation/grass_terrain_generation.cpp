// GRASS-003: geracao deterministica, mascara e amostragem de terreno.
// Um unico ator agrega o recorte; batching e culling pertencem ao GRASS-004.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "grass_terrain_generation_core.h"
#include "oot_actors.h"
#include "oot_engine.h"
#include "oot_hooks.h"
#include "oot_layout_id.h"
#include "oot_render.h"
#include "oot_scenes.h"
#include "oot_world.h"
#include "z64.h"

namespace {

constexpr const char* ACTOR_NAME = "linkspan.hyrule_field_dynamic_vegetation.generator";
constexpr const char* MODEL = "objects/gameplay_keep/gGrassBladesDL";
constexpr float RAYCAST_HEIGHT = 800.0f;

struct Blade {
    float x;
    float y;
    float z;
    float scale;
    int16_t yaw;
    uint8_t colorVariation;
    uint8_t windPhase;
    uint8_t valid;
};

struct PatchActor {
    Actor actor;
    Blade blades[grass003::CANDIDATE_COUNT];
    uint32_t eligible;
};

struct Patch {
    const ShipOotEngineV1* engine = nullptr;
    const ShipOotActorsV1* actors = nullptr;
    const ShipOotRenderV1* render = nullptr;
    const ShipOotScenesV2* scenes = nullptr;
    const ShipOotWorldV1* world = nullptr;
    int16_t actorId = -1;
    int32_t hyruleFieldScene = -1;
    int32_t currentScene = -1;
    int32_t anchorChunkX = 0;
    int32_t anchorChunkZ = 0;
    uint32_t lastPlayFrames = 0;
    uint32_t spawnAttempts = 0;
    uint32_t spawnFailures = 0;
    uint32_t sampled = 0;
    uint32_t maskedPath = 0;
    uint32_t maskedSparse = 0;
    uint32_t worldQueries = 0;
    uint32_t missingFloor = 0;
    uint32_t invalidNormal = 0;
    uint32_t dynamicSurface = 0;
    uint32_t submerged = 0;
    uint32_t tooSteep = 0;
    uint32_t capped = 0;
    uint32_t eligible = 0;
    uint32_t drawFrames = 0;
    uint32_t drawCalls = 0;
    uint32_t renderFailures = 0;
    bool enabled = true;
    bool active = false;
    bool spawned = false;
};

const void* Service(const ShipNativeRuntime* runtime, const char* name, uint32_t version, uint32_t size) {
    return runtime->get_service(runtime->context, name, version, size);
}

bool Equals(const char* value, uint32_t length, const char* expected) {
    const size_t expectedLength = std::strlen(expected);
    return length == expectedLength && value && std::memcmp(value, expected, length) == 0;
}

ShipNativeStatus WriteText(ShipNativeWriteFn write, void* writer, const char* text) {
    return write(writer, text, static_cast<uint32_t>(std::strlen(text)));
}

void ResolveHyruleField(Patch& patch) {
    if (patch.hyruleFieldScene >= 0) {
        return;
    }
    int32_t scene = -1;
    if (patch.scenes->find_scene("SCENE_HYRULE_FIELD", &scene) == SHIP_NATIVE_OK) {
        patch.hyruleFieldScene = scene;
    }
}

void ResetGenerationCounters(Patch& patch) {
    patch.sampled = 0;
    patch.maskedPath = 0;
    patch.maskedSparse = 0;
    patch.worldQueries = 0;
    patch.missingFloor = 0;
    patch.invalidNormal = 0;
    patch.dynamicSurface = 0;
    patch.submerged = 0;
    patch.tooSteep = 0;
    patch.capped = 0;
    patch.eligible = 0;
}

void CountSurfaceDecision(Patch& patch, grass003::SurfaceDecision decision) {
    switch (decision) {
        case grass003::SurfaceDecision::MissingFloor:
            ++patch.missingFloor;
            break;
        case grass003::SurfaceDecision::InvalidNormal:
            ++patch.invalidNormal;
            break;
        case grass003::SurfaceDecision::DynamicSurface:
            ++patch.dynamicSurface;
            break;
        case grass003::SurfaceDecision::Submerged:
            ++patch.submerged;
            break;
        case grass003::SurfaceDecision::TooSteep:
            ++patch.tooSteep;
            break;
        case grass003::SurfaceDecision::Eligible:
            break;
    }
}

void SHIP_NATIVE_CALL PatchInit(void* user, void* actor, void*) {
    auto& patch = *static_cast<Patch*>(user);
    auto* instance = static_cast<PatchActor*>(actor);
    instance->actor.scale = { 1.0f, 1.0f, 1.0f };
    instance->actor.uncullZoneForward = 1800.0f;
    instance->actor.uncullZoneScale = 1800.0f;
    instance->actor.uncullZoneDownward = 1800.0f;
    instance->eligible = 0;
    for (auto& blade : instance->blades) {
        blade = {};
    }
    ResetGenerationCounters(patch);

    ShipOotWorldHitV1 center{ sizeof(ShipOotWorldHitV1) };
    if (patch.world->raycast_floor(instance->actor.world.pos.x,
                                   instance->actor.world.pos.y + RAYCAST_HEIGHT,
                                   instance->actor.world.pos.z, &center) == SHIP_NATIVE_OK && center.hit) {
        instance->actor.world.pos.y = center.pos[1];
        instance->actor.home.pos.y = center.pos[1];
    }

    patch.anchorChunkX = grass003::ChunkCoordinate(instance->actor.world.pos.x);
    patch.anchorChunkZ = grass003::ChunkCoordinate(instance->actor.world.pos.z);
    const float patchCenterX = grass003::ChunkCenter(patch.anchorChunkX);
    const float patchCenterZ = grass003::ChunkCenter(patch.anchorChunkZ);
    int bladeSlot = 0;

    for (int chunkOffsetZ = -grass003::PATCH_CHUNK_RADIUS;
         chunkOffsetZ <= grass003::PATCH_CHUNK_RADIUS; ++chunkOffsetZ) {
        for (int chunkOffsetX = -grass003::PATCH_CHUNK_RADIUS;
             chunkOffsetX <= grass003::PATCH_CHUNK_RADIUS; ++chunkOffsetX) {
            const int32_t chunkX = patch.anchorChunkX + chunkOffsetX;
            const int32_t chunkZ = patch.anchorChunkZ + chunkOffsetZ;
            for (int localIndex = 0; localIndex < grass003::CANDIDATES_PER_CHUNK; ++localIndex) {
                ++patch.sampled;
                const auto candidate = grass003::MakeCandidate(patch.currentScene, chunkX, chunkZ, localIndex);
                const auto mask = grass003::ClassifyMask(candidate.worldX, candidate.worldZ, patchCenterX,
                                                         patchCenterZ, candidate.maskRoll);
                if (mask != grass003::MaskDecision::Allowed) {
                    if (mask == grass003::MaskDecision::Path) {
                        ++patch.maskedPath;
                    } else {
                        ++patch.maskedSparse;
                    }
                    continue;
                }

                ++patch.worldQueries;
                ShipOotWorldHitV1 floor{ sizeof(ShipOotWorldHitV1) };
                const ShipNativeStatus raycast = patch.world->raycast_floor(
                    candidate.worldX, instance->actor.world.pos.y + RAYCAST_HEIGHT, candidate.worldZ, &floor);
                if (raycast != SHIP_NATIVE_OK || !floor.hit) {
                    ++patch.missingFloor;
                    continue;
                }
                float waterY = 0.0f;
                const bool submerged = patch.world->water_surface(candidate.worldX, candidate.worldZ, &waterY) ==
                                           SHIP_NATIVE_OK &&
                                       waterY > floor.pos[1] + 1.0f;
                const auto surface =
                    grass003::ClassifySurface(true, floor.normal[1], submerged, floor.bg_id);
                if (surface != grass003::SurfaceDecision::Eligible) {
                    CountSurfaceDecision(patch, surface);
                    continue;
                }
                if (bladeSlot >= grass003::MAX_RENDERED) {
                    ++patch.capped;
                    continue;
                }

                auto& blade = instance->blades[bladeSlot++];
                blade.x = candidate.worldX - instance->actor.world.pos.x;
                blade.y = floor.pos[1] - instance->actor.world.pos.y;
                blade.z = candidate.worldZ - instance->actor.world.pos.z;
                blade.scale = candidate.scale;
                blade.yaw = candidate.yaw;
                blade.colorVariation = candidate.colorVariation;
                blade.windPhase = candidate.windPhase;
                blade.valid = 1u;
            }
        }
    }
    instance->eligible = static_cast<uint32_t>(bladeSlot);
    patch.eligible = instance->eligible;
}

void SHIP_NATIVE_CALL PatchDestroy(void* user, void*, void*) {
    auto& patch = *static_cast<Patch*>(user);
    patch.spawned = false;
    patch.eligible = 0;
}

void SHIP_NATIVE_CALL PatchUpdate(void*, void*, void*) {
}

void SHIP_NATIVE_CALL PatchDraw(void* user, void* actor, void* play) {
    auto& patch = *static_cast<Patch*>(user);
    const auto* instance = static_cast<const PatchActor*>(actor);
    if (!patch.enabled || !patch.active || instance->eligible == 0u) {
        return;
    }

    uint32_t drawn = 0;
    for (const auto& blade : instance->blades) {
        if (!blade.valid) {
            continue;
        }
        if (patch.render->matrix_push() != SHIP_NATIVE_OK) {
            ++patch.renderFailures;
            continue;
        }
        bool ok = patch.render->matrix_translate(blade.x, blade.y, blade.z) == SHIP_NATIVE_OK;
        ok = patch.render->matrix_rotate_zyx(0, blade.yaw, 0) == SHIP_NATIVE_OK && ok;
        const float scale = 0.01f * blade.scale;
        ok = patch.render->matrix_scale(scale, scale, scale) == SHIP_NATIVE_OK && ok;
        ok = patch.render->draw_display_list(play, MODEL, LINKSPAN_OOT_RENDER_OPAQUE) == SHIP_NATIVE_OK && ok;
        if (patch.render->matrix_pop() != SHIP_NATIVE_OK) {
            ok = false;
        }
        if (ok) {
            ++drawn;
        } else {
            ++patch.renderFailures;
        }
    }
    if (drawn != 0u) {
        ++patch.drawFrames;
        patch.drawCalls += drawn;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL OnFrame(void* user, const ShipNativeHookCall* call) {
    auto& patch = *static_cast<Patch*>(user);
    const auto* payload = static_cast<const ShipOotPlayHookV1*>(call->payload);
    auto* play = payload ? static_cast<PlayState*>(payload->play_state) : nullptr;
    auto* player = static_cast<Player*>(patch.engine->get_player());
    if (!play || !player) {
        patch.active = false;
        patch.spawned = false;
        return SHIP_NATIVE_OK;
    }

    ResolveHyruleField(patch);
    const bool newPlayState = play->state.frames < patch.lastPlayFrames;
    const bool sceneChanged = patch.currentScene != play->sceneNum;
    if (newPlayState || sceneChanged) {
        patch.spawned = false;
        patch.eligible = 0;
    }
    patch.lastPlayFrames = play->state.frames;
    patch.currentScene = play->sceneNum;
    patch.active = patch.hyruleFieldScene >= 0 && patch.currentScene == patch.hyruleFieldScene;

    if (!patch.enabled || !patch.active || patch.spawned || play->state.frames <= 40u) {
        return SHIP_NATIVE_OK;
    }

    ++patch.spawnAttempts;
    const auto& pos = player->actor.world.pos;
    const int32_t chunkX = grass003::ChunkCoordinate(pos.x);
    const int32_t chunkZ = grass003::ChunkCoordinate(pos.z);
    const float x = grass003::ChunkCenter(chunkX);
    const float z = grass003::ChunkCenter(chunkZ);
    if (patch.engine->spawn_actor(patch.actorId, x, pos.y, z, 0, 0, 0, 0)) {
        patch.spawned = true;
    } else {
        ++patch.spawnFailures;
    }
    return SHIP_NATIVE_OK;
}

ShipNativeStatus SHIP_NATIVE_CALL Status(void* user, const char*, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    if (length != 0u) {
        return SHIP_NATIVE_INVALID_ARGUMENT;
    }
    const auto& patch = *static_cast<const Patch*>(user);
    char text[768];
    const int count = std::snprintf(
        text, sizeof(text),
        "mode=terrain_generation schema=%u enabled=%u scene=%d hyrule_field=%d active=%u spawned=%u "
        "anchor_chunk=%d,%d sampled=%u mask_path=%u mask_sparse=%u world_queries=%u missing_floor=%u "
        "invalid_normal=%u dynamic_surface=%u submerged=%u steep=%u capped=%u eligible=%u max_rendered=%d "
        "spawn_attempts=%u spawn_fail=%u draw_frames=%u draw_calls=%u render_fail=%u model=%s layout=%s",
        grass003::SEED_SCHEMA_VERSION, patch.enabled ? 1u : 0u, patch.currentScene, patch.hyruleFieldScene,
        patch.active ? 1u : 0u, patch.spawned ? 1u : 0u, patch.anchorChunkX, patch.anchorChunkZ,
        patch.sampled, patch.maskedPath, patch.maskedSparse, patch.worldQueries, patch.missingFloor,
        patch.invalidNormal, patch.dynamicSurface, patch.submerged, patch.tooSteep, patch.capped,
        patch.eligible, grass003::MAX_RENDERED, patch.spawnAttempts, patch.spawnFailures, patch.drawFrames,
        patch.drawCalls, patch.renderFailures, MODEL, LINKSPAN_OOT_LAYOUT_ID);
    if (count < 0 || static_cast<size_t>(count) >= sizeof(text)) {
        return SHIP_NATIVE_FAILURE;
    }
    return write(writer, text, static_cast<uint32_t>(count));
}

ShipNativeStatus SHIP_NATIVE_CALL Toggle(void* user, const char* data, uint32_t length, ShipNativeWriteFn write,
                                         void* writer) {
    auto& patch = *static_cast<Patch*>(user);
    if (length == 0u || Equals(data, length, "toggle")) {
        patch.enabled = !patch.enabled;
    } else if (Equals(data, length, "on")) {
        patch.enabled = true;
    } else if (Equals(data, length, "off")) {
        patch.enabled = false;
    } else {
        return SHIP_NATIVE_INVALID_ARGUMENT;
    }
    return WriteText(write, writer, patch.enabled ? "enabled=1" : "enabled=0");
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
    const auto* actors = static_cast<const ShipOotActorsV1*>(
        Service(runtime, LINKSPAN_OOT_ACTORS_SERVICE, LINKSPAN_OOT_ACTORS_VERSION, sizeof(ShipOotActorsV1)));
    const auto* render = static_cast<const ShipOotRenderV1*>(
        Service(runtime, LINKSPAN_OOT_RENDER_SERVICE, LINKSPAN_OOT_RENDER_VERSION, sizeof(ShipOotRenderV1)));
    const auto* scenes = static_cast<const ShipOotScenesV2*>(
        Service(runtime, LINKSPAN_OOT_SCENES_SERVICE, LINKSPAN_OOT_SCENES_VERSION_2, sizeof(ShipOotScenesV2)));
    const auto* world = static_cast<const ShipOotWorldV1*>(
        Service(runtime, LINKSPAN_OOT_WORLD_SERVICE, LINKSPAN_OOT_WORLD_VERSION, sizeof(ShipOotWorldV1)));
    if (!actors || !render || !scenes || !world) {
        return SHIP_NATIVE_UNSUPPORTED;
    }

    auto* patch = new (std::nothrow) Patch;
    if (!patch) {
        return SHIP_NATIVE_FAILURE;
    }
    patch->engine = engine;
    patch->actors = actors;
    patch->render = render;
    patch->scenes = scenes;
    patch->world = world;

    const ShipOotActorTypeSpecV1 actorSpec{
        sizeof(ShipOotActorTypeSpecV1),
        ACTOR_NAME,
        ACTORCAT_PROP,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED,
        OBJECT_GAMEPLAY_KEEP,
        sizeof(PatchActor),
        PatchInit,
        PatchDestroy,
        PatchUpdate,
        PatchDraw,
        patch,
    };
    ShipNativeStatus result = patch->actors->register_actor_type(&actorSpec, &patch->actorId);
    if (result == SHIP_NATIVE_OK) {
        const ShipNativeHookSpec hook{ sizeof(ShipNativeHookSpec), LINKSPAN_OOT_HOOK_PLAY_UPDATE,
                                       LINKSPAN_OOT_HOOKS_VERSION, sizeof(ShipOotPlayHookV1),
                                       SHIP_NATIVE_HOOK_OBSERVE, SHIP_NATIVE_HOOK_AFTER, 0, OnFrame, patch };
        uint64_t handle = 0;
        result = runtime->register_hook(runtime->context, &hook, &handle);
    }
    if (result == SHIP_NATIVE_OK) {
        result = runtime->register_function(runtime->context, "status", Status, patch);
    }
    if (result == SHIP_NATIVE_OK) {
        result = runtime->register_function(runtime->context, "toggle", Toggle, patch);
    }
    if (result != SHIP_NATIVE_OK) {
        if (patch->actorId >= 0) {
            patch->actors->unregister_actor_type(patch->actorId);
        }
        delete patch;
        return result;
    }

    *instance = patch;
    return SHIP_NATIVE_OK;
}

void SHIP_NATIVE_CALL Shutdown(void* instance) {
    auto* patch = static_cast<Patch*>(instance);
    if (patch->actorId >= 0) {
        patch->actors->unregister_actor_type(patch->actorId);
    }
    delete patch;
}

} // namespace

extern "C" SHIP_NATIVE_EXPORT const ShipNativeDescriptor* SHIP_NATIVE_CALL ShipNative_Query(void) {
    static const ShipNativeDescriptor descriptor{ sizeof(ShipNativeDescriptor), SHIP_NATIVE_ABI_MAJOR, 2u, Init,
                                                  Shutdown };
    return &descriptor;
}
