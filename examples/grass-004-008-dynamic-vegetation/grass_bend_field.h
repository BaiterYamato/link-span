#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace grass {

struct Vec2 { float x{}, z{}; };
struct Vec3 { float x{}, y{}, z{}; };

// Segmento central em repouso: comprimento e inclinação explícitos, em unidades do mundo.
struct Blade { Vec3 root{}, tip{}; };

// Rotaciona uma haste rígida ao redor da raiz. Retorna o ponto em t=[0,1].
// Preserva |tip-root| e distâncias entre pontos da mesma haste (não só a altura Y).
// displacement é uma solicitação XZ na ponta, antes da normalização de comprimento.
// Para manter a malha, aplique a mesma rotação aos offsets laterais no adaptador.
[[nodiscard]] Vec3 ApplyToBlade(const Blade& base, float normalizedHeight, Vec2 displacement) noexcept;

struct BendConfig {
    std::size_t side{64};             // N amostras por eixo; [2,1024].
    float spacing{16.0f};             // Unidades do mundo entre amostras.
    float stepSeconds{1.0f / 120.0f};  // Step() sempre avança exatamente este tempo.
    float stiffness{36.0f};           // k/m, s^-2; massa normalizada m=1.
    float damping{6.0f};              // c/m, s^-1; zeta=0,5 (subcrítico).
    float maxDeflection{18.0f};       // Limite circular XZ, unidades do mundo.
    float maxSpeed{240.0f};           // Unidades/s; também limita impulsos acumulados.
    float maxAcceleration{4096.0f};   // Unidades/s^2; limita contato acumulado.
};

struct BendCell {
    Vec2 displacement{};
    Vec2 velocity{};
    Vec2 acceleration{}; // Contatos pendentes apenas para o próximo Step().
};

// Uma única alocação na construção (vector de N*N células; padrão: 96 KiB).
// Sem alocação em Reset/Follow/Push*/Step/Sample. Sem relógio, RNG ou estado global.
// Uso em uma única thread; mesma sequência + mesmo binário/FP => mesmo resultado.
class BendField {
public:
    explicit BendField(BendConfig config = {}); // invalid_argument para parâmetros inseguros.
    BendField(const BendField&) = delete;
    BendField& operator=(const BendField&) = delete;
    BendField(BendField&&) = delete;
    BendField& operator=(BendField&&) = delete;

    // Reinicia também a âncora. Coordenada inválida em Reset equivale a (0,0).
    void Reset(double playerX = 0.0, double playerZ = 0.0) noexcept;
    // Grade alinhada a múltiplos inteiros de spacing. Só limpa faixas recém-expostas.
    // Fora de +/-1e9 células, NaN ou infinito: ignora Follow/Sample/Push*.
    void Follow(double playerX, double playerZ) noexcept;

    // Projeção XZ de cápsula vertical: contato contínuo; enviar ANTES DE CADA Step.
    // Mesmo velocity=0 gera pressão para fora. Não varre o trajeto entre chamadas.
    void PushCapsule(Vec2 position, float radius, Vec2 velocity = {}) noexcept;
    // Impulsos únicos em velocidade (unidades/s). Ângulo TOTAL do setor, em radianos,
    // (0,2*pi]; direção normalizada internamente; força >=0. Centro do arco excluído.
    void PushArc(Vec2 origin, Vec2 direction, float radius, float angle, float force) noexcept;
    void PushRadial(Vec2 origin, float radius, float force) noexcept;

    // v += (a-k*x-c*v)*h; x += v*h. Consome e zera contatos pendentes.
    // Estabilidade linear exigida: k*h*h+2*c*h < 4. Padrão: 0,1025.
    // Saturação circular remove velocidade para fora; sem clamp independente dos eixos.
    // Custo: O(N*N) por passo, sem vizinhança, sem difusão espacial.
    void Step() noexcept;
    // Quatro amostras, O(1). Fora do retângulo fechado retorna zero.
    // Na borda retorna o valor da amostra; o adaptador pode aplicar fade de cobertura.
    [[nodiscard]] Vec2 Sample(double x, double z) const noexcept;

    [[nodiscard]] const BendConfig& Config() const noexcept { return config_; }
    [[nodiscard]] double WorldX(std::size_t x) const noexcept;
    [[nodiscard]] double WorldZ(std::size_t z) const noexcept;
    [[nodiscard]] const BendCell& Cell(std::size_t x, std::size_t z) const noexcept;

private:
    struct Bounds { std::size_t x0{}, z0{}, x1{}, z1{}; }; // Fim exclusivo.
    [[nodiscard]] Bounds EventBounds(Vec2 position, float radius) const noexcept;
    [[nodiscard]] std::size_t Index(std::size_t x, std::size_t z) const noexcept;
    void Impulse(BendCell& cell, Vec2 direction, float force) noexcept;
    BendConfig config_;
    std::vector<BendCell> cells_;
    std::int64_t originX_{}, originZ_{};
    std::size_t ringX_{}, ringZ_{};
};

} // namespace grass
