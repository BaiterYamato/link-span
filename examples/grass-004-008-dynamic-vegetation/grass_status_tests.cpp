#include <memory>
#include <string>

#include "grass_phase_v_provider.cpp"

namespace {

PlayState currentPlay{};

void* SHIP_NATIVE_CALL GetPlayState() {
    return &currentPlay;
}

ShipNativeStatus SHIP_NATIVE_CALL CaptureStatus(void* writer, const char* bytes, uint32_t length) {
    static_cast<std::string*>(writer)->assign(bytes, length);
    return SHIP_NATIVE_OK;
}

bool ExpectStatus(Patch& patch, const char* expected) {
    std::string output;
    if (Status(&patch, "", 0, CaptureStatus, &output) == SHIP_NATIVE_OK &&
        output.find(expected) != std::string::npos) {
        return true;
    }
    std::fprintf(stderr, "Expected '%s' in: %s\n", expected, output.c_str());
    return false;
}

} // namespace

int main() {
    auto patch = std::make_unique<Patch>();
    ShipOotEngineV1 engine{};
    engine.get_play_state = GetPlayState;
    engine.get_player = []() -> void* { return nullptr; };
    patch->engine = &engine;
    patch->hyruleFieldScene = 81;
    patch->currentScene = 81;
    patch->active = true;

    // Keep both test tables readable at index 49 so the old callback fails cleanly.
    SurfaceType fieldTypes[64]{};
    fieldTypes[49].material = 2;
    CollisionHeader fieldCollision{};
    fieldCollision.surfaceTypeList = fieldTypes;
    currentPlay.sceneNum = 81;
    currentPlay.colCtx.colHeader = &fieldCollision;
    patch->floorTypes[49] = {56, fieldTypes[49]};
    if (!ExpectStatus(*patch, "types=49:56:2/")) return 1;

    SurfaceType woodsTypes[64]{};
    woodsTypes[49].material = 10;
    CollisionHeader woodsCollision{};
    woodsCollision.surfaceTypeList = woodsTypes;
    // A reload of the same scene can replace the resource before the next update.
    currentPlay.colCtx.colHeader = &woodsCollision;
    if (!ExpectStatus(*patch, "types=49:56:2/")) return 1;

    currentPlay.sceneNum = 91;
    // The Lua event can observe the new host scene before the next native update.
    if (!ExpectStatus(*patch, "types=none under=none")) return 1;

    patch->currentScene = 91;
    patch->active = false;
    if (!ExpectStatus(*patch, "types=none under=none")) return 1;

    std::puts("Grass status: field histogram stays valid and is skipped outside Hyrule Field.");
    return 0;
}
