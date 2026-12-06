#include <cmath>
#include <cstdio>
#include <limits>

#include "grass_static_patch_core.h"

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

bool Same(const grass002::Candidate& left, const grass002::Candidate& right) {
    return left.x == right.x && left.z == right.z && left.scale == right.scale && left.yaw == right.yaw;
}

} // namespace

int main() {
    Check(grass002::CANDIDATE_COUNT == 25, "mancha minima tem 25 candidatos");
    const auto first = grass002::MakeCandidate(0);
    const auto firstAgain = grass002::MakeCandidate(0);
    const auto center = grass002::MakeCandidate(12);
    const auto last = grass002::MakeCandidate(24);
    Check(Same(first, firstAgain), "layout e deterministico");
    Check(!Same(first, last), "candidatos variam");
    Check(first.x < -70.0f && first.z < -70.0f, "primeiro candidato fica no quadrante esperado");
    Check(last.x > 70.0f && last.z > 70.0f, "ultimo candidato fica no quadrante esperado");
    Check(std::abs(center.x) <= 8.0f && std::abs(center.z) <= 8.0f, "centro preserva jitter limitado");
    Check(first.scale >= 0.85f && first.scale <= 1.15f, "escala fica no intervalo");
    Check(grass002::SurfaceIsEligible(0.70f, false), "inclinacao limite aceita");
    Check(!grass002::SurfaceIsEligible(0.69f, false), "inclinacao ingreme recusada");
    Check(!grass002::SurfaceIsEligible(1.0f, true), "superficie submersa recusada");
    Check(!grass002::SurfaceIsEligible(std::numeric_limits<float>::quiet_NaN(), false),
          "normal invalida recusada");

    std::printf("GRASS-002 static patch tests: %d/%d\n", passed, passed + failed);
    return failed == 0 ? 0 : 1;
}
