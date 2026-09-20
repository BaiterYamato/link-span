// GRASS-002: mancha visual mínima e removível para Hyrule Field.
// Um único ator agrega 25 clumps vanilla, cada um apoiado no chão uma vez no init.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "grass_static_patch_core.h"
#include "oot_actors.h"
#include "oot_engine.h"
#include "oot_hooks.h"
#include "oot_layout_id.h"
#include "oot_render.h"
#include "oot_scenes.h"
#include "oot_world.h"
#include "z64.h"

namespace {

constexpr const char* ACTOR_NAME = "linkspan.hyrule_field_dynamic_vegetation.patch";
constexpr const char* MODEL = "objects/gameplay_keep/gGrassBladesDL";
constexpr float RAYCAST_HEIGHT = 800.0f;
constexpr float SPAWN_DISTANCE = 150.0f;
constexpr double PI = 3.14159265358979323846;

struct Blade {
    float x;
    float y;
    float z;
    float scale;
    int16_t yaw;
    uint8_t valid;
};

struct PatchActor {
    Actor actor;
    Blade blades[grass002::CANDIDATE_COUNT];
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
    uint32_t lastPlayFrames = 0;
    uint32_t spawnAttempts = 0;
    uint32_t spawnFailures = 0;
    uint32_t sampled = 0;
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

void SHIP_NATIVE_CALL PatchInit(void* user, void* actor, void*) {
    auto& patch = *static_cast<Patch*>(user);
    auto* instance = static_cast<PatchActor*>(actor);
    instance->actor.scale = { 1.0f, 1.0f, 1.0f };
    instance->actor.uncullZoneForward = 1200.0f;
    instance->actor.uncullZoneScale = 1200.0f;
    instance->actor.uncullZoneDownward = 1200.0f;
    instance->eligible = 0;

    ShipOotWorldHitV1 center{ sizeof(ShipOotWorldHitV1) };
    if (patch.world->raycast_floor(instance->actor.world.pos.x,
                                   instance->actor.world.pos.y + RAYCAST_HEIGHT,
                                   instance->actor.world.pos.z, &center) == SHIP_NATIVE_OK && center.hit) {
        instance->actor.world.pos.y = center.pos[1];
        instance->actor.home.pos.y = center.pos[1];
    }

    patch.sampled = grass002::CANDIDATE_COUNT;
    patch.eligible = 0;
    for (int index = 0; index < grass002::CANDIDATE_COUNT; ++index) {
        const auto candidate = grass002::MakeCandidate(index);
        auto& blade = instance->blades[index];
        blade = { candidate.x, 0.0f, candidate.z, candidate.scale, candidate.yaw, 0u };
        const float worldX = instance->actor.world.pos.x + candidate.x;
        const float worldZ = instance->actor.world.pos.z + candidate.z;
        ShipOotWorldHitV1 floor{ sizeof(ShipOotWorldHitV1) };
        if (patch.world->raycast_floor(worldX, instance->actor.world.pos.y + RAYCAST_HEIGHT,
                                      worldZ, &floor) != SHIP_NATIVE_OK || !floor.hit) {
            continue;
        }
        float waterY = 0.0f;
        const bool submerged = patch.world->water_surface(worldX, worldZ, &waterY) == SHIP_NATIVE_OK &&
                               waterY > floor.pos[1] + 1.0f;
        if (!grass002::SurfaceIsEligible(floor.normal[1], submerged)) {
            continue;
        }
        blade.y = floor.pos[1] - instance->actor.world.pos.y;
        blade.valid = 1u;
        ++instance->eligible;
    }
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
    const double angle = player->actor.shape.rot.y * (PI / 32768.0);
    const float x = pos.x + static_cast<float>(std::sin(angle) * SPAWN_DISTANCE);
    const float z = pos.z + static_cast<float>(std::cos(angle) * SPAWN_DISTANCE);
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
    char text[448];
    const int count = std::snprintf(
        text, sizeof(text),
        "mode=static_patch enabled=%u scene=%d hyrule_field=%d active=%u spawned=%u sampled=%u eligible=%u "
        "spawn_attempts=%u spawn_fail=%u draw_frames=%u draw_calls=%u render_fail=%u model=%s layout=%s",
        patch.enabled ? 1u : 0u, patch.currentScene, patch.hyruleFieldScene, patch.active ? 1u : 0u,
        patch.spawned ? 1u : 0u, patch.sampled, patch.eligible, patch.spawnAttempts, patch.spawnFailures,
        patch.drawFrames, patch.drawCalls, patch.renderFailures, MODEL, LINKSPAN_OOT_LAYOUT_ID);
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
