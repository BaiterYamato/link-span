#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

// R029/R050: relógio apenas para observação; nunca alimenta a simulação.
namespace grassprofile {
enum Phase : std::size_t { Total, Tick, Cache, Deform, Light, Mesh, Cover, PhaseCount };
struct Sample {
    std::array<double, PhaseCount> us{};
    double maximum = 0;
    std::uint64_t frames = 0;
    std::uint32_t vertices = 0, blades = 0; // Último quadro da janela, envios bem-sucedidos.
};
class Window {
    Sample sum{};
    std::array<double, PhaseCount> current{};
    std::uint32_t frame = 0, vertices = 0, blades = 0;
    bool open = false;
    void Finish() {
        if (!open) return;
        for (std::size_t i = 0; i < PhaseCount; ++i) sum.us[i] += current[i];
        sum.maximum = std::max(sum.maximum, current[Total]);
        ++sum.frames;
        sum.vertices = vertices; sum.blades = blades;
        open = false;
    }
public:
    void Begin(std::uint32_t id) {
        if (open && frame == id) return;
        Finish();
        frame = id; current = {}; vertices = 0; blades = 0; open = true;
    }
    void Add(Phase phase, double microseconds) { if (open) current[phase] += microseconds; }
    void Drawn(std::uint32_t vertexCount, std::uint32_t bladeCount = 0) {
        vertices += vertexCount; blades += bladeCount;
    }
    Sample Read() {
        Finish();
        auto result = sum;
        if (result.frames)
            for (auto& time : result.us) time /= static_cast<double>(result.frames);
        sum = {};
        return result;
    }
};
template<class Clock = std::chrono::steady_clock> class Timer {
    Window& window;
    Phase phase;
    typename Clock::time_point start = Clock::now();
public:
    Timer(Window& target, Phase section) : window(target), phase(section) {}
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;
    // Um relógio por fronteira, mesmo com fases intercaladas por chunk.
    void Next(Phase section) {
        const auto now = Clock::now();
        window.Add(phase, std::chrono::duration<double, std::micro>(now - start).count());
        start = now; phase = section;
    }
    ~Timer() {
        window.Add(phase, std::chrono::duration<double, std::micro>(Clock::now() - start).count());
    }
};
} // namespace grassprofile
