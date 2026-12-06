#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "grass_wind.h"

// R049: estado limitado, sem SDK, heap ou tempo de parede.
namespace grasscut {
constexpr std::size_t Capacity = 4096;
constexpr std::size_t ClippingCapacity = 256;
constexpr float Stump = 0.22f;
constexpr std::uint64_t DelayTicks = 400;
constexpr std::uint64_t GrowTicks = 500;
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Key {
    std::int32_t x = 0, z = 0;
    std::uint32_t plant = 0; // Indice do candidato, nunca indice compactado do cache.
    bool operator==(const Key&) const = default;
};
inline float Smooth(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline float Height(std::uint64_t age) {
    if (age <= DelayTicks) return Stump;
    return Stump + (1.0f - Stump) * Smooth(static_cast<float>(age - DelayTicks) / float(GrowTicks));
}
inline Vec3 Shape(Vec3 root, Vec3 vertex, Vec3 tip, float scale, bool petal) {
    const float bloom = petal ? Smooth((scale - Stump) / (1.0f - Stump)) : 1.0f;
    return {root.x + scale * (tip.x - root.x + bloom * (vertex.x - tip.x)),
            root.y + scale * (tip.y - root.y + bloom * (vertex.y - tip.y)),
            root.z + scale * (tip.z - root.z + bloom * (vertex.z - tip.z))};
}
inline bool InSector(Vec3 root, Vec3 link, float dirX, float dirZ, float radius, float angle) {
    constexpr float tau = 6.28318530718f;
    const float dx = root.x - link.x, dz = root.z - link.z;
    const float d = std::hypot(dx, dz), direction = std::hypot(dirX, dirZ);
    if (!std::isfinite(d) || !std::isfinite(root.y) || !std::isfinite(link.y) ||
        !std::isfinite(direction) || !std::isfinite(radius) || !std::isfinite(angle) ||
        radius <= 0 || angle <= 0 || angle > tau || direction == 0 ||
        std::abs(root.y - link.y) > 40.0f || d >= radius) return false;
    return d == 0 || angle == tau || (dx * dirX + dz * dirZ) / (d * direction) >= std::cos(angle * 0.5f);
}

class Table {
    static constexpr std::size_t Buckets = 8192;
    struct Entry { Key key{}; std::uint64_t tick = 0, order = 0; int next = -1; bool live = false; };
    std::array<Entry, Capacity> entries{};
    std::array<int, Buckets> heads{};
    std::uint64_t serial = 0;
    std::size_t count = 0;
    static std::size_t Bucket(std::int32_t x, std::int32_t z) {
        return (std::uint32_t(x) * 0x9e3779b9u ^ std::uint32_t(z) * 0x85ebca6bu) & (Buckets - 1);
    }
    int Find(Key key) const {
        for (int i = heads[Bucket(key.x, key.z)]; i >= 0; i = entries[std::size_t(i)].next)
            if (entries[std::size_t(i)].key == key) return i;
        return -1;
    }
    void Remove(std::size_t slot) {
        auto& entry = entries[slot];
        int* cursor = &heads[Bucket(entry.key.x, entry.key.z)];
        while (*cursor != int(slot)) cursor = &entries[std::size_t(*cursor)].next;
        *cursor = entry.next;
        entry.live = false;
        --count;
    }
public:
    Table() { heads.fill(-1); }
    void Reset() { for (auto& e : entries) e.live = false; heads.fill(-1); count = 0; serial = 0; }
    std::size_t Count() const { return count; }
    bool HasChunk(std::int32_t x, std::int32_t z) const {
        for (int i = heads[Bucket(x, z)]; i >= 0; i = entries[std::size_t(i)].next)
            if (entries[std::size_t(i)].key.x == x && entries[std::size_t(i)].key.z == z) return true;
        return false;
    }
    float Scale(Key key, std::uint64_t now) const {
        const int i = Find(key);
        return i < 0 ? 1.0f : Height(now - entries[std::size_t(i)].tick);
    }
    bool Cut(Key key, std::uint64_t now) {
        int index = Find(key);
        if (index >= 0) {
            auto& e = entries[std::size_t(index)];
            const bool regrown = Height(now - e.tick) > Stump;
            e.tick = now; e.order = ++serial;
            return regrown; // Nao soltar aparas repetidas de um toco.
        }
        std::size_t slot = 0;
        for (std::size_t i = 0; i < Capacity; ++i) {
            if (!entries[i].live) { slot = i; break; }
            if (entries[i].order < entries[slot].order) slot = i;
        }
        if (entries[slot].live) Remove(slot);
        const auto b = Bucket(key.x, key.z);
        entries[slot] = {key, now, ++serial, heads[b], true};
        heads[b] = int(slot); ++count;
        return true;
    }
    void Expire(std::uint64_t now) {
        if (!count) return;
        for (std::size_t i = 0; i < Capacity; ++i)
            if (entries[i].live && now - entries[i].tick >= DelayTicks + GrowTicks) Remove(i);
    }
};

struct Clipping {
    Vec3 position{}, velocity{};
    std::array<std::uint8_t, 4> color{};
    float floor = 0, angle = 0, spin = 0, size = 0, age = 0, life = 0, groundedAge = 0;
    bool live = false, grounded = false;
    float Fade() const { return std::min(std::clamp((life - age) / 0.3f, 0.0f, 1.0f),
                                                   grounded ? std::max(0.0f, 1.0f - groundedAge / 0.3f) : 1.0f); }
};
class Clippings {
    std::array<Clipping, ClippingCapacity> pieces{};
    static std::uint32_t Random(std::uint32_t& state) { state = state * 1664525u + 1013904223u; return state; }
    static float Unit(std::uint32_t& state) { return float(Random(state) >> 8u) / 16777216.0f; }
public:
    void Reset() { for (auto& p : pieces) p.live = false; }
    const auto& Pieces() const { return pieces; }
    std::size_t Count() const { std::size_t n = 0; for (const auto& p : pieces) n += p.live ? 1u : 0u; return n; }
    void Spawn(Vec3 root, Vec3 link, float height, std::array<std::uint8_t, 4> color, std::uint32_t seed) {
        unsigned remaining = 2u + Random(seed) % 3u;
        float dx = root.x - link.x, dz = root.z - link.z;
        const float d = std::hypot(dx, dz);
        if (d > 0.001f) { dx /= d; dz /= d; } else { dx = 1; dz = 0; }
        for (auto& p : pieces) {
            if (p.live) continue;
            const float speed = 22.0f + 25.0f * Unit(seed);
            p = {};
            p.position = {root.x, root.y + height, root.z};
            p.velocity = {dx * speed + 12.0f * (Unit(seed) - 0.5f), 25.0f + 20.0f * Unit(seed),
                          dz * speed + 12.0f * (Unit(seed) - 0.5f)};
            p.floor = root.y; p.color = color; p.angle = 6.2831853f * Unit(seed);
            p.spin = 8.0f * (Unit(seed) - 0.5f); p.size = 2.4f + 1.6f * Unit(seed); // 1,6x: legível na câmera do jogo
            p.life = 1.2f + 0.8f * Unit(seed); p.live = true;
            if (--remaining == 0) break; // Teto cheio: descarta somente fragmentos excedentes.
        }
    }
    void Step(const std::array<float, 3>& wind, float windSeconds) {
        constexpr float dt = grasswind::TickSeconds;
        for (auto& p : pieces) {
            if (!p.live) continue;
            p.age += dt;
            if (p.grounded) p.groundedAge += dt;
            else {
                const float gust = grasswind::Gust(p.position.x, p.position.z, windSeconds, wind);
                p.velocity.x += (wind[0] * gust * 0.35f - p.velocity.x * 1.2f) * dt;
                p.velocity.z += (wind[2] * gust * 0.35f - p.velocity.z * 1.2f) * dt;
                p.velocity.y -= 100.0f * dt;
                p.position.x += p.velocity.x * dt; p.position.y += p.velocity.y * dt;
                p.position.z += p.velocity.z * dt; p.angle += p.spin * dt;
                if (p.position.y <= p.floor) { p.position.y = p.floor; p.velocity = {}; p.grounded = true; }
            }
            if (p.age >= p.life || p.Fade() <= 0) p.live = false;
        }
    }
};

struct State {
    Table table{};
    Clippings clippings{};
    grasswind::Clock clock{};
    std::uint64_t ticks = 0, events = 0;
    void Reset() { table.Reset(); clippings.Reset(); clock = {}; ticks = 0; events = 0; }
    void Step(std::uintptr_t session, int scene, std::uint32_t tick, bool paused, bool enabled,
              const std::array<float, 3>& wind, float windSeconds) {
        const bool reset = !session || !enabled || !clock.initialized || session != clock.session ||
            scene != clock.scene || std::uint32_t(tick - clock.tick) > 0x7fffffffu;
        if (reset) Reset();
        const bool advance = clock.initialized && tick != clock.tick && !paused;
        clock.Step(session, scene, tick, paused, enabled);
        if (advance) { ++ticks; table.Expire(ticks); clippings.Step(wind, windSeconds); }
    }
};
} // namespace grasscut
