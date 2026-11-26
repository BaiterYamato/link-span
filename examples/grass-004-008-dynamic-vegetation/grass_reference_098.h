// Referencia congelada da 0.9.8, copiada de originals/. Uso exclusivo dos testes.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "grass_bend_field.h"

// R051/R052: somente matemática CPU, sem SDK, estado global ou alocação.
namespace grasslight098 {
using grass::Vec3;
using Rgb = std::array<float, 3>;
inline float Saturate(float x) { return std::isfinite(x) ? std::clamp(x, 0.0f, 1.0f) : 0.0f; }
inline float Dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 Sub(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vec3 Cross(Vec3 a, Vec3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline Vec3 Unit(Vec3 v) {
    const float n = Dot(v, v);
    if (!std::isfinite(n) || n < 1.0e-12f) return {};
    const float inverse = 1.0f / std::sqrt(n);
    return {v.x*inverse, v.y*inverse, v.z*inverse};
}
// Normal não normalizada: somar nos cantos produz média ponderada pela área.
inline Vec3 TriangleNormal(Vec3 a, Vec3 b, Vec3 c) { return Cross(Sub(b, a), Sub(c, a)); }

struct Light { Vec3 sun{}; Rgb ambient{}, direct{}; };
struct Frame {
    Vec3 sun{}, view{}, half{}; // Todas apontam da lâmina para luz/olho.
    float transmission = 0.0f;
};
inline Frame Prepare(Vec3 sun, Vec3 eyeToGrass) {
    Frame f;
    f.sun = Unit(sun);
    f.view = Unit({-eyeToGrass.x, -eyeToGrass.y, -eyeToGrass.z});
    f.half = Unit({f.sun.x+f.view.x, f.sun.y+f.view.y, f.sun.z+f.view.z});
    const float behind = Saturate(-Dot(f.sun, f.view));
    const float squared = behind * behind;
    const float low = 1.0f - Saturate(f.sun.y / 0.65f);
    // Some suavemente sob o horizonte; nenhum horário ou RGB de pôr do sol fixo.
    const float daylight = Saturate(f.sun.y / 0.06f);
    // Envelope 0,14+0,46·low (Codex: 0,08+0,28): na prova em jogo às 17h a contraluz não aparecia.
    f.transmission = daylight * (0.14f + 0.46f*low) * squared * squared;
    return f;
}
struct Terms { float diffuse = 0.0f, transmission = 0.0f, sheen = 0.0f; };
inline Terms Evaluate(Vec3 normal, const Frame& f) {
    normal = Unit(normal);
    if (Dot(normal, f.view) < 0.0f) normal = {-normal.x, -normal.y, -normal.z};
    const float nl = std::clamp(Dot(normal, f.sun), -1.0f, 1.0f);
    const float wrap = Saturate((nl + 0.45f) / 1.45f);
    const float nh = Saturate(Dot(normal, f.half));
    const float nh2 = nh*nh, nh4 = nh2*nh2;
    // Lado de sombra mais brando (Codex: 0,60+0,40·wrap): o shaderpack ainda sombreia por cima.
    return {0.68f + 0.32f*wrap,
            f.transmission * (0.35f + 0.65f*Saturate(-nl)),
            0.06f * nh4*nh4 * Saturate(nl)};
}
// Quatro azimutes de uma distribuição de lâminas; a haste média acompanha o vento.
inline std::array<Vec3, 4> CoverageNormals(grass::Vec2 wind) {
    const Vec3 stem{wind.x*0.55f, 13.0f, wind.z*0.55f};
    constexpr float q = 0.70710678f;
    return {Cross({1,0,0}, stem), Cross({q,0,q}, stem),
            Cross({0,0,1}, stem), Cross({-q,0,q}, stem)};
}
inline Terms CoverageTerms(const Frame& f, grass::Vec2 wind) {
    Terms mean;
    for (const auto normal : CoverageNormals(wind)) {
        const auto term = Evaluate(normal, f);
        mean.diffuse += term.diffuse * 0.25f;
        mean.transmission += term.transmission * 0.25f;
        mean.sheen += term.sheen * 0.25f;
    }
    return mean;
}
inline Terms Blend(Terms a, Terms b, float t) {
    t = Saturate(t);
    return {std::lerp(a.diffuse,b.diffuse,t), std::lerp(a.transmission,b.transmission,t),
            std::lerp(a.sheen,b.sheen,t)};
}
inline float CoverageBlend(float distance) {
    const float t = Saturate((distance - 192.0f) / 192.0f);
    return t*t*(3.0f-2.0f*t);
}
inline Rgb Shade(Rgb base, const Light& light, Terms terms, float height, float density) {
    const float t = Saturate(height), t2 = t*t;
    const float root = 1.0f-t;
    // Dossel local de 7–12%; não simula mapa de sombras nem oclusão do terreno.
    const float ao = 1.0f - (0.07f + 0.05f*Saturate(density))*root*root;
    Rgb result{};
    for (std::size_t c = 0; c < result.size(); ++c) {
        const float albedo = Saturate(base[c]/255.0f)*255.0f;
        const float direct = Saturate(light.direct[c]);
        const float lit = albedo*(0.39f + 0.85f*Saturate(light.ambient[c]) +
                                  0.53f*direct*Saturate(terms.diffuse))*ao;
        // Transmissão mantém a saturação da paleta. O aro recebe a cor real do sol.
        // Peso t·(0,4+0,6t) em vez de t²: a luz atravessa a metade de cima da lâmina, não só a ponta.
        const float transmitted = (albedo*0.80f + 255.0f*0.20f)*direct*
                                  Saturate(terms.transmission)*t*(0.40f + 0.60f*t);
        const float sheen = 255.0f*direct*Saturate(terms.sheen)*t2*t2;
        result[c] = std::clamp(lit + transmitted + sheen, 0.0f, 255.0f);
    }
    return result;
}
inline std::uint8_t Byte(float x) { return static_cast<std::uint8_t>(Saturate(x/255.0f)*255.0f); }
} // namespace grasslight

namespace grassref098 {
using grassv::BladeVertex;
using grassv::Cross;
inline grass::Vec3 DeformBladeVertex(const BladeVertex& meta, grass::Vec2 total) {
    const auto& root = meta.blade.root;
    if (meta.t == 0.0f)
        return {root.x + meta.sideOffset.x, root.y + meta.sideOffset.y, root.z + meta.sideOffset.z};

    const auto tip = grass::ApplyToBlade(meta.blade, 1.0f, total);
    const grass::Vec3 center{std::lerp(root.x, tip.x, meta.t), std::lerp(root.y, tip.y, meta.t),
                             std::lerp(root.z, tip.z, meta.t)};
    grass::Vec3 u{meta.blade.tip.x - root.x, meta.blade.tip.y - root.y, meta.blade.tip.z - root.z};
    grass::Vec3 v{tip.x - root.x, tip.y - root.y, tip.z - root.z};
    const float length = std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z);
    auto side = meta.sideOffset;
    if (length > 0.00001f) {
        u = {u.x / length, u.y / length, u.z / length};
        v = {v.x / length, v.y / length, v.z / length};
        const float dot = std::clamp(u.x * v.x + u.y * v.y + u.z * v.z, -1.0f, 1.0f);
        if (dot > -0.99999f) {
            const auto q = Cross(u, v);
            const auto qs = Cross(q, side);
            const auto qqs = Cross(q, qs);
            side = {side.x + qs.x + qqs.x / (1.0f + dot),
                    side.y + qs.y + qqs.y / (1.0f + dot),
                    side.z + qs.z + qqs.z / (1.0f + dot)};
        } else {
            // Meia-volta em torno de um eixo ortogonal determinístico.
            auto axis = Cross(u, std::abs(u.x) < 0.9f ? grass::Vec3{1, 0, 0} : grass::Vec3{0, 1, 0});
            const float norm = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
            axis = {axis.x / norm, axis.y / norm, axis.z / norm};
            const float projection = axis.x * side.x + axis.y * side.y + axis.z * side.z;
            side = {2.0f * axis.x * projection - side.x, 2.0f * axis.y * projection - side.y,
                    2.0f * axis.z * projection - side.z};
        }
    }
    return {center.x + side.x, center.y + side.y, center.z + side.z};
}

}
