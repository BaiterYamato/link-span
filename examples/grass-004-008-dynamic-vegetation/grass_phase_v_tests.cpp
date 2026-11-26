#include <bit>
#include <cmath>
#include <cstdio>
#include <limits>
#include <cstdint>
#include <vector>

#include "grass_phase_v_core.h"
#include "grass_roads.h"
#include "grass_road_vectors.h"
#include "grass_mesh_batches.h"
#include "grass_cut.h"
#include "grass_light.h"
#include "grass_drift.h"
#include "grass_profile.h"
#include "grass_reference_098.h"
#ifdef GRASS_WIND_HOST_PARITY
#include "wind_field.h"
#endif

namespace {
int passed = 0;
int failed = 0;
void Check(bool condition, const char* label) {
    if (condition) ++passed;
    else {
        ++failed;
        std::fprintf(stderr, "FALHOU: %s\n", label);
    }
}
bool Same(const grassv::Candidate& a, const grassv::Candidate& b) {
    return a.worldX == b.worldX && a.worldZ == b.worldZ && a.scale == b.scale && a.yaw == b.yaw &&
           a.chunkX == b.chunkX && a.chunkZ == b.chunkZ && a.colorVariation == b.colorVariation &&
           a.windPhase == b.windPhase && a.maskRoll == b.maskRoll && a.flowerRoll == b.flowerRoll;
}
float Distance(grass::Vec3 a, grass::Vec3 b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}
bool Near(grass::Vec3 a, grass::Vec3 b) { return Distance(a, b) < 0.0002f; }

bool SameBits(float a, float b) {
    return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}
bool SameBits(const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return SameBits(a[0], b[0]) && SameBits(a[1], b[1]) && SameBits(a[2], b[2]);
}

struct FakeClock {
    using duration = std::chrono::microseconds;
    using time_point = std::chrono::time_point<FakeClock, duration>;
    static inline time_point time{};
    static time_point now() { return time; }
    static void Advance(int us) { time += duration(us); }
};

void TestProfile() {
    using namespace grassprofile;
    Window window;
    Check(window.Read().frames == 0, "R029 janela vazia sem divisao por zero");
    window.Begin(10);
    {
        Timer<FakeClock> total(window, Total);
        Timer<FakeClock> phase(window, Tick);
        FakeClock::Advance(10);
        phase.Next(Deform);
        FakeClock::Advance(20);
    }
    window.Begin(10); // Outro callback do mesmo quadro soma, sem novo denominador.
    {
        Timer<FakeClock> total(window, Total);
        Timer<FakeClock> light(window, Light);
        FakeClock::Advance(10);
    }
    window.Drawn(30, 4);
    window.Begin(11);
    { Timer<FakeClock> total(window, Total); FakeClock::Advance(20); }
    window.Drawn(90, 9);
    const auto sample = window.Read();
    Check(sample.frames == 2 && sample.us[Total] == 30 && sample.maximum == 40,
          "R029 media e maximo somam callbacks reais por quadro");
    Check(sample.us[Tick] == 5 && sample.us[Deform] == 10 && sample.us[Light] == 5,
          "R029 fases usam o mesmo denominador incluindo zeros");
    Check(sample.vertices == 90 && sample.blades == 9, "R029 contagens do ultimo quadro enviado");
    Check(window.Read().frames == 0 && window.Read().maximum == 0, "R029 leitura zera janela");
    window.Begin(11);
    { Timer<FakeClock> total(window, Total); FakeClock::Advance(7); }
    Check(window.Read().us[Total] == 7, "R029 retoma no mesmo id depois da leitura sem custo antigo");
    window.Begin(0xffffffffu); window.Add(Total, 13);
    window.Begin(0); window.Add(Total, 3);
    const auto wrap = window.Read();
    Check(wrap.frames == 2 && wrap.us[Total] == 8 && wrap.maximum == 13, "R029 wrap nao perde amostra");
}

void TestDrift() {
    using namespace grassdrift;
    const std::array<float, 3> wind{40, 0, 0};
    const Vec3 root{175, 0, 0}, eye{175, 30, -10};
    const std::array<std::uint8_t, 4> color{220, 174, 184, 255};
    const auto step = [&](State& state, std::uint32_t tick, bool paused = false, int scene = 1,
                          std::uintptr_t session = 123, bool enabled = true) {
        state.Step(session, scene, tick, paused, enabled, wind, 0);
    };
    const auto spawn = [&](State& state, std::uint32_t seed = 0) {
        return state.TrySpawn(root, 100, eye, true, color, seed, wind, 0);
    };
    State a, b;
    step(a, 0); step(b, 0);
    Check(!a.BeginEmission() && !spawn(a), "R054 entrada nao emite antes do primeiro tick");
    step(a, 1); step(b, 1);
    Check(a.BeginEmission() && !a.BeginEmission(), "R054 unica passagem visivel por tick");
    Check(spawn(a) && spawn(b), "R054 rajada forte emite petala");
    Check(a.Pieces() == b.Pieces(), "R054 mesma entrada produz estado identico");
    Check(a.Pieces()[0].color == color && a.Pieces()[0].size >= 2.4f,
          "R054 petala preserva albedo e tamanho legivel");
    Check(spawn(a, 1) && spawn(a, 2) && !spawn(a), "R054 limite global de tres por tick");
    const auto frozen = a.Pieces(); const auto ticks = a.ticks; const auto spawned = a.spawned;
    step(a, 2, true); step(a, 3, true);
    Check(a.Pieces() == frozen && a.ticks == ticks && a.spawned == spawned && !spawn(a),
          "R054 pausa congela movimento vida emissao e contadores");
    step(a, 3);
    Check(a.Pieces() == frozen && !a.BeginEmission(), "R054 retomar no mesmo tick nao recupera tempo");
    step(a, 100);
    Check(a.ticks == ticks + 1 && a.Pieces()[0].age == grasswind::TickSeconds,
          "R054 salto de contador avanca somente um tick");
    const auto once = a.Pieces(); step(a, 100);
    Check(a.Pieces() == once, "R054 callback repetido nao avanca");
    step(a, 101, false, 2);
    Check(a.Count() == 0 && a.spawned == 0 && a.ticks == 0, "R054 troca de cena zera pool e contadores");
    step(b, 2, false, 1, 124);
    Check(b.Count() == 0 && b.spawned == 0, "R054 troca de sessao zera");
    step(b, 3); spawn(b); step(b, 2);
    Check(b.Count() == 0 && b.ticks == 0, "R054 retrocesso de tick zera");
    step(b, 3); spawn(b); step(b, 4, false, 1, 123, false);
    Check(b.Count() == 0 && !spawn(b), "R054 off limpa e impede emissao");
    step(b, 5); step(b, 6); spawn(b); step(b, 7, false, 1, 0);
    Check(b.Count() == 0 && !spawn(b), "R054 sem sessao nao emite");

    State calm;
    calm.Step(1, 1, 0, false, true, {}, 0);
    calm.Step(1, 1, 1, false, true, {}, 0);
    Check(!calm.BeginEmission() && !spawn(calm), "R054 zero vento nao emite mesmo com gust neutro");
    step(calm, 2);
    step(calm, 3); // A sessão mudou de 1 para 123; emissão só no tick seguinte ao reset.
    Check(!calm.TrySpawn(root, 100, eye, false, color, 0, {}, 0), "R054 TrySpawn valida vento atual");
    Check(!calm.TrySpawn(root, 100, eye, false, color, 0, {0.01f, 0, 0}, 0), "R054 vento quase zero nao emite");
    Check(!calm.TrySpawn({-175, 0, 0}, 100, eye, false, color, 0, wind, 0), "R054 vale da rajada nao emite");
    Check(!calm.TrySpawn(root, 100, {2000, 0, 0}, false, color, 0, wind, 0), "R054 fora do raio da camera nao emite");
    Check(!spawn(calm, 1023), "R054 probabilidade baixa rejeita hash fora do limiar");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    Check(!calm.TrySpawn({nan, 0, 0}, 100, eye, false, color, 0, wind, 0) &&
          !calm.TrySpawn(root, nan, eye, false, color, 0, wind, 0), "R054 entradas nao finitas rejeitadas");
    Check(calm.TrySpawn(root, 100, eye, false, color, 0, wind, 0), "R054 semente emite");
    Check(calm.Pieces()[0].size >= 1.2f && calm.Pieces()[0].size <= 1.6f && calm.Pieces()[0].Fade() == 0,
          "R054 semente pequena e fade de entrada");

    State replayA, replayB;
    for (std::uint32_t tick = 0; tick < 350; ++tick) {
        step(replayA, tick); step(replayB, tick);
        for (std::uint32_t plant = 0; plant < 500; ++plant) {
            const auto seed = Seed(-3, 5, plant, replayA.ticks);
            spawn(replayA, seed); spawn(replayB, seed);
        }
        Check(replayA.Pieces() == replayB.Pieces() && replayA.spawned == replayB.spawned,
              "R054 replay de hashes por planta e tick deterministico");
        Check(replayA.Count() <= Capacity, "R054 teto proprio respeitado");
        bool finite = true;
        for (const auto& p : replayA.Pieces())
            if (p.live) finite = finite && Finite(p.position) && Finite(p.velocity) &&
                                       p.Fade() >= 0 && p.Fade() <= 1 && p.life <= 5.5f;
        Check(finite, "R054 trajetorias finitas vida limitada fade valido");
    }
    Check(replayA.spawned > 0, "R054 replay nao e vazio");
    for (std::uint32_t tick = 350; tick < 470; ++tick) step(replayA, tick);
    Check(replayA.Count() == 0, "R054 toda particula termina sem reposicao em ate 110 ticks");

    // Escolhe um hash de emissão com vida longa para encher o pool sem expiração precoce.
    std::uint32_t longSeed = 0;
    for (std::uint32_t high = 0; high < 256; ++high) {
        State probe; step(probe, 0); step(probe, 1); spawn(probe, high << 10u);
        if (probe.Pieces()[0].life > 4.8f) { longSeed = high << 10u; break; }
    }
    State full;
    step(full, 0);
    for (std::uint32_t tick = 1; tick <= 64; ++tick) {
        step(full, tick);
        for (unsigned n = 0; n < PerTick; ++n) spawn(full, longSeed);
    }
    Check(full.Count() == Capacity, "R054 pool chega exatamente a 192");
    step(full, 65);
    Check(!spawn(full, longSeed) && full.Count() == Capacity, "R054 cheio descarta excedente sem despejo");
    grasscut::Clippings clippings;
    for (unsigned n = 0; n < 256; ++n) clippings.Spawn({0, 0, 0}, {-1, 0, 0}, 10, color, n);
    Check(clippings.Count() == grasscut::ClippingCapacity && full.Count() == Capacity,
          "R054 sementes nao consomem teto das aparas");
    clippings.Reset();
    Check(full.Count() == Capacity, "R054 limpar aparas preserva sementes");
    full.Reset();
    Check(full.Count() == 0 && full.spawned == 0 && full.ticks == 0, "R054 reset explicito completo");
}

void TestGrassLight() {
    using namespace grasslight;
    const Light light{Unit({1,0.25f,0}), {0.35f,0.40f,0.30f}, {0.9f,0.8f,0.6f}};
    const Rgb base{139,167,75};
    const auto front = Prepare({1,0.25f,0}, {0,0,-1});
    const auto sunward = Evaluate({0.8f,0,0.6f}, front);
    const auto opposite = Evaluate({-0.8f,0,0.6f}, front);
    Check(sunward.diffuse > opposite.diffuse + 0.15f, "R051 lado solar mais claro com wrap moderado");
    const auto lit = Shade(base, light, sunward, 0.5f, 0.5f);
    const auto shadow = Shade(base, light, opposite, 0.5f, 0.5f);
    Check(lit[1] > shadow[1] && shadow[1] > 0.8f*lit[1], "R051 contraste preserva base para GI e sombras");
    const auto a = Evaluate({0.8f,0,0.6f}, front), b = Evaluate({-0.8f,0,-0.6f}, front);
    Check(a.diffuse == b.diffuse && a.transmission == b.transmission && a.sheen == b.sheen,
          "R051 duas faces invariantes ao winding");
    Check(front.transmission == 0, "R052 lateral nao transmite");
    const auto back = Prepare({1,0.12f,0}, {1,0,0});
    const auto withSun = Prepare({1,0.12f,0}, {-1,0,0});
    Check(back.transmission > 0.25f && withSun.transmission == 0, "R052 somente sol atras da lamina para a camera");
    const auto backTerms = Evaluate({-1,0,0}, back);
    Check(backTerms.transmission > 0 && Evaluate({-1,0,0}, withSun).transmission == 0,
          "R052 face traseira recebe transmissao");
    const auto root = Shade(base, light, backTerms, 0, 0);
    const auto tip = Shade(base, light, backTerms, 1, 0);
    Check(tip[0] > root[0] && tip[1] > root[1], "R052 transmissao cresce nas pontas");
    auto noTransmission = backTerms; noTransmission.transmission = 0;
    Check(Shade(base,light,backTerms,0,0) == Shade(base,light,noTransmission,0,0),
          "R052 raiz nao recebe aro artificial");
    float previous = 1;
    for (int i = 6; i <= 100; ++i) {
        const float y = float(i)/100.0f;
        const Vec3 sun{std::sqrt(std::max(0.0f,1-y*y)),y,0};
        const auto f = Prepare(sun, sun); // Mesmo alinhamento para isolar a altura solar.
        Check(f.transmission <= previous + 0.000001f, "R052 transmissao decresce com altura acima da faixa do horizonte");
        previous = f.transmission;
    }
    Check(Prepare({1,0,0},{1,0,0}).transmission == 0 &&
          Prepare({1,-0.1f,0},{1,0,0}).transmission == 0, "R052 sem aro solar abaixo do horizonte");
    Check(Prepare({1,0.00001f,0},{1,0,0}).transmission < 0.0001f,
          "R052 horizonte continuo sem degrau");
    const Terms uniform{0.8f,0,0};
    const auto dense = Shade(base, light, uniform, 0, 1);
    const auto sparse = Shade(base, light, uniform, 0, 0);
    Check(dense[1] < sparse[1] && dense[1] > 0.94f*sparse[1], "dossel denso escurece levemente a raiz");
    Check(Shade(base,light,uniform,1,0) == Shade(base,light,uniform,1,1), "dossel nao afeta a ponta");
    const auto specFrame = Prepare({0,1,1}, {0,-1,-1});
    const auto sheen = Evaluate({0,1,1},specFrame);
    const auto offSheen = Evaluate({0,1,1}, Prepare({0,1,1},{1,0,0}));
    Check(sheen.sheen > 0.05f && offSheen.sheen < sheen.sheen*0.2f, "sheen fraco depende da camera");
    auto matte = sheen; matte.sheen = 0;
    const auto glossyTip = Shade(base,light,sheen,1,0);
    const auto matteTip = Shade(base,light,matte,1,0);
    Check(glossyTip[1] > matteTip[1] && glossyTip[1]-matteTip[1] < 16,
          "sheen limitado a quinze niveis antes da cor solar");
    Check(Shade(base,light,sheen,0,0) == Shade(base,light,matte,0,0), "sheen ausente na raiz");
    const grassv::BladeVertex left{{{0,0,0},{0,13,3}}, {-2,0,0},0};
    const grassv::BladeVertex right{left.blade,{2,0,0},0};
    const grassv::BladeVertex point{left.blade,{},1};
    const auto nl = TriangleNormal(grassv::DeformBladeVertex(left,{}), grassv::DeformBladeVertex(right,{}),
                                   grassv::DeformBladeVertex(point,{}));
    const grass::Vec2 bend{8,5};
    const auto nb = TriangleNormal(grassv::DeformBladeVertex(left,bend), grassv::DeformBladeVertex(right,bend),
                                   grassv::DeformBladeVertex(point,bend));
    Check(Dot(Unit(nl),Unit(nb)) < 0.99f, "normal acompanha largura e haste realmente deformadas");
    Check(std::abs(Dot(nb,Sub(grassv::DeformBladeVertex(right,bend),grassv::DeformBladeVertex(left,bend)))) < 0.001f,
          "normal perpendicular a largura final");
    Check(TriangleNormal({},{},{}).x == 0 && std::isfinite(Evaluate({},back).diffuse),
          "triangulo degenerado e ponta sem largura tem fallback finito");
    for (int i = 0; i <= 20; ++i) {
        const float t = float(i)/20.0f;
        const auto f = Prepare({1,t,0.3f},{1,-0.1f,0});
        const grass::Vec2 wind{3*t,-2*t};
        const auto mean = CoverageTerms(f,wind);
        Rgb average{};
        for (const auto n : CoverageNormals(wind)) {
            const auto rgb = Shade(base,light,Evaluate(n,f),t,0.5f);
            for (size_t c = 0; c < 3; ++c) average[c] += rgb[c]*0.25f;
        }
        const auto coverage = Shade(base,light,mean,t,0.5f);
        for (size_t c = 0; c < 3; ++c)
            Check(std::abs(average[c]-coverage[c]) < 0.0001f, "media detalhe/cobertura coincide antes de fog e quantizacao");
        const auto blended = Blend(Evaluate({1,0,0},f),mean,CoverageBlend(384));
        Check(Shade(base,light,blended,t,0.5f) == coverage, "fim da transicao usa exatamente a iluminacao distante");
        Check(CoverageBlend(192+t*192) >= CoverageBlend(192+std::max(0.0f,t-0.01f)*192),
              "transicao de iluminacao monotona");
        const auto repeat = Shade(base,light,CoverageTerms(f,wind),t,0.5f);
        Check(SameBits(coverage,repeat), "R051/R052 determinismo bit a bit");
    }
    Check(CoverageBlend(0) == 0 && CoverageBlend(192) == 0 && CoverageBlend(384) == 1,
          "transicao preserva detalhe proximo e converge antes da borda");
    Check(CoverageBlend(192.01f) < 0.000001f && 1-CoverageBlend(383.99f) < 0.000001f,
          "transicao suave nas duas extremidades");
    const float values[]{-INFINITY,-1000,-1,0,0.5f,1,255,1000,INFINITY,NAN};
    for (const float x : values) for (const float y : values) {
        const Light extreme{{x,y,x},{x,y,x},{y,x,y}};
        const auto f = Prepare(extreme.sun,{y,x,y});
        const auto terms = Evaluate({x,y,x},f);
        const auto rgb = Shade({x,y,x},extreme,terms,x,y);
        for (const float color : rgb) {
            Check(std::isfinite(color) && color >= 0 && color <= 255, "cor limitada e finita inclusive entradas invalidas");
            Check(float(Byte(color)) <= color+0.0001f, "conversao byte limitada");
        }
    }
    Check(Byte(-1) == 0 && Byte(1000) == 255 && Byte(NAN) == 0 && Byte(INFINITY) == 0,
          "conversao byte satura valores finitos e recusa nao finitos");
    const Light dark{light.sun,{0.3f,0.3f,0.3f},{0,0,0}};
    Check(Shade(base,dark,backTerms,1,0) == Shade(base,dark,uniform,1,0), "sem cor solar nao ha direta transmissao ou sheen");
    const Light red{light.sun,{0,0,0},{1,0,0}};
    const auto redRgb = Shade(base,red,backTerms,1,0);
    Check(std::abs(redRgb[1]-base[1]*0.39f) < 0.0001f && redRgb[0] > base[0]*0.39f,
          "transmissao e aro usam cor do jogo por canal");
}

void PrintLightReference() {
    using namespace grasslight;
    struct Reference { const char* name; Vec3 sun, ray; Rgb ambient, direct; };
    const Reference rows[]{
        {"12h", {0,1,0.166667f}, {-1,-0.18f,0}, {0.40f,0.43f,0.36f}, {1,0.96f,0.85f}},
        {"16h lateral", {-0.866025f,0.5f,0.083333f}, {0,-0.18f,-1}, {0.38f,0.37f,0.31f}, {1,0.84f,0.61f}},
        {"17h30 contra", {-0.991445f,0.130526f,0.021754f}, {-1,-0.18f,0}, {0.32f,0.29f,0.25f}, {1,0.68f,0.36f}},
        {"17h30 a favor", {-0.991445f,0.130526f,0.021754f}, {1,-0.18f,0}, {0.32f,0.29f,0.25f}, {1,0.68f,0.36f}},
    };
    std::puts("Referencia sintetica R051/R052: RGB raiz/meio/ponta; cobertura ponta; transmissao");
    for (const auto& row : rows) {
        const Light light{Unit(row.sun),row.ambient,row.direct};
        const auto frame = Prepare(light.sun,row.ray);
        const auto terms = Evaluate({1,0.25f,0},frame);
        std::printf("%s",row.name);
        for (const float t : {0.0f,0.5f,1.0f}) {
            const Rgb palette{std::lerp(74.0f,139.0f,t),std::lerp(100.0f,167.0f,t),std::lerp(43.0f,75.0f,t)};
            const auto rgb = Shade(palette,light,terms,t,0.5f);
            std::printf(" | %u,%u,%u",unsigned(Byte(rgb[0])),unsigned(Byte(rgb[1])),unsigned(Byte(rgb[2])));
        }
        const auto rgb = Shade({139,167,75},light,CoverageTerms(frame,{}),1,0.5f);
        std::printf(" | %u,%u,%u | %.6f\n",unsigned(Byte(rgb[0])),unsigned(Byte(rgb[1])),unsigned(Byte(rgb[2])),terms.transmission);
    }
}

void TestCut() {
    using namespace grasscut;
    constexpr float tau = 6.28318530718f;
    const Vec3 link{10, 20, 30};
    Check(InSector({10, 20, 93.9f}, link, 0, 1, 64, 2.4f), "corte dentro do raio");
    Check(!InSector({10, 20, 94}, link, 0, 1, 64, 2.4f), "borda do raio excluida como PushArc");
    Check(!InSector({10, 20, -10}, link, 0, 1, 64, 2.4f), "setor recusa atras");
    Check(InSector({10, 60, 50}, link, 0, 1, 64, 2.4f) &&
          InSector({10, -20, 50}, link, 0, 1, 64, 2.4f), "altura inclui limites mais e menos 40");
    Check(!InSector({10, 60.01f, 50}, link, 0, 1, 64, 2.4f) &&
          !InSector({10, -20.01f, 50}, link, 0, 1, 64, 2.4f), "altura recusa fora da janela");
    Check(InSector({-79, 20, 30}, link, 0, 1, 90, tau), "giro inclui lateral e traseira");
    Check(InSector(link, link, 0, 1, 64, 2.4f), "raiz no centro e cortada");
    Check(!InSector(link, link, 0, 0, 64, 2.4f) && !InSector(link, link, 0, 1, 0, 2.4f) &&
          !InSector(link, link, 0, 1, 64, 0), "setor invalido recusado");
    Check(!InSector({NAN, 0, 0}, link, 0, 1, 64, 2.4f) &&
          !InSector(link, link, 0, 1, INFINITY, 2.4f), "setor nao aceita nao finitos");
    for (int i = -314; i <= 314; ++i) {
        const float angle = float(i) * 0.01f;
        const bool inside = InSector({10 + 50 * std::sin(angle), 20, 30 + 50 * std::cos(angle)},
                                     link, 0, 2, 64, 2.4f);
        if (std::abs(std::abs(angle) - 1.2f) > 0.001f)
            Check(inside == (std::abs(angle) < 1.2f), "abertura e normalizacao do setor");
    }
    Check(Height(0) == Stump && Height(DelayTicks) == Stump, "toco durante 20 segundos");
    Check(Height(DelayTicks + GrowTicks) == 1 && Height(2000) == 1, "rebrota termina em 45 segundos");
    Check(std::abs(Height(650) - 0.61f) < 0.00001f, "meio da rebrota suave");
    for (std::uint64_t age = 1; age <= 1000; ++age) {
        Check(Height(age) >= Height(age - 1) && Height(age) <= 1, "curva monotona limitada");
        Check(Height(age) - Height(age - 1) < 0.003f, "rebrota sem pop por tick");
    }
    Check(Height(401) - Stump < 0.00002f && 1 - Height(899) < 0.00002f,
          "derivada suave no inicio e fim");
    const auto stump = Shape({0, 0, 0}, {2, 20, 0}, {0, 20, 0}, Stump, true);
    Check(stump.x == 0 && std::abs(stump.y - 4.4f) < 0.00001f, "flor cortada colapsa petalas no toco");
    const auto bloom = Shape({0, 0, 0}, {2, 20, 0}, {0, 20, 0}, 1, true);
    Check(bloom.x == 2 && bloom.y == 20, "flor totalmente reconstituida");
    const auto blade = Shape({5, 7, 9}, {5, 107, 9}, {5, 107, 9}, Stump, false);
    Check(blade.x == 5 && blade.y == 29 && blade.z == 9, "haste fica com 22 por cento da altura");

    Table table;
    Check(table.Count() == 0 && !table.HasChunk(-1, 2), "tabela inicia vazia");
    Check(table.Scale({1, 2, 3}, 100) == 1, "planta sem corte permanece inteira");
    Check(table.Cut({-1, 2, 5}, 10), "primeiro corte gera aparas");
    Check(!table.Cut({-1, 2, 5}, 20) && table.Count() == 1, "toco repetido nao duplica entrada ou aparas");
    Check(table.HasChunk(-1, 2) && !table.HasChunk(-1, 3), "contador de chunk separa coordenadas");
    Check(table.Scale({-1, 2, 5}, 670) > Stump && table.Scale({-1, 2, 6}, 670) == 1,
          "chave separa indice estavel da planta");
    Check(table.Cut({-1, 2, 5}, 670), "rebrota pode ser cortada novamente");
    table.Reset();
    for (std::uint32_t i = 0; i < Capacity; ++i)
        Check(table.Cut({int(i % 127u), -int(i / 127u), i}, 0), "preenche tabela fixa");
    Check(table.Count() == Capacity, "tabela atinge 4096");
    table.Cut({0, 0, 0}, 1); // Atualiza a idade de despejo da primeira entrada.
    table.Cut({-99, -99, 99999}, 1);
    Check(table.Count() == Capacity && table.Scale({1, 0, 1}, 1) == 1 &&
          table.Scale({0, 0, 0}, 1) == Stump, "cheia despeja a mais antiga e preserva recorte recente");
    for (std::uint32_t i = 2; i < Capacity; ++i)
        Check(table.Scale({int(i % 127u), -int(i / 127u), i}, 1) == Stump, "despejo preserva demais chaves");
    table.Expire(900);
    Check(table.Count() == 2 && table.HasChunk(0, 0), "expiracao remove somente entradas completas");
    table.Expire(901);
    Check(table.Count() == 0 && !table.HasChunk(0, 0) && !table.HasChunk(-99, -99), "expiracao limpa flags de chunks");
    // Cadeias colidentes: remover inicio, meio e fim e reutilizar nao perde entradas.
    for (std::uint32_t i = 0; i < 80; ++i) table.Cut({7, 8, i}, i);
    table.Expire(940);
    Check(table.Count() == 39 && table.Scale({7, 8, 41}, 940) < 1, "expiracao em bucket compartilhado");
    for (std::uint32_t i = 100; i < 200; ++i) table.Cut({7, 8, i}, 940);
    Check(table.Count() == 139 && table.Scale({7, 8, 150}, 940) == Stump, "reutiliza slots removidos");

    Clippings a, b;
    const std::array<std::uint8_t, 4> color{100, 150, 40, 255};
    a.Spawn({10, 0, 0}, {}, 8, color, 42);
    b.Spawn({10, 0, 0}, {}, 8, color, 42);
    Check(a.Count() >= 2 && a.Count() <= 4, "cada corte solta de duas a quatro aparas");
    for (const auto& piece : a.Pieces()) if (piece.live) {
        Check(piece.life >= 1.2f && piece.life <= 2 && piece.velocity.x > 0 && piece.velocity.y > 0,
              "vida e impulso para fora e para cima");
        Check(piece.color == color, "aparas preservam cor da planta");
    }
    bool landed = false;
    for (int tick = 0; tick < 50; ++tick) {
        a.Step({20, 0, -10}, float(tick) / 20);
        b.Step({20, 0, -10}, float(tick) / 20);
        Check(a.Count() == b.Count(), "contagem de aparas deterministica");
        for (size_t i = 0; i < ClippingCapacity; ++i) {
            const auto& x = a.Pieces()[i]; const auto& y = b.Pieces()[i];
            if (!x.live) continue;
            Check(x.position.x == y.position.x && x.position.y == y.position.y && x.position.z == y.position.z &&
                  x.angle == y.angle && x.Fade() == y.Fade(), "integracao e giro deterministicos");
            Check(x.position.y >= x.floor && x.Fade() >= 0 && x.Fade() <= 1, "aparas respeitam piso e escala");
            if (x.grounded) {
                landed = true;
                Check(x.position.y == x.floor && x.velocity.x == 0 && x.velocity.y == 0 && x.velocity.z == 0,
                      "aparas pousadas param");
            }
        }
    }
    Check(landed && a.Count() == 0, "aparas caem e morrem");
    for (std::uint32_t i = 0; i < 200; ++i) a.Spawn({}, {}, 10, color, i);
    Check(a.Count() == ClippingCapacity, "teto global de 256 aparas");
    a.Spawn({}, {}, 10, color, 22);
    Check(a.Count() == ClippingCapacity, "excesso nao excede teto");
    a.Reset(); Check(a.Count() == 0, "reset limpa aparas");
    a.Spawn({}, {}, 100, color, 42); b.Reset(); b.Spawn({}, {}, 100, color, 42);
    a.Step({100, 0, 0}, 0); b.Step({}, 0);
    Check(a.Pieces()[0].velocity.x > b.Pieces()[0].velocity.x, "vento da cena empurra aparas");
    for (int i = 0; i < 41; ++i) { a.Step({}, 0); b.Step({}, 0); }
    Check(a.Count() == 0 && b.Count() == 0, "vida maxima mata mesmo sem pouso");

    State state;
    const auto step = [&](std::uintptr_t session, int scene, std::uint32_t tick, bool pause, bool enabled = true) {
        state.Step(session, scene, tick, pause, enabled, {}, 0);
    };
    step(1, 81, 10, false);
    state.table.Cut({1, 2, 3}, state.ticks); state.clippings.Spawn({}, {}, 10, color, 1); ++state.events;
    const auto first = state.clippings.Pieces()[0].position;
    step(1, 81, 10, false); step(1, 81, 11, true); step(1, 81, 12, true);
    Check(state.ticks == 0 && state.clippings.Pieces()[0].position.y == first.y && state.events == 1,
          "pausa e hook duplicado congelam corte e aparas");
    step(1, 81, 13, false);
    Check(state.ticks == 1 && state.clippings.Pieces()[0].position.y != first.y, "retoma somente um tick apos pausa");
    step(1, 81, 4000, false);
    Check(state.ticks == 2, "salto de contador nao recupera tempo perdido como relogio do vento");
    for (std::uint32_t i = 4001; i <= 4898; ++i) step(1, 81, i, false);
    Check(state.ticks == 900 && state.table.Count() == 0, "relogio expira corte apos 900 ticks ativos");
    state.table.Cut({1, 2, 3}, state.ticks); state.clippings.Spawn({}, {}, 10, color, 1);
    step(1, 82, 4900, true);
    Check(state.ticks == 0 && state.table.Count() == 0 && state.clippings.Count() == 0 && state.events == 0,
          "troca de cena zera mesmo pausado");
    state.table.Cut({1, 2, 3}, 0); step(2, 82, 4901, false);
    Check(state.ticks == 0 && state.table.Count() == 0, "troca de sessao zera");
    state.table.Cut({1, 2, 3}, 0); step(2, 82, 1, false);
    Check(state.ticks == 0 && state.table.Count() == 0, "retrocesso de tick zera");
    state.table.Cut({1, 2, 3}, 0); step(0, 82, 2, false);
    Check(!state.clock.initialized && state.table.Count() == 0, "ausencia de sessao zera");
    step(1, 81, 10, false); state.table.Cut({1, 2, 3}, 0); step(1, 81, 11, false, false);
    Check(state.ticks == 0 && state.table.Count() == 0 && !state.clock.initialized, "cut off limpa estado");
    step(1, 81, 12, false); step(1, 81, 13, false);
    Check(state.ticks == 1, "cut on reinicia relogio");
    state.Reset(); step(1, 81, 0xffffffffu, false); step(1, 81, 0, false);
    Check(state.ticks == 1, "wrap de tick avanca como relogio do vento");
}

void TestMeshBatches() {
    // Mesmo shape .indices dos tipos do SDK legado e do contrato local unificado.
    struct Triangle { uint16_t indices[3]; };
    std::array<Triangle, grassmesh::SOURCE_TRIANGLE_LIMIT> source{};
    grassmesh::Partition part;
    for (unsigned pattern = 0; pattern < 4; ++pattern) {
        for (uint32_t i = 0; i < source.size(); ++i) {
            for (uint32_t c = 0; c < 3; ++c) {
                uint32_t global = 0;
                if (pattern == 0) global = (3 * i + c) % grassmesh::SOURCE_VERTEX_LIMIT;
                if (pattern == 1) global = c; // Todos os triangulos compartilham os tres vertices.
                if (pattern == 2) global = c == 0 ? 0 : (i + c) % grassmesh::SOURCE_VERTEX_LIMIT;
                if (pattern == 3) global = (i * 7 + (c == 2 ? 0 : c)) % grassmesh::SOURCE_VERTEX_LIMIT;
                source[i].indices[c] = static_cast<uint16_t>(global);
            }
        }
        // Cada tamanho de 1 ate o limite 4096 dos contratos, inclusive alem do maximo do provider.
        for (uint32_t count = 1; count <= source.size(); ++count) {
            const bool valid = grassmesh::PartitionMesh(source.data(), count, grassmesh::SOURCE_VERTEX_LIMIT, part);
            Check(valid, "particionamento aceita malhas de 1 ate 4096 triangulos");
            if (!valid) continue;
            bool preserved = part.triangleCount == count;
            bool limited = part.batchCount <= grassmesh::BatchBound(count) && part.vertexCount <= 3 * count;
            bool localValid = true;
            uint32_t visited = 0;
            uint32_t vertices = 0;
            for (uint32_t b = 0; b < part.batchCount; ++b) {
                const auto& batch = part.batches[b];
                limited &= batch.vertexCount > 0 && batch.vertexCount <= 30 && batch.triangleCount > 0;
                preserved &= batch.triangleOffset == visited && batch.vertexOffset == vertices;
                for (uint32_t t = 0; t < batch.triangleCount; ++t) {
                    const uint32_t index = batch.triangleOffset + t;
                    for (uint32_t c = 0; c < 3; ++c) {
                        const uint8_t local = part.triangles[index][c];
                        if (local >= batch.vertexCount) { localValid = false; continue; }
                        preserved &= part.globals[batch.vertexOffset + local] == source[index].indices[c];
                    }
                }
                visited += batch.triangleCount;
                vertices += batch.vertexCount;
            }
            Check(preserved && visited == count && vertices == part.vertexCount,
                  "cada triangulo e seus cantos sao preservados na ordem original");
            Check(limited, "lotes nunca excedem 30 vertices e respeitam limites de armazenamento");
            Check(localValid, "indices locais sempre apontam para vertices do lote");
            Check(part.CommandCount() <= grassmesh::CommandBound(count),
                  "contagem real de comandos respeita o limite usado pelo anel");
            if (pattern == 1)
                Check(part.batchCount == 1 && part.vertexCount == 3, "indices compartilhados reutilizam vertices");
        }
    }
    for (uint16_t i = 0; i < 33; ++i) source[i / 3].indices[i % 3] = i;
    Check(grassmesh::PartitionMesh(source.data(), 10, 33, part) && part.batchCount == 1 &&
          part.batches[0].vertexCount == 30, "dez triangulos independentes cabem em um lote");
    Check(grassmesh::PartitionMesh(source.data(), 11, 33, part) && part.batchCount == 2 &&
          part.batches[1].triangleCount == 1, "undecimo triangulo abre lote sem perder o impar");
    source[0] = {{4095, 4095, 4095}};
    Check(grassmesh::PartitionMesh(source.data(), 1, 4096, part) && part.vertexCount == 1,
          "triangulo degenerado e ultimo indice valido sao preservados");
    source[0].indices[2] = 4096;
    Check(!grassmesh::PartitionMesh(source.data(), 1, 4096, part) && part.triangleCount == 0,
          "indice global invalido e rejeitado antes da emissao");
    Check(!grassmesh::PartitionMesh(source.data(), 0, 1, part) &&
          !grassmesh::PartitionMesh(source.data(), 4097, 4096, part) &&
          !grassmesh::PartitionMesh(source.data(), 1, 4097, part) &&
          !grassmesh::PartitionMesh(static_cast<const Triangle*>(nullptr), 1, 3, part),
          "malhas vazias, nulas e acima dos limites sao rejeitadas");

    grassmesh::FrameRing ring;
    Check(ring.Begin(0) && ring.slice == 0 && !ring.Begin(0), "mesmo frame conserva a fatia e seus cursores");
    Check(ring.Begin(1) && ring.slice == 1 && ring.Begin(2) && ring.slice == 2 &&
          ring.Begin(3) && ring.slice == 0, "anel so reutiliza fatia apos tres mudancas de frame");
    Check(ring.Begin(UINT32_MAX) && ring.slice == 1 && ring.Begin(0) && ring.slice == 2 &&
          ring.Begin(100) && ring.slice == 0 && ring.Begin(0) && ring.slice == 1,
          "wrap, salto e reinicio do contador avancam uma fatia sem colisao por modulo");
}

void TestSceneWind() {
    grasswind::Scene scene;
    scene.direction = {80, 80, 80};
    scene.skybox = 1;
    const auto ambient = grassv::MakeSceneWindFrame(scene);
    Check(ambient.active && std::abs(ambient.scale - 1.0f) < 0.000001f,
          "brisa ambiente 40 tem escala um");
    Check(std::abs(std::hypot(ambient.base[0], ambient.base[2]) - grassv::WIND_REF_SPEED) < 0.000001f,
          "brisa ambiente usa velocidade de referencia em unidades por segundo");
    for (uint8_t phase : {uint8_t(0), uint8_t(91), uint8_t(255)}) {
        for (float seconds : {0.0f, 0.05f, 12.0f}) {
            const auto legacy = grassv::ComputeWind(seconds, 0, 0, phase, 0.55f);
            for (float gust : {0.7f, 1.0f, 1.9f}) {
                const auto wind = grassv::ComputeSceneWind(ambient, seconds, 0, 0, phase, 0.55f, gust);
                Check(std::abs(std::hypot(wind.x, wind.z) - std::hypot(legacy.x, legacy.z) * gust) < 0.000001f,
                      "brisa preserva modulo legado e flutter por fase multiplicados pela rajada");
            }
        }
    }
    scene.hostWind = false;
    scene.override = 255;
    Check(SameBits(grasswind::Base(scene), std::array<float, 3>{}), "campo desligado tem base zero mesmo com override");
    const auto disabled = grassv::MakeSceneWindFrame(scene);
    scene.hostWind = true;
    scene.override = -1;
    scene.skybox = 2; // Interior com direção não nula, mas velocidade zero.
    const auto indoor = grassv::MakeSceneWindFrame(scene);
    scene.skybox = 1;
    scene.direction = {0, 80, 0};
    const auto vertical = grassv::MakeSceneWindFrame(scene);
    scene.direction = {80, 80, 80};
    scene.override = 0;
    const auto zeroOverride = grassv::MakeSceneWindFrame(scene);
    auto inactive = ambient;
    inactive.active = false; // Nem base/escala antigas podem contaminar o fallback.
    for (const auto& frame : {grassv::SceneWindFrame{}, disabled, indoor, vertical, zeroOverride, inactive}) {
        Check(!frame.active, "base zero ou campo desligado seleciona fallback");
        for (float seconds : {0.0f, 0.05f, 12.0f, 1234.5f}) {
            for (float x : {-2300.0f, -0.0f, 0.0f, 512.5f}) {
                for (uint8_t phase : {uint8_t(0), uint8_t(91), uint8_t(255)}) {
                    for (float strength : {0.0f, 0.55f, 0.90f, 1.05f, 20.0f}) {
                        const auto legacy = grassv::ComputeWind(seconds, x, -0.7f * x, phase, strength);
                        const auto wind = grassv::ComputeSceneWind(frame, seconds, x, -0.7f * x, phase, strength, 1.9f);
                        Check(SameBits(legacy.x, wind.x) && SameBits(legacy.z, wind.z),
                              "fallback preserva cada bit inclusive zeros e amplitudes acima do teto");
                    }
                }
            }
        }
    }

    scene.skybox = 0;
    scene.override = -1;
    for (const auto& direction : {std::array<float, 3>{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1},
                                 {3, 50, 4}, {-3, -50, 4}, {3, 0, -4}, {-3, 0, -4}}) {
        scene.direction = direction;
        float previous = 0.0f;
        for (float speed : {10.0f, 40.0f, 100.0f, 255.0f}) {
            scene.speed = speed;
            const auto frame = grassv::MakeSceneWindFrame(scene);
            const auto wind = grassv::ComputeSceneWind(frame, 0, 0, 0, 0, 0.2f, 1.0f);
            const float magnitude = std::hypot(wind.x, wind.z);
            Check(frame.active && wind.x * frame.dirX + wind.z * frame.dirZ > 0,
                  "inclinacao aponta a favor do vento em todos os quadrantes");
            Check(std::abs(wind.x * frame.dirZ - wind.z * frame.dirX) < 0.000001f,
                  "vento nao tem componente perpendicular");
            Check(magnitude > previous, "modulo cresce com velocidade sem saturacao");
            previous = magnitude;
        }
        const auto frame = grassv::MakeSceneWindFrame(scene); // 255 => 60 u/s.
        Check(std::abs(std::hypot(frame.base[0], frame.base[2]) - 60.0f) < 0.00001f &&
                  frame.scale == grassv::WIND_MAX_SCALE,
              "vento maximo tem 60 u/s e escala limitada a 2,5");
        bool reachedCap = false;
        for (int tick = 0; tick < 400; ++tick) {
            for (uint8_t phase : {uint8_t(0), uint8_t(91), uint8_t(255)}) {
                const auto wind = grassv::ComputeSceneWind(frame, static_cast<float>(tick) * 0.05f, -110, 700, phase, 1.05f, 1.9f);
                const float magnitude = std::hypot(wind.x, wind.z);
                Check(magnitude <= grassv::WIND_MAX_OFFSET + 0.000001f &&
                          wind.x * frame.dirX + wind.z * frame.dirZ > 0,
                      "60 u/s e rajada maxima respeitam teto e sentido em toda a onda");
                reachedCap = reachedCap || magnitude >= grassv::WIND_MAX_OFFSET - 0.000001f;
            }
        }
        Check(reachedCap, "rajada maxima realmente aciona teto");

        // Sem saturação: remove apenas o flutter conhecido para seguir uma frente
        // durante dt, deslocando a amostra 1,35/|k| unidades/s a favor do vento.
        const float k = std::hypot(0.013f, 0.006f);
        const float travel = 1.35f / k;
        const auto wavePart = [&](float t, float x, float z) {
            const auto w = grassv::ComputeSceneWind(frame, t, x, z, 91, 0.1f, 1.0f);
            return (w.x * frame.dirX + w.z * frame.dirZ) /
                       (0.1f * std::hypot(1.0f, 0.46f) * frame.scale) -
                   0.3f * std::sin(91.0f * 0.0245436926f + t * 2.3f);
        };
        const float start = wavePart(2, 100, -200);
        Check(std::abs(start - wavePart(3, 100 + frame.dirX * travel, -200 + frame.dirZ * travel)) < 0.000002f,
              "onda preserva frequencia espacial e avanca a favor do vento");
        Check(std::abs(start - wavePart(2, 100 - frame.dirZ * 90, -200 + frame.dirX * 90)) < 0.000002f,
              "onda constante transversalmente ao vento");
    }

    // Pior alinhamento: lean de repouso e vento no mesmo sentido, planta mínima.
    for (auto form : {grassv::MAIN_BLADE, grassv::SIDE_BLADE, grassv::SHORT_BLADE,
                      grassv::UNDERGROWTH_BLADE, grassv::DETAIL_FAR_BLADE}) {
        const grass::Blade blade{{0, 0, 0}, {form.lean * 0.78f, form.height * 0.78f, 0}};
        const auto tip = grassv::DeformBladeVertex({blade, {}, 1}, {grassv::WIND_MAX_OFFSET, 0});
        Check(tip.y / blade.tip.y > 0.60f, "teto conserva mais de 60% da altura ate na menor lamina");
        Check(std::abs(Distance(tip, {}) - Distance(blade.tip, {})) < 0.000002f,
              "teto preserva comprimento apos deformacao");
    }
}

#ifdef GRASS_WIND_HOST_PARITY
void TestWindHostParity() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (float value : {-255.0f, -0.0f, 0.0f, 40.0f, 255.0f, nan, inf, -inf}) {
        Check(SameBits(grasswind::Finite(value), WindField::Finite(value)), "Finite identico ao host");
        for (bool sky : {false, true}) {
            for (float ambient : {-1.0f, 0.0f, 40.0f, 255.0f, nan, inf}) {
                Check(SameBits(grasswind::EffectiveSpeed(value, sky, ambient),
                               WindField::EffectiveSpeed(value, sky, ambient)), "EffectiveSpeed identico ao host");
            }
        }
    }
    for (int sky = -1; sky <= 256; ++sky)
        Check(grasswind::AmbientSky(sky) == WindField::AmbientSky(sky), "AmbientSky identico ao host");
    for (const auto& direction : {std::array<float, 3>{80, 80, 80}, {0, 100, 0}, {3, 0, -4}, {-3, 0, 4},
                                 {0.00001f, 0, 0}, {1, 0, 0}, {nan, inf, 4}, {inf, 0, nan}}) {
        for (float speed : {-10.0f, -0.0f, 0.0f, 1.0f, 40.0f, 255.0f, 300.0f, nan, inf}) {
            const auto base = WindField::BaseVelocity(direction, speed);
            Check(SameBits(grasswind::BaseVelocity(direction, speed), base), "BaseVelocity identico ao host bit a bit");
            for (float seconds : {0.0f, 0.05f, 12.0f, 600.0f}) {
                for (float x : {-1500.0f, 0.0f, 1234.5f}) {
                    Check(SameBits(grasswind::Gust(x, -x * 0.7f, seconds, base),
                                   WindField::Gust(x, -x * 0.7f, seconds, base)), "Gust identico ao host bit a bit");
                }
            }
            for (int sky : {0, 1, 2, 3, 9, 10, 0x1D}) {
                for (int overrideSpeed : {-1, 0, 40, 255, 300}) {
                    grasswind::Scene scene;
                    scene.direction = direction;
                    scene.speed = speed;
                    scene.skybox = sky;
                    scene.override = overrideSpeed;
                    const float effective = overrideSpeed >= 0 ? float(overrideSpeed) :
                        WindField::EffectiveSpeed(speed, WindField::AmbientSky(sky), 40);
                    Check(SameBits(grasswind::Base(scene), WindField::BaseVelocity(direction, effective)),
                          "Scene aplica brisa e override com as formulas do host");
                }
            }
        }
    }
    Check(grasswind::MaxSpeed == WindField::MaxSpeed && grasswind::GustAmplitude == WindField::GustAmplitude &&
              grasswind::GustWavelength == WindField::GustWavelength &&
              grasswind::GustFrontSpeed == WindField::GustFrontSpeed, "constantes do campo identicas ao host");
    Check(grasswind::TickSeconds == WindField::TickSeconds, "passo do relogio identico ao host");

    // Mesma sequência no relógio da grama e no WindField::State real: o tempo da rajada deve bater bit a bit.
    struct Step { std::uintptr_t session; int scene; std::uint32_t tick; bool paused; bool enabled; };
    std::vector<Step> steps;
    std::uint32_t tick = 100;
    for (int i = 0; i < 200; ++i) steps.push_back({1, 81, ++tick, false, true});      // jogar 10 s
    for (int i = 0; i < 200; ++i) steps.push_back({1, 81, tick, true, true});         // pausa: tick parado
    for (int i = 0; i < 50; ++i) steps.push_back({1, 81, ++tick, true, true});        // tick com pausa
    for (int i = 0; i < 3; ++i) steps.push_back({1, 81, tick, false, true});          // render repetido
    steps.push_back({1, 81, tick += 7, false, true});                                 // salto: um passo só
    for (int i = 0; i < 20; ++i) steps.push_back({1, 81, ++tick, false, false});      // campo desligado
    for (int i = 0; i < 20; ++i) steps.push_back({1, 81, ++tick, false, true});       // religado do zero
    steps.push_back({1, 82, ++tick, false, true});                                    // troca de cena
    for (int i = 0; i < 10; ++i) steps.push_back({1, 82, ++tick, false, true});
    steps.push_back({1, 82, tick - 5, false, true});                                  // retrocesso
    steps.push_back({2, 82, 0, false, true});                                         // nova sessão
    steps.push_back({0, 82, 1, false, true});                                         // sem sessão
    grasswind::Clock clock;
    WindField::State host;
    bool same = true;
    for (const auto& s : steps) {
        WindField::Input in;
        in.session = s.session;
        in.scene = s.scene;
        in.tick = s.tick;
        in.paused = s.paused;
        in.enabled = s.enabled;
        in.direction = {1, 0, 0};
        in.speed = 40;
        const float hostSeconds = host.Step(in).velocityClock[3];
        same = same && SameBits(clock.Step(s.session, s.scene, s.tick, s.paused, s.enabled), hostSeconds);
    }
    Check(same, "relogio da rajada identico ao WindField::State em pausa, salto, cena, sessao e campo desligado");
}
#endif

void TestWindClock() {
    grasswind::Clock clock;
    std::uint32_t tick = 0;
    float seconds = 0.0f;
    for (int i = 0; i < 200; ++i) seconds = clock.Step(1, 81, ++tick, false, true);
    Check(std::abs(seconds - 9.95f) < 0.0001f, "jogar 200 ticks avanca 199 passos depois do primeiro");
    for (int i = 0; i < 200; ++i) seconds = clock.Step(1, 81, ++tick, true, true);
    Check(std::abs(seconds - 9.95f) < 0.0001f, "pausa nao avanca a rajada, mesmo com tick novo");
    seconds = clock.Step(1, 81, ++tick, false, true);
    Check(std::abs(seconds - 10.0f) < 0.0001f, "primeira amostra depois da pausa avanca so um passo");
    Check(clock.Step(1, 81, tick, false, true) == seconds, "render repetido no mesmo tick nao avanca");
    Check(std::abs(clock.Step(1, 81, tick + 9, false, true) - 10.05f) < 0.0001f, "salto de tick vale um passo");
    Check(clock.Step(1, 81, tick + 10, false, false) == 0.0f && clock.Step(1, 81, tick + 11, false, true) == 0.0f,
          "campo desligado zera e religa em zero");
    clock.Step(1, 81, tick + 12, false, true);
    Check(clock.Step(1, 82, tick + 13, false, true) == 0.0f, "troca de cena reinicia");
    clock.Step(1, 82, tick + 14, false, true);
    Check(clock.Step(1, 82, tick, false, true) == 0.0f, "retrocesso de tick reinicia");
    Check(clock.Step(0, 82, tick + 1, false, true) == 0.0f, "sem sessao fica em zero");
}

void TestBendAdapter() {
    grass::BendField field;
    field.Reset(320.0f, -144.0f); // Mundo diferente da origem local da malha.
    for (unsigned sub = 0; sub < grassv::BEND_SUBSTEPS; ++sub) {
        field.PushCapsule({320.0f, -144.0f}, 24.0f, {80.0f, -30.0f});
        field.Step();
    }
    const auto bend = field.Sample(320.0f, -144.0f);
    Check(std::hypot(bend.x, bend.z) > 0.01f, "capsula com velocidade dobra no mundo");
    const grass::Blade blade{{14.0f, 5.0f, -12.0f}, {18.4f, 20.5f, -12.0f}};
    const auto wind = grassv::ComputeWind(12.0f, 320.0f, -144.0f, 91, 0.90f);
    const grass::Vec2 total{wind.x + bend.x, wind.z + bend.z};
    const grassv::BladeVertex root{blade, {}, 0.0f};
    const grassv::BladeVertex tip{blade, {}, 1.0f};
    const auto deformedTip = grassv::DeformBladeVertex(tip, total);
    Check(Near(grassv::DeformBladeVertex(root, total), blade.root), "adaptador fixa raiz central com vento+dobra");
    Check(std::abs(Distance(deformedTip, blade.root) - Distance(blade.tip, blade.root)) < 0.0002f,
          "adaptador preserva comprimento inclinado com vento+dobra");
    const auto half = grassv::DeformBladeVertex({blade, {}, 0.5f}, total);
    Check(std::abs(Distance(half, blade.root) * 2.0f - Distance(blade.tip, blade.root)) < 0.0002f,
          "altura normalizada aplicada uma unica vez");

    const grassv::BladeVertex vertices[] = {
        {blade, {-1.65f, 0.5f, 0}, 0}, {blade, {1.65f, -0.5f, 0}, 0},
        {blade, {1.0f, 0, -1.1f}, 0.5f}, {blade, {-1.0f, 0, -1.1f}, 0.5f},
        {blade, {0, 0.6f, 0}, 1}, {blade, {0, 0, 2.5f}, 1},
    };
    for (unsigned i = 0; i < std::size(vertices); ++i) {
        const auto rest = grassv::DeformBladeVertex(vertices[i], {});
        const auto& meta = vertices[i];
        const grass::Vec3 expected{blade.root.x + meta.t * (blade.tip.x - blade.root.x) + meta.sideOffset.x,
                                   blade.root.y + meta.t * (blade.tip.y - blade.root.y) + meta.sideOffset.y,
                                   blade.root.z + meta.t * (blade.tip.z - blade.root.z) + meta.sideOffset.z};
        Check(Near(rest, expected), "adaptador sem influencia reproduz repouso");
        if (meta.t == 0.0f) {
            Check(Near(grassv::DeformBladeVertex(meta, total), rest), "as duas bordas da raiz ficam no chao");
            continue;
        }
        for (unsigned j = i + 1; j < std::size(vertices); ++j) {
            const float before = Distance(rest, grassv::DeformBladeVertex(vertices[j], {}));
            const float after = Distance(grassv::DeformBladeVertex(vertices[i], total),
                                         grassv::DeformBladeVertex(vertices[j], total));
            Check(std::abs(before - after) < 0.0002f,
                  "rotacao preserva larguras, diagonais afuniladas e petalas");
        }
    }
    Check(Near(grassv::DeformBladeVertex(tip, {wind.x, wind.z}),
               grass::ApplyToBlade(blade, 1.0f, {wind.x, wind.z})),
          "dobra desligada conserva deformacao so por vento");
    Check(Near(grassv::DeformBladeVertex({{{1, 2, 3}, {1, 2, 3}}, {4, 0, 0}, 1}, total), {5, 2, 3}),
          "haste degenerada nao divide por zero");
    const grassv::BladeVertex horizontal{{{0, 0, 0}, {10, 0, 0}}, {0, 2, 0}, 1};
    Check(Near(grassv::DeformBladeVertex(horizontal, {-20, 0}), {-10, -2, 0}),
          "adaptador trata rotacao antiparalela");

    field.PushArc({320, -144}, {0, 1}, 64, 2.4f, 130);
    for (unsigned i = 0; i < 960; ++i) field.Step();
    const auto settled = field.Sample(320, -144);
    Check(std::hypot(settled.x, settled.z) < 0.001f, "mola retorna apos cessar corpo e golpe");
    field.Reset(320, -144);
    Check(field.Sample(320, -144).x == 0.0f && field.Sample(320, -144).z == 0.0f,
          "reset de cena limpa dobra");
}
} // namespace

void TestEquivalence099() {
    constexpr std::array<grass::Vec3, 7> suns{{{0,127,0},{-90,60,20},{-119,16,3},
                                             {30,-90,10},{-90,60,20},{-119,16,3},{-119,16,3}}};
    float maxPosition = 0, maxColor = 0;
    int maxByte = 0;
    for (unsigned scenario = 0; scenario < suns.size(); ++scenario) {
        grasslight::Light light{suns[scenario], {0.35f,0.32f,0.30f}, {0.86f,0.77f,0.64f}};
        if (scenario == 3) { light.ambient = {0.08f,0.10f,0.12f}; light.direct = {0.1f,0.14f,0.18f}; }
        const grasslight098::Light oldLight{light.sun, light.ambient, light.direct};
        const auto preparedLight = grasslight::PrepareLight(light);
        for (unsigned blade = 0; blade < 1024; ++blade) {
            const float x = float(blade%32u)*19.0f-300.0f, z = float(blade/32u)*17.0f-250.0f;
            const float angle = float(blade)*0.061f;
            const grass::Vec3 root{x, float(blade%13u), z};
            const float height = 6.5f+float(blade%19u);
            const grass::Blade shape{root,{x+4.4f*std::sin(angle),root.y+height,z+4.4f*std::cos(angle)}};
            const grasswind::Scene scene{true,{90,0,40},scenario == 4 ? 255.0f : 80.0f,1,40,-1};
            const auto wind = grassv::MakeSceneWindFrame(scene);
            const float seconds = float(blade%71u)*0.4f;
            const float gust = grasswind::Gust(x,z,seconds,wind.base);
            const auto w = grassv::ComputeSceneWind(wind,seconds,x,z,static_cast<uint8_t>(blade%256u),0.9f,gust);
            const grass::Vec2 motion{w.x+(scenario == 5 ? 16.0f : 0.0f),w.z+(scenario == 5 ? -9.0f : 0.0f)};
            const auto transform = grassv::PrepareBlade(grassv::PrepareBladeRest(shape),motion);
            const grass::Vec3 eye{x-175,root.y-40,z+180};
            const auto frame = grasslight::Prepare(light.sun,eye);
            const auto oldFrame = grasslight098::Prepare(light.sun,eye);
            const unsigned segments = 1u+blade%3u;
            std::array<grass::Vec3, 12> oldPositions{}, newPositions{};
            std::array<float, 12> heights{};
            // Haste segmentada e cinco vertices das petalas, inclusive ponta compartilhada.
            const unsigned stemVertices = 2u*segments+1u;
            const unsigned count = stemVertices+5u;
            for (unsigned vertex = 0; vertex < count; ++vertex) {
                const bool petal = vertex >= stemVertices;
                const float t = petal || vertex+1u == stemVertices ? 1.0f : float(vertex/2u)/float(segments);
                grass::Vec3 side{std::cos(angle)*(vertex%2u ? 1.3f : -1.3f),0,std::sin(angle)*(vertex%2u ? 1.3f : -1.3f)};
                if (petal) side = {float(int(vertex%3u)-1)*2.5f,0.6f,float(int(vertex%2u)*2-1)*2.5f};
                const grassv::BladeVertex meta{shape,side,t};
                auto oldP = grassref098::DeformBladeVertex(meta,motion);
                auto newP = grassv::DeformPreparedVertex(meta,transform);
                if (scenario == 6) {
                    const float scale = float(blade%101u)*0.01f;
                    const auto oldTip = petal ? grass::ApplyToBlade(shape,1,motion) : oldP;
                    const auto newTip = petal ? transform.tip : newP;
                    const auto oldCut = grasscut::Shape({x,root.y,z},{oldP.x,oldP.y,oldP.z},
                                                       {oldTip.x,oldTip.y,oldTip.z},scale,petal);
                    const auto newCut = grasscut::Shape({x,root.y,z},{newP.x,newP.y,newP.z},
                                                       {newTip.x,newTip.y,newTip.z},scale,petal);
                    oldP={oldCut.x,oldCut.y,oldCut.z}; newP={newCut.x,newCut.y,newCut.z};
                }
                oldPositions[vertex]=oldP; newPositions[vertex]=newP; heights[vertex]=t;
                const float error = Distance(oldP,newP); maxPosition=std::max(maxPosition,error);
                Check(std::isfinite(error) && error <= 0.05f,"0.9.9 posicao vs referencia 0.9.8 <= 0.05");
            }
            for (unsigned vertex=0;vertex<count;++vertex) {
                const unsigned next=(vertex+1u)%count, end=(vertex+2u)%count;
                const auto oldNormal=grasslight098::TriangleNormal(oldPositions[vertex],oldPositions[next],oldPositions[end]);
                const auto newNormal=grasslight::TriangleNormal(newPositions[vertex],newPositions[next],newPositions[end]);
                const float blend=float(blade%5u)*0.25f;
                const auto oldTerms=grasslight098::Blend(grasslight098::Evaluate(oldNormal,oldFrame),
                    grasslight098::CoverageTerms(oldFrame,{w.x,w.z}),blend);
                const auto terms=grasslight::Blend(grasslight::Evaluate(newNormal,frame),
                    grasslight::CoverageTerms(frame,{w.x,w.z}),blend);
                const grasslight::Rgb base{float(40u+blade%210u),float(70u+blade%170u),float(20u+blade%225u)};
                const auto oldRgb=grasslight098::Shade(base,oldLight,oldTerms,heights[vertex],0.86f);
                const auto rgb=grasslight::ShadePrepared(grasslight::PrepareMaterial(base,heights[vertex],0.86f),preparedLight,terms);
                for(unsigned channel=0;channel<3;++channel) {
                    const float error=std::abs(oldRgb[channel]-rgb[channel]); maxColor=std::max(maxColor,error);
                    const int byteError=std::abs(int(grasslight098::Byte(oldRgb[channel]))-int(grasslight::Byte(rgb[channel])));
                    maxByte=std::max(maxByte,byteError);
                    Check(std::isfinite(error) && error <= 1.0f && byteError <= 1,"0.9.9 cor vs referencia <= 1/255 por canal");
                }
            }
        }
    }
    // Comprimento zero e meia-volta exercitam os ramos defensivos da rotacao.
    for (const grass::Blade shape : {grass::Blade{{},{0,0,0}},grass::Blade{{},{1,0,0}}}) {
        const grassv::BladeVertex meta{shape,{1,2,3},0.5f};
        Check(Near(grassref098::DeformBladeVertex(meta,{-2,0}),grassv::DeformBladeVertex(meta,{-2,0})),"rotacao degenerada e meia-volta equivalentes");
    }
    std::printf("Equivalencia 0.9.8 -> 0.9.10 (repouso preparado): 7 cenarios, max_pos=%.9g max_rgb_255=%.9g max_byte=%d\n",
                double(maxPosition),double(maxColor),maxByte);
}

void TestRounding010() {
    const auto compare = [](float value) {
        const double rounded = std::round(double(value));
        std::int32_t out32 = 0;
        const bool valid32 = std::isfinite(rounded) && rounded >= double(INT32_MIN) && rounded <= double(INT32_MAX);
        Check(grassmesh::RoundCoordinate(value, out32) == valid32 &&
              (!valid32 || out32 == static_cast<std::int32_t>(rounded)), "0.9.10 arredondamento s32 vs std::round");
        std::int16_t out16 = 0;
        const bool valid16 = std::isfinite(rounded) && rounded >= double(INT16_MIN) && rounded <= double(INT16_MAX);
        Check(grassmesh::RoundCoordinate(value, out16) == valid16 &&
              (!valid16 || out16 == static_cast<std::int16_t>(rounded)), "0.9.10 arredondamento s16 vs std::round");
    };
    for (std::uint32_t i = 0; i < 131072u; ++i) compare(std::bit_cast<float>(grassv::Mix(i)));
    for (float value : {0.0f, -0.0f, 0.5f, -0.5f, 32767.5f, -32768.5f, 2147483648.0f, -2147483648.0f,
                        std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
        compare(value); compare(std::nextafter(value, 0.0f)); compare(std::nextafter(value, 1.0e30f));
    }
    for (const grass::Blade shape : {grass::Blade{{},{0,0,0}},grass::Blade{{},{1,0,0}}}) {
        const grassv::BladeVertex meta{shape,{1,2,3},0.5f};
        const auto prepared = grassv::PrepareBlade(grassv::PrepareBladeRest(shape), {-2,0});
        Check(Near(grassv::DeformBladeVertex(meta,{-2,0}),grassv::DeformPreparedVertex(meta,prepared)),
              "0.9.10 repouso preparado: comprimento zero e meia-volta");
    }
}

int main() {
    TestRounding010();
    TestEquivalence099();
    TestProfile();
    TestDrift();
    TestGrassLight();
    PrintLightReference();
    TestCut();
    TestMeshBatches();
    TestSceneWind();
    TestWindClock();
#ifdef GRASS_WIND_HOST_PARITY
    TestWindHostParity();
#endif
    TestBendAdapter();
    Check(grassv::MAX_CACHED_CHUNKS >= 25, "cache comporta a vizinhanca 5x5");
    Check(grassv::MAX_PLANTS_PER_CHUNK == grassv::PRESETS[3].plantsPerChunk, "ultra respeita o teto estatico");
    Check(grassv::ChunkCoordinate(191.99f) == 0 && grassv::ChunkCoordinate(192.0f) == 1,
          "borda positiva de chunk");
    Check(grassv::ChunkCoordinate(-0.01f) == -1 && grassv::ChunkCoordinate(-192.0f) == -1,
          "borda negativa usa floor");

    const auto a = grassv::MakeCandidate(81, -4, 6, 11);
    const auto b = grassv::MakeCandidate(81, -4, 6, 11);
    Check(Same(a, b), "geracao deterministica");
    Check(!Same(a, grassv::MakeCandidate(81, -4, 6, 12)), "indice local muda candidato");
    Check(a.worldX >= grassv::ChunkOrigin(-4) + grassv::SCATTER_MARGIN &&
          a.worldX < grassv::ChunkOrigin(-3) - grassv::SCATTER_MARGIN,
          "candidato fica no chunk");

    Check(grassv::ClassifyMask(500.0f, 0.0f, 0) == grassv::MaskDecision::Path,
          "estrada leste-oeste preservada");
    Check(grassv::ClassifyMask(0.0f, 500.0f, 0) == grassv::MaskDecision::Path,
          "estrada norte-sul preservada");
    Check(grassv::ClassifyMask(-150.0f, 60.0f, 0) == grassv::MaskDecision::Structure,
          "entorno central preservado");
    Check(grassv::ClassifyMask(600.0f, 420.0f, 0) == grassv::MaskDecision::Allowed,
          "campo fora dos corredores permitido");
    Check(grassv::ClassifyMask(2600.0f, 900.0f, 255) == grassv::MaskDecision::SparseDensity,
          "borda do campo esparsa");
    Check(grassv::ClassifyMask(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0) ==
              grassv::MaskDecision::InvalidCoordinate,
          "mascara recusa NaN");

    Check(grassv::ClassifySurface(true, 0.70f, false, grassv::SCENE_BG_ID) ==
              grassv::SurfaceDecision::Eligible,
          "piso estatico no limite aceito");
    Check(grassv::ClassifySurface(true, 1.0f, true, grassv::SCENE_BG_ID) ==
              grassv::SurfaceDecision::Submerged,
          "agua recusada");
    Check(grassv::ClassifySurface(true, 1.0f, false, 4) == grassv::SurfaceDecision::DynamicSurface,
          "estrutura dinamica recusada");
    Check(grassv::ClassifySurface(true, 0.69f, false, grassv::SCENE_BG_ID) ==
              grassv::SurfaceDecision::TooSteep,
          "parede e encosta ingreme recusadas");

    const auto& high = grassv::PRESETS[2];
    Check(grassv::SelectLod(high.lodNear - 100.0f, 1, high) == 0, "LOD aproxima com histerese");
    Check(grassv::SelectLod(high.lodNear + 10.0f, 0, high) == 0, "LOD0 nao oscila na borda");
    Check(grassv::SelectLod(high.lodFar + 100.0f, 1, high) == 2, "LOD afasta com histerese");
    Check(grassv::SelectLod(high.lodFar - 10.0f, 2, high) == 2, "LOD2 nao oscila na borda");

    // 0.9.11: troca sem salto e material do chão.
    Check(grassv::ClassifyMask(500.0f, 0.0f, 0, false) == grassv::MaskDecision::Allowed,
          "segmento reto ignorado quando o material decide");
    Check(grassv::ClassifyMask(-150.0f, 60.0f, 0, false) == grassv::MaskDecision::Structure,
          "estruturas continuam sem o segmento reto");
    Check(grassv::GrassMaterial(8) && grassv::GrassMaterial(6) && !grassv::GrassMaterial(0) &&
              !grassv::GrassMaterial(2) && !grassv::GrassMaterial(10) &&
              !grassv::GrassMaterial(grassv::UNKNOWN_FLOOR_MATERIAL),
          "grama so em grama e capim alto");
    Check(grassv::EdgeScale(0) == 1.0f && std::fabs(grassv::EdgeScale(4) - 0.45f) < 1e-6f &&
              grassv::EdgeScale(9) == grassv::EdgeScale(4),
          "borda do gramado encolhe ate 0,45");
    Check(grassv::SeamlessLod(grassv::NearFadeEnd(high) - 1.0f, high) == 0 &&
              grassv::SeamlessLod(grassv::NearFadeEnd(high), high) == 1 &&
              grassv::SeamlessLod(grassv::FarFadeEnd(high), high) == 2 &&
              grassv::SeamlessLod(std::numeric_limits<float>::quiet_NaN(), high) == 2,
          "LOD pela borda mais proxima do chunk");
    {
        // Toda lâmina que a malha seguinte não tem está em zero onde o chunk pode trocar.
        bool seamless = true;
        for (const auto& preset : grassv::PRESETS) {
            seamless = seamless && grassv::BladeFade(grassv::FADE_NEAR, grassv::NearFadeEnd(preset), preset) == 0.0f &&
                       grassv::BladeFade(grassv::FADE_FAR, grassv::FarFadeEnd(preset), preset) == 0.0f &&
                       grassv::BladeFade(grassv::FADE_KEEP, 1.0e6f, preset) == 1.0f &&
                       grassv::BladeFade(grassv::FADE_NEAR, 0.0f, preset) == 1.0f &&
                       grassv::ExtraGrowth(preset.coveragePlantsPerCell, preset.activeRadius * grassv::CHUNK_SIZE,
                                           preset) == 0.0f &&
                       grassv::ExtraGrowth(preset.coveragePlantsPerCell - 1u, 1.0e6f, preset) == 1.0f &&
                       grassv::ExtraGrowth(preset.coveragePlantsPerCell, 0.0f, preset) == 1.0f;
        }
        Check(seamless, "laminas e plantas extras zeram antes de cada troca");
        // A janela de detalhe sempre contém o disco de activeRadius * CHUNK_SIZE em volta do jogador.
        bool inside = true;
        for (const float offset : {0.0f, 1.0f, 95.5f, 191.9f}) {
            const float player = 384.0f * 3.0f + offset;
            const int32_t anchor = grassv::ChunkCoordinate(player);
            const float left = grassv::ChunkOrigin(anchor - high.activeRadius);
            const float right = grassv::ChunkOrigin(anchor + high.activeRadius + 1);
            inside = inside && player - left >= high.activeRadius * grassv::CHUNK_SIZE &&
                     right - player >= high.activeRadius * grassv::CHUNK_SIZE;
        }
        Check(inside, "plantas extras somem dentro da janela");
        Check(grassv::ChunkNearestDistance(0, 0, 96.0f, 96.0f) == 0.0f &&
                  grassv::ChunkNearestDistance(0, 0, -100.0f, 96.0f) == 100.0f &&
                  std::fabs(grassv::ChunkNearestDistance(0, 0, 192.0f + 30.0f, -40.0f) - 50.0f) < 1e-4f,
              "distancia ao quadrado do chunk");
    }
    Check(grassv::VisibleChunk(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 100.0f, 60.0f, 1000.0f, true),
          "chunk diante da camera visivel");
    Check(!grassv::VisibleChunk(0.0f, -400.0f, 0.0f, 0.0f, 0.0f, 100.0f, 60.0f, 1000.0f, true),
          "chunk atras da camera cortado");
    Check(!grassv::VisibleChunk(0.0f, 1200.0f, 0.0f, 0.0f, 0.0f, 100.0f, 60.0f, 1000.0f, true),
          "distancia maxima corta chunk");

    const auto windA = grassv::ComputeWind(12.0f, 0.0f, 0.0f, 91, 1.0f);
    const auto windB = grassv::ComputeWind(12.0f, 0.0f, 0.0f, 91, 1.0f);
    const auto nearby = grassv::ComputeWind(12.0f, 1.0f, 1.0f, 91, 1.0f);
    const auto distant = grassv::ComputeWind(12.0f, 150.0f, 150.0f, 91, 1.0f);
    Check(windA.x == windB.x && windA.z == windB.z, "vento deterministico por posicao, fase e tempo");
    Check(std::abs(windA.x - nearby.x) < 0.03f && std::abs(windA.x - distant.x) > 0.2f,
          "rajada varia suavemente no espaco");
    Check(Near(grassv::OffsetRoot({10, 20, 30}, {-0.6f, 0.8f, 0}, 4, 2), {14, 23, 32}),
          "laminas vizinhas continuam apoiadas na inclinacao do terreno");
    const auto sunset = grassv::UnitDirection({-119, 16, 3});
    Check(grassv::SunsetBacklight(sunset, {-100, 0, 0}) > 0.6f &&
          grassv::SunsetBacklight(sunset, {100, 0, 0}) == 0.0f,
          "contraluz do por do sol acompanha a direcao da camera");
    Check(grassv::SunsetBacklight({0, 1, 0}, {0, 1, 0}) == 0.0f &&
          grassv::SunsetBacklight(grassv::UnitDirection({-119, -30, 0}), {-100, 0, 0}) == 0.0f,
          "brilho de contraluz ausente sob sol alto e a noite");
    Check(grassv::CoverageTileCoordinate(-0.1f) == -1 && grassv::CoverageTileCoordinate(384.0f) == 1,
          "tiles distantes se alinham aos chunks em coordenadas negativas");
    bool seen[grassv::COVERAGE_CACHE_TILES]{};
    bool unique = true;
    for (int z = -14; z < -14 + grassv::COVERAGE_CACHE_SIDE; ++z) {
        for (int x = -27; x < -27 + grassv::COVERAGE_CACHE_SIDE; ++x) {
            const int index = grassv::CoverageTileSlot(x, z);
            unique = unique && !seen[index];
            seen[index] = true;
        }
    }
    Check(unique, "janela distante cabe no cache sem colidir em torno de origem negativa");
    Check(grassv::CoverageFade(1000.0f, 2000.0f) == 1.0f &&
          grassv::CoverageFade(1950.0f, 2000.0f) < 0.12f &&
          grassv::CoverageFade(2000.0f, 2000.0f) == 0.0f,
          "cobertura diminui gradualmente no limite do alcance");
    Check(grassv::KeepCoveragePlant(500.0f, 2000.0f, 250) &&
          !grassv::KeepCoveragePlant(1950.0f, 2000.0f, 250),
          "densidade distante cai com amostragem deterministica");
    Check(grassv::VisibleChunk(0, 2140, 0, 0, 0, 100, 60, 2000, true, grassv::COVERAGE_TILE_BOUND) &&
          !grassv::VisibleChunk(0, 2400, 0, 0, 0, 100, 60, 2000, true, grassv::COVERAGE_TILE_BOUND),
          "culling de tiles conserva bordas que entram no alcance");
    Check(grassv::VisibleChunk(400, 300, 0, 0, 0, 100, 60, 2000, true, grassv::COVERAGE_TILE_BOUND) &&
          !grassv::VisibleChunk(400, 300, 0, 0, 0, 100, 60, 2000, true),
          "borda lateral pode permanecer visivel quando o centro sai do cone");
    Check(grassv::KeepCoverageSideBlade(700.0f, 255) &&
          grassv::KeepCoverageSideBlade(1225.0f, 64) &&
          !grassv::KeepCoverageSideBlade(1225.0f, 192) &&
          !grassv::KeepCoverageSideBlade(1650.0f, 0),
          "folhas secundarias somem aos poucos antes do fundo");
    Check(grassv::IsDrawbridgeStone(205.0f, 40.0f, 1110.0f) &&
          grassv::IsDrawbridgeStone(-205.0f, 40.0f, 1110.0f) &&
          grassv::IsDrawbridgeStone(140.0f, 1.0f, 1140.0f) &&
          grassv::IsDrawbridgeStone(140.0f, -20.0f, 1070.0f) &&
          grassv::IsDrawbridgeStone(110.0f, 1.0f, 500.0f) &&
          grassv::IsDrawbridgeStone(110.0f, 0.0f, 620.0f) &&
          grassv::IsDrawbridgeStone(500.0f, 0.0f, 0.0f),
          "mascara exclui muretas e tabuleiro de pedra");
    Check(!grassv::IsDrawbridgeStone(140.0f, 0.0f, 1140.0f) &&
          !grassv::IsDrawbridgeStone(240.0f, 40.0f, 1110.0f) &&
          !grassv::IsDrawbridgeStone(110.0f, 0.0f, 660.0f) &&
          !grassv::IsDrawbridgeStone(110.0f, 1.0f, 620.0f) &&
          !grassv::IsDrawbridgeStone(545.0f, 0.0f, 0.0f),
          "pedra nao mascara gramado com altura ou posicao diferente");
    Check(grassv::ContactOpacity(100.0f) == 1.0f &&
          Near({grassv::ContactOpacity(292.5f), 0, 0}, {0.5f, 0, 0}) &&
          grassv::ContactOpacity(375.0f) == 0.0f,
          "sombra de contato desaparece suavemente na distancia");
    Check(grassv::IsFlower(0, 0) && !grassv::IsFlower(255, 3), "flores formam subconjunto deterministico");

    Check(grassv::PresetIndex("low") == 0 && grassv::PresetIndex("ultra") == 3 &&
              grassv::PresetIndex("invalido") == -1,
          "presets tem nomes estaveis");
    Check(grassv::InActiveRadius(2, -2, 0, 0, 2) && !grassv::InActiveRadius(3, 0, 0, 0, 2),
          "janela de cache usa distancia Chebyshev");
    Check(grassv::IsGameplayState(0, 0) && !grassv::IsGameplayState(1, 0),
          "tela titulo nao e confundida com gameplay");
    Check(!grassv::IsGameplayState(0, 0xFF), "gameplay exige save carregado");

    // 0.9.12: máscara das estradas. Os vetores vêm do exportador (mesma regra, em float64 no Python).
    {
        int mismatches = 0;
        int roads = 0;
        for (const auto& vector : ROAD_VECTORS) {
            const int got = static_cast<int>(grassv::roads::Sample(vector.x, vector.y, vector.z));
            if (got != vector.expected) {
                ++mismatches;
                std::printf("estrada: (%.2f, %.2f, %.2f) esperado %d obtido %d\n", vector.x, vector.y, vector.z,
                            vector.expected, got);
            }
            if (vector.expected == 2) ++roads;
        }
        Check(mismatches == 0 && roads >= 50, "mascara das estradas bate com o exportador");
    }
    Check(grassv::roads::Sample(50000.0f, 0.0f, 50000.0f) == grassv::roads::RoadSample::Unknown &&
              grassv::roads::Sample(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f) ==
                  grassv::roads::RoadSample::Unknown,
          "fora das capturas a estrada e desconhecida");
    {
        grassv::roads::EdgeCount clear;
        clear.center = grassv::roads::RoadSample::Grass;
        grassv::roads::EdgeCount corner = clear;
        corner.nearRoad = 2;
        corner.farRoad = 3;
        grassv::roads::EdgeCount sliver = clear;
        sliver.nearRoad = 3;
        Check(grassv::roads::EdgeScale(clear) == 1.0f && !grassv::roads::EdgeRejects(clear) &&
                  Near({grassv::roads::EdgeScale(corner), 0, 0}, {0.51f, 0, 0}) &&
                  !grassv::roads::EdgeRejects(corner) && grassv::roads::EdgeRejects(sliver),
              "beira da estrada afina e tira a grama entre faixas");
    }
    {
        // Os pixels do HUD e das bordas nunca são lidos.
        Check(!grassv::roads::PixelValid(5, 500) && !grassv::roads::PixelValid(100, 100) &&
                  !grassv::roads::PixelValid(1300, 100) && !grassv::roads::PixelValid(1600, 900) &&
                  grassv::roads::PixelValid(960, 500) && grassv::roads::PixelValid(300, 100),
              "HUD e bordas da captura ficam fora da mascara");
    }

    std::printf("GRASS-004-008 / R029-R050-R054 0.9.12 core tests: %d/%d\n", passed, passed + failed);
    return failed == 0 ? 0 : 1;
}
