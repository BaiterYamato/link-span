#include <cmath>
#include <cstdio>
#include <limits>

#include "grass_terrain_generation_core.h"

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

bool Same(const grass003::Candidate& left, const grass003::Candidate& right) {
    return left.worldX == right.worldX && left.worldZ == right.worldZ && left.scale == right.scale &&
           left.yaw == right.yaw && left.chunkX == right.chunkX && left.chunkZ == right.chunkZ &&
           left.colorVariation == right.colorVariation && left.windPhase == right.windPhase &&
           left.maskRoll == right.maskRoll;
}

} // namespace

int main() {
    Check(grass003::CANDIDATE_COUNT == 27, "vizinhanca 3x3 gera 27 candidatos");
    Check(grass003::MAX_RENDERED == 25, "teto visual nao supera GRASS-002");
    Check(grass003::SCENE_BG_ID == 0x7FFF, "superficie estatica segue o BGCHECK_SCENE vivo");
    Check(grass003::ChunkCoordinate(95.99f) == 0 && grass003::ChunkCoordinate(96.0f) == 1,
          "coordenada positiva respeita a borda do chunk");
    Check(grass003::ChunkCoordinate(-0.01f) == -1 && grass003::ChunkCoordinate(-96.0f) == -1,
          "coordenada negativa usa floor");

    const uint32_t seed = grass003::SeedForChunk(grass003::SEED_SCHEMA_VERSION, 81, -3, 7);
    Check(seed == grass003::SeedForChunk(grass003::SEED_SCHEMA_VERSION, 81, -3, 7),
          "seed e estavel para a mesma chave");
    Check(seed != grass003::SeedForChunk(grass003::SEED_SCHEMA_VERSION, 81, -2, 7),
          "chunk diferente muda a seed");
    Check(seed != grass003::SeedForChunk(grass003::SEED_SCHEMA_VERSION + 1u, 81, -3, 7),
          "versao do schema participa da seed");

    const auto candidate = grass003::MakeCandidate(81, -3, 7, 1);
    const auto repeated = grass003::MakeCandidate(81, -3, 7, 1);
    Check(Same(candidate, repeated), "candidato e deterministicamente reproduzivel");
    Check(candidate.worldX >= grass003::ChunkOrigin(-3) + 10.0f &&
              candidate.worldX < grass003::ChunkOrigin(-2) - 10.0f &&
              candidate.worldZ >= grass003::ChunkOrigin(7) + 10.0f &&
              candidate.worldZ < grass003::ChunkOrigin(8) - 10.0f,
          "candidato permanece dentro das margens do chunk");
    Check(candidate.scale >= 0.85f && candidate.scale < 1.15f && candidate.colorVariation < 3u,
          "variacoes compactas permanecem nos intervalos");

    Check(grass003::ClassifyMask(0.0f, 80.0f, 0.0f, 0.0f, 0u) == grass003::MaskDecision::Path,
          "corredor central e sempre proibido");
    Check(grass003::ClassifyMask(60.0f, 0.0f, 0.0f, 0.0f, 255u) == grass003::MaskDecision::Allowed,
          "zona interna fora do corredor permanece densa");
    Check(grass003::ClassifyMask(130.0f, 130.0f, 0.0f, 0.0f, 255u) ==
              grass003::MaskDecision::SparseDensity,
          "borda externa aplica densidade esparsa");
    Check(grass003::ClassifyMask(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 0.0f, 0u) ==
              grass003::MaskDecision::InvalidCoordinate,
          "coordenada invalida e recusada pela mascara");

    Check(grass003::ClassifySurface(true, 0.70f, false, grass003::SCENE_BG_ID) ==
              grass003::SurfaceDecision::Eligible,
          "chao estatico no limite de inclinacao e aceito");
    Check(grass003::ClassifySurface(false, 1.0f, false, grass003::SCENE_BG_ID) ==
              grass003::SurfaceDecision::MissingFloor,
          "ausencia de chao e recusada");
    Check(grass003::ClassifySurface(true, 1.0f, false, 2) == grass003::SurfaceDecision::DynamicSurface,
          "superficie dinamica e recusada");
    Check(grass003::ClassifySurface(true, 1.0f, true, grass003::SCENE_BG_ID) ==
              grass003::SurfaceDecision::Submerged,
          "agua e recusada");
    Check(grass003::ClassifySurface(true, 0.69f, false, grass003::SCENE_BG_ID) ==
              grass003::SurfaceDecision::TooSteep,
          "inclinacao ingreme e recusada");
    Check(grass003::ClassifySurface(true, std::numeric_limits<float>::quiet_NaN(), false,
                                    grass003::SCENE_BG_ID) == grass003::SurfaceDecision::InvalidNormal,
          "normal invalida e recusada");

    std::printf("GRASS-003 terrain generation tests: %d/%d\n", passed, passed + failed);
    return failed == 0 ? 0 : 1;
}
