#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "grass_wind.h"

// R054: pool independente das aparas, sem SDK, heap ou tempo de parede.
namespace grassdrift {
constexpr std::size_t Capacity = 192;
constexpr unsigned PerTick = 3;
constexpr float Radius = 600.0f;
constexpr float GustThreshold = 1.12f;
struct Vec3 {
    float x = 0, y = 0, z = 0;
    bool operator==(const Vec3&) const = default;
};
inline bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline std::uint32_t Hash(std::uint32_t x) {
    x ^= x >> 16u; x *= 0x7feb352du; x ^= x >> 15u; x *= 0x846ca68bu; return x ^ (x >> 16u);
}
inline std::uint32_t Seed(std::int32_t x, std::int32_t z, std::uint32_t plant, std::uint64_t tick) {
    return Hash(Hash(static_cast<std::uint32_t>(x)) ^ Hash(static_cast<std::uint32_t>(z) + 0x9e3779b9u) ^
                Hash(plant + 0x85ebca6bu) ^ Hash(static_cast<std::uint32_t>(tick)) ^
                Hash(static_cast<std::uint32_t>(tick >> 32u)));
}
struct Particle {
    Vec3 position{}, velocity{};
    std::array<std::uint8_t, 4> color{}; // Albedo: luz atual aplicada no desenho, inclusive durante pausa.
    float floor = 0, angle = 0, spin = 0, size = 0, age = 0, life = 0;
    bool live = false;
    float Fade() const { return std::min(std::clamp(age / 0.15f, 0.0f, 1.0f),
                                        std::clamp((life - age) / 0.8f, 0.0f, 1.0f)); }
    bool operator==(const Particle&) const = default;
};
class State {
    std::array<Particle, Capacity> pieces{};
    grasswind::Clock clock{};
    bool emit = false, consumed = true;
    unsigned emitted = 0;
public:
    std::uint64_t ticks = 0, spawned = 0;
    void Reset() { pieces = {}; clock = {}; emit = false; consumed = true; emitted = 0; ticks = 0; spawned = 0; }
    const auto& Pieces() const { return pieces; }
    std::size_t Count() const { std::size_t count = 0; for (const auto& p : pieces) count += p.live ? 1u : 0u; return count; }
    void Step(std::uintptr_t session, int scene, std::uint32_t tick, bool paused, bool enabled,
              const std::array<float, 3>& wind, float seconds) {
        const bool reset = !session || !enabled || !clock.initialized || session != clock.session ||
            scene != clock.scene || std::uint32_t(tick - clock.tick) > 0x7fffffffu;
        if (reset) Reset();
        const bool advance = clock.initialized && tick != clock.tick && !paused;
        clock.Step(session, scene, tick, paused, enabled);
        if (paused || !session || !enabled) { emit = false; consumed = true; }
        if (!advance) return;
        ++ticks; emitted = 0; consumed = false;
        emit = std::isfinite(wind[0]) && std::isfinite(wind[2]) && std::isfinite(seconds) &&
               std::hypot(wind[0], wind[2]) > 0.1f;
        constexpr float dt = grasswind::TickSeconds;
        for (auto& p : pieces) {
            if (!p.live) continue;
            p.age += dt;
            if (p.age >= p.life) { p.live = false; continue; }
            const float gust = grasswind::Gust(p.position.x, p.position.z, seconds, wind);
            const float wx = std::clamp(grasswind::Finite(wind[0]), -60.0f, 60.0f);
            const float wz = std::clamp(grasswind::Finite(wind[2]), -60.0f, 60.0f);
            const float phase = p.angle + p.age * 3.1f;
            // Arrasto alto, velocidade terminal vertical -3 u/s, flutter lateral.
            p.velocity.x += (wx * grasswind::Finite(gust) * 0.9f + 3.0f * std::sin(phase) - p.velocity.x) * 3.0f * dt;
            p.velocity.z += (wz * grasswind::Finite(gust) * 0.9f + 3.0f * std::cos(phase) - p.velocity.z) * 3.0f * dt;
            p.velocity.y += (-3.0f - p.velocity.y) * 1.3f * dt;
            p.position.x += p.velocity.x * dt; p.position.y += p.velocity.y * dt; p.position.z += p.velocity.z * dt;
            p.angle += p.spin * dt;
            if (!Finite(p.position) || p.position.y < p.floor) p.live = false;
        }
    }
    // Uma única passagem de candidatos visíveis por tick, mesmo com múltiplos renders.
    bool BeginEmission() {
        if (!emit || consumed) return false;
        consumed = true;
        return true;
    }
    bool TrySpawn(Vec3 root, float height, Vec3 eye, bool petal, std::array<std::uint8_t, 4> color,
                  std::uint32_t seed, const std::array<float, 3>& wind, float seconds) {
        if (!emit || emitted >= PerTick || !Finite(root) || !Finite(eye) || !std::isfinite(height) || height <= 0 ||
            !std::isfinite(wind[0]) || !std::isfinite(wind[2]) || !std::isfinite(seconds) ||
            std::hypot(wind[0], wind[2]) <= 0.1f ||
            std::hypot(root.x - eye.x, root.y - eye.y, root.z - eye.z) > Radius ||
            grasswind::Gust(root.x, root.z, seconds, wind) <= GustThreshold || (seed & 1023u) >= 3u) return false;
        for (auto& p : pieces) {
            if (p.live) continue;
            const auto unit = [&seed]() { seed = Hash(seed + 0x9e3779b9u); return static_cast<float>(seed >> 8u) / 16777216.0f; };
            p = {};
            p.position = {root.x, root.y + height, root.z}; p.floor = root.y;
            p.velocity = {wind[0] * 0.25f, 9.0f + 6.0f * unit(), wind[2] * 0.25f};
            p.color = color; p.angle = 6.2831853f * unit(); p.spin = 1.5f + unit() * 2.0f;
            p.size = petal ? 2.4f + unit() : 1.2f + unit() * 0.4f;
            p.life = 3.0f + unit() * 2.5f; p.live = true;
            ++spawned; ++emitted; return true;
        }
        return false;
    }
};
} // namespace grassdrift
