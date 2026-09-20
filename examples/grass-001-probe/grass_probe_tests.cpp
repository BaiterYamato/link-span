#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "grass_probe_core.h"

namespace {

int passed = 0;
int failed = 0;

void Check(bool condition, const char* label) {
    if (condition) {
        ++passed;
        return;
    }
    ++failed;
    std::fprintf(stderr, "FALHOU: %s\n", label);
}

} // namespace

int main() {
    const uint32_t origin = grass001::ChunkSeed(81, 0, 0);
    Check(origin == grass001::ChunkSeed(81, 0, 0), "seed repetível");
    Check(origin != grass001::ChunkSeed(81, 1, 0), "seed varia em X");
    Check(origin != grass001::ChunkSeed(81, 0, 1), "seed varia em Z");
    Check(origin != grass001::ChunkSeed(82, 0, 0), "seed varia por cena");
    Check(origin != grass001::ChunkSeed(81, 0, 0, 2), "seed varia por versão");
    Check(grass001::ChunkCoordinate(511.9f) == 0 && grass001::ChunkCoordinate(512.0f) == 1,
          "fronteira positiva de chunk");
    Check(grass001::ChunkCoordinate(-0.1f) == -1 && grass001::ChunkCoordinate(-512.0f) == -1,
          "fronteira negativa de chunk");
    Check(grass001::SurfaceIsEligible(0.70f, false), "inclinação limite aceita");
    Check(!grass001::SurfaceIsEligible(0.69f, false), "inclinação íngreme recusada");
    Check(!grass001::SurfaceIsEligible(1.0f, true), "superfície submersa recusada");
    Check(!grass001::SurfaceIsEligible(std::numeric_limits<float>::quiet_NaN(), false), "normal inválida recusada");

    std::printf("GRASS-001 probe tests: %d/%d\n", passed, passed + failed);
    return failed == 0 ? 0 : 1;
}
