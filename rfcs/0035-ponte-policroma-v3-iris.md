# RFC 0035 — Ponte Policroma V3 para o pipeline Iris

Status: rascunho em 15/11/2026 (GFX-UNIFY-001 / SHADERPACK-001, Policroma 0.7.0). O mantenedor pediu a mudança
de contrato ("eu quero o iris", 14/11). Implementação local sem commit no host GFX-UNIFY-001 e no Policroma.

## Motivação

O Policroma 0.6.2 traduz os programas `composite*` e `final` de packs Iris para HLSL e os entrega pela ponte V2.
A ponte V2 e o manifesto v2 limitam o que um pack Iris real consegue rodar:

| Limite da V2 | O que o Iris espera |
|---|---|
| 8 passes | `deferred*` e `composite*` vão de 0 a 99, mais `final` |
| 4 texturas por passe | o Complementary lê de 6 a 10 por programa |
| 1 alvo por passe | `DRAWBUFFERS:013` escreve três alvos de uma vez |
| `ps_4_0` | `textureGather` com componente pede SM 5 |
| câmera e cena atuais | `gbufferPrevious*`, `previousCameraPosition`, `fogColor`, `frameTime` |
| sem `noisetex` | textura de ruído 256×256 que o pack amostra em repetição |
| buffer não escrito é recusado | no Iris ele começa limpo (zero) |

Os `gbuffers_*` (substituir o desenho do mundo) e os mapas de sombra no formato Iris ficam fora desta RFC.

## Contrato

### Export novo

A V1 e a V2 continuam iguais. O host passa a exportar também:

```c
enum {
    PolicromaV3MaxPasses = 16,
    PolicromaV3MaxInputs = 16,
    PolicromaV3MaxOutputs = 8,
    PolicromaSceneNoiseInput = -7,
    PolicromaZeroInput = -8,
    PolicromaOneInput = -9,
    PolicromaPackTextureInput = -10, // -10..-15: "texture:nome", na ordem de "textures"
    PolicromaV3MaxTextures = 6,
};
enum : uint32_t {
    PolicromaFeatureShaderModel5 = 1u, // "shaderModel": 5 (exige nível de recurso 11_0 na ativação)
    PolicromaFeatureIrisConstants = 2u, // cbuffer LinkSpanIris em b10
    PolicromaFeaturePackTextures = 4u, // "textures" no manifesto e o sampler s1 com repetição
    PolicromaFeatureProviderParameters = 8u, // setParameters e o vetor 11 do LinkSpanIris
};
struct PolicromaBridgeV3 {
    uint32_t size;
    uint32_t (*appDirectory)(char* output, uint32_t capacity);
    bool (*activate)(const PolicromaProgram* program, PolicromaText manifest, char* error, uint32_t capacity);
    void (*off)();
    uint32_t maxPasses, maxInputs, maxOutputs, features;
    void (*setParameters)(const float* values, uint32_t count); // PolicromaFeatureProviderParameters
};
const PolicromaBridgeV3* LinkSpan_GetPolicromaBridgeV3(void);
```

`setParameters` foi acrescentado no fim da struct. O provider aceita uma V3 com `size` até
`offsetof(PolicromaBridgeV3, setParameters)` (host 0.7.0/0.7.1) e só chama o ponteiro com a feature 8 e `size`
que o cubra. O host guarda até 4 valores (o resto é ignorado; um valor não finito vira 0) e os copia para o vetor
11 do `LinkSpanIris` a cada quadro, sem reativar o pack. Pode ser chamado antes, durante ou depois de `activate`,
de qualquer thread; os valores sobrevivem a `off` e à troca de pack.

`activate` da V3 aceita manifestos v2 e v3. A V2 continua recusando a versão 3, então um provider novo num host
antigo recebe um erro claro em vez de um grafo truncado. `PolicromaPass.inputs[4]` não muda: com manifesto, as
entradas vêm do JSON.

Limites da V3: 16 passes, 16 entradas, 8 saídas, HLSL de até 1 MiB por passe (pixel e vértice), até 64 includes e
manifesto de até 128 KiB.

### Manifesto versão 3

Tudo o que vale na versão 2, mais:

- `"shaderModel": 4 | 5` no topo. O padrão é 4. Com 5 o host compila `ps_5_0`.
- `"outputs": 1..8` por passe. O padrão é 1. O passe final e o passe com `"fog": "over"` têm uma saída.
  `size`, `divisor` e `persistent` valem para todas as saídas do passe.
- Até 16 entradas por passe, nos registradores `t0..t15`.
- Nomes de entrada novos:
  - `"nome#k"` é a saída `k` do passe `nome`. `"nome"` continua sendo a saída 0.
  - `"history:nome#k"` é a saída `k` do quadro anterior.
  - `"scene.noise"` é uma textura 256×256 RGBA8 de ruído branco fixo, gerada pelo host.
  - `"zero"` liga um SRV nulo, que lê `(0, 0, 0, 0)`.
  - `"one"` é uma textura 1×1 RGBA32F que lê `(1, 1, 1, 1)`.
- `"vertex": "caminho"` por passe: o vertex shader do passe, entregue como include (HLSL `main(uint id :
  SV_VertexID)`, desenhado como um triângulo de tela cheia de 3 vértices). Não vale no passe com `"fog": "over"`.
  O host compila `vs_4_0`/`vs_5_0` e exige que cada entrada do pixel shader saia do vertex shader no mesmo
  registrador, semântica, tipo e máscara. O vertex shader lê as mesmas entradas, `s0`, `s1`, `b0`, `b1` e `b10`.
- `"textures": [{"name", "file", "flip"?}]` no topo (feature `PolicromaFeaturePackTextures`): até 6 texturas
  próprias do pack. `file` é um include que traz a imagem (PNG; o host decodifica com o stb_image para RGBA8
  imutável, até 2048×2048, um mip). `name` usa `[a-z0-9_.-]`, até 64 caracteres, e não se repete. Com
  `"flip": true` o host grava a última linha do arquivo no topo do recurso (origem embaixo, como o OpenGL sobe
  uma imagem do Minecraft); o padrão é `false`. Os passes leem a textura pela entrada `"texture:nome"`. Um passe
  não pode se chamar `texture:…`.

### Registradores

| Registrador | Conteúdo |
|---|---|
| `t0..t15` | entradas do manifesto |
| `t4` | `LinkSpanWaterRippleField`, só se o passe não declarar entrada no slot 4 |
| `t5..t7` | `LinkSpanTemporal*` (pelo nome), só se o passe não declarar entrada nesses slots; com outro nome são entradas comuns |
| `s0` | linear, borda presa (como na V2) |
| `s1` | linear, repetição (`PolicromaFeaturePackTextures`); salvo e restaurado pelo host como o `s0` |
| `b10` | `LinkSpanIris`, `float4[12]` (o shader pode declarar só os primeiros 10, 11 ou 12 vetores) |

Um passe que declara entrada num slot ocupado por um recurso do host é recusado na ativação.

`LinkSpanIris` (b10):

| Vetor | Conteúdo |
|---|---|
| 0–3 | projeção do quadro anterior, já com o ajuste de aspecto da tela |
| 4–7 | view do quadro anterior |
| 8 | cor da névoa (rgb, 0..1) e início da névoa em unidades do jogo (w) |
| 9 | x: 1 se o quadro anterior vale; y: duração do quadro em segundos (0..0,25); z: ajuste de aspecto do quadro atual (multiplica a linha x da projeção de b0); w: fim da névoa |
| 10 | x: quadros desenhados desde a ativação, módulo 720720; y: segundos de relógio de render, módulo 3600; zw: 0 |
| 11 | parâmetros do provider (`setParameters`), 0 quando não enviados; o Policroma usa x = `cloudHeight` |

O host aceita um `LinkSpanIris` de 10, 11 ou 12 vetores: os packs compilados para o host 0.7.0/0.7.1 continuam
válidos.

O relógio do vetor 10 anda a cada quadro desenhado, também com o jogo pausado ou com a hora congelada: o
`frameCounter` e o `frameTimeCounter` do Iris vêm dele, e o jitter do TAA e o ruído temporal das nuvens deixam
de repetir o mesmo padrão a cada quadro.

O quadro anterior não vale na primeira ativação, ao trocar de cena ou depois de uma pausa de mais de 0,25 s.

## Comportamento em OoT

Só no Shipwright com DirectX 11. O Policroma 0.7.0 usa a V3 quando ela existe:

- roda `deferred`..`deferred15`, `composite`..`composite15` e `final`, até 16 programas;
- traduz `DRAWBUFFERS` e `RENDERTARGETS` com várias saídas;
- roda o `.vsh` de cada programa (atributos e matrizes de compatibilidade de um passe composite, varyings `flat`);
- lê até 16 texturas por programa, `noisetex` com repetição, `shadowtex*`/`shadowcolor*` como `one` (sem mapa de
  sombra: tudo iluminado) e buffers não escritos como zero;
- buffers com `const bool colortexNClear = false;` lidos antes de serem escritos no quadro vêm do quadro anterior
  (`history:` do último escritor, que vira `persistent`), como o TAA do Complementary pede;
- expõe `gbufferPreviousProjection`, `gbufferPreviousModelView`, `previousCameraPosition`, `sunPosition`,
  `moonPosition`, `shadowLightPosition`, `upPosition`, `sunAngle`, `shadowAngle`, `fogColor`, `skyColor`,
  `fogStart`, `fogEnd`, `frameTime`, `isEyeInWater` e `eyeAltitude`;
- aceita `textureGather` (SM 5);
- 0.7.1, com `PolicromaFeaturePackTextures`: lê do `shaders.properties` o `texture.noise` e o
  `texture.<deferred|composite>.<buffer>` (PNG do próprio pack; `composite` vale também para o `final`), manda o
  arquivo como include com `"flip": true` e troca o sampler daquele buffer (ou o `noisetex`) por `texture:nome`.
  O `.mcmeta` com `"clamp": true` amostra com `s0`; sem ele, com `s1`. `noisetex` sempre repete pelo `s1`.
  Estágios `gbuffers`, `shadow`, `prepare` e `begin`, locais `minecraft:…` e texturas cruas (`.dat`) ficam de
  fora. Sem a feature, `noisetex` segue em `scene.noise` com `fract`.
- 0.7.2: traduz os uniforms próprios do `shaders.properties` (`uniform.<tipo>.<nome> = expr` e `variable.…`) para
  GLSL no cabeçalho do programa: aritmética, comparações, `if(…)` encadeado, `in`, `between`, `equals`, `frac`,
  `signum`, `fmod`, `atan2`, `torad`/`todeg`, `round`, `clamp`, `min`/`max`, `pow`, `exp`, `log`, `sqrt` e as
  funções trigonométricas. `smooth(…)` vira o valor alvo (sem estado), `random()` vira 0,5, identificador
  desconhecido vira 0 e `biome`/`biome_category` viram -1. Com isso o `eyeBrightnessM` do Complementary deixa
  de ser 0 (antes a cena inteira era tratada como caverna) e o `framemod8` anda com o relógio do vetor 10.
- 0.7.2, com `PolicromaFeatureProviderParameters`: `cloudHeight` lê o vetor 11 (x). O menu do Policroma tem o
  controle "Altura das nuvens" (-1000..8000, padrão 3000, unidades do OoT), aplicado no quadro seguinte. Sem a
  feature, `cloudHeight` é a constante do valor no momento da ativação e o menu avisa que a mudança vale ao
  recarregar o pack.

Uniforms de conceitos que o OoT não tem (`rainStrength`, `wetness`, `nightVision`, `blindness`, `moonPhase`,
`heldItemId`, `eyeBrightness` …) recebem valores neutros fixos, documentados no README do Policroma.

Sem a V3, o Policroma mantém o comportamento 0.6.2 e diz no erro que o pack pede um host mais novo.

## Comportamento em MM

Não se aplica. O 2Ship não tem a ponte Policroma.

## Erros

Todos chegam ao menu do Policroma pela mensagem de `activate`, e o passe anterior continua ativo.

- Manifesto v3 na V2: "Manifesto v2 incompatível."
- Mais de 16 passes, 8 entradas ou 8 saídas: "Manifesto ou número de passes fora do limite." ou "Entradas inválidas."
- Saída inexistente (`nome#k` com `k` ≥ `outputs`) ou passe futuro: "Dependência ausente, futura ou não persistente."
- `shaderModel` 5 num dispositivo abaixo de 11_0: "Este pack pede Shader Model 5 (DirectX 11.0)."
- Entrada declarada em slot de recurso do host: "Assinatura ou recursos fora do contrato do passe: arquivo".
- `textures` fora do v3, vazio ou com mais de 6: "textures exige manifesto v3 com 1 a 6 texturas."
- Nome inválido, repetido ou arquivo fora dos includes: "Textura do pack inválida ou ausente nos includes: nome".
- `flip` não booleano: "flip da textura do pack deve ser booleano: nome".
- Imagem ilegível ou acima de 2048×2048: "Textura do pack ilegível ou maior que 2048x2048: arquivo".

## Compatibilidade

Aditiva. V1, V2 e o manifesto v2 mantêm layout e semântica. Os packs HLSL atuais não mudam de registrador. O
limite de 8 passes, 4 entradas e 1 saída continua valendo para manifestos v2.

## Segurança

Nenhuma entrada nova vem do disco: o provider continua entregando textos já lidos. Os limites novos são fixos e
checados antes de qualquer alocação de GPU. As texturas do pack chegam como bytes de include (até 1 MiB cada,
dentro do limite de 64 includes); o host as decodifica uma vez, na ativação, com o stb_image que o
libultraship já usa, recusa dimensões acima de 2048×2048 e não guarda os bytes depois de criar o recurso. A memória dos alvos intermediários conta todas as saídas e históricos
e tem teto em `gDeveloperTools.PackTargetBudget` (MB, padrão 512, faixa 64..4096); acima dele o pack não roda
naquele tamanho de tela e o log diz quanto foi pedido. O teto era 256 MiB: o Complementary com histórico pede
~360 MB em 1920×1009.

## Testes

- `policroma_iris_tests` (WARP): MRT com três saídas lidas por um passe seguinte, 8 entradas, `zero`, `noisetex`
  com repetição, `textureGather` na orientação OpenGL, `gbufferPrevious*` pelo `LinkSpanIris`.
- Parser do manifesto: v3 recusado na V2, `nome#k` fora do intervalo, saída múltipla no passe final.
- Vertex shader do pack: varyings `flat` (inclusive `int`), `ftransform`/`gl_MultiTexCoord0` na orientação OpenGL,
  textura lida no vértice, varying não escrito lê zero, atributos do núcleo (`vaPosition`, `vaUV0`) e a V2 ignorando o
  `.vsh`.
- 11 texturas com `LinkSpanCamera`, `LinkSpanScene` e `LinkSpanIris` (bindings GLSL 8..10 compartilhados).
- Histórico: `colortex2Clear = false` acumula em 3 quadros; buffer limpo lê zero.
- Em jogo (15/11, host 8FA6E8F1): KokiriUnboundFull (v2) sem mudança visual; Complementary Unbound r5.9.3 com 9
  programas (deferred1, composite..composite7, final), `.vsh`, MRT, 11 texturas e TAA com histórico aplicado em
  1920×1009.
- Texturas do pack (0.7.1): parser do `shaders.properties` (última declaração vence, `gbuffers`, `minecraft:` e
  `.dat` ignorados), `.mcmeta` `clamp`, manifesto (v2 recusado, arquivo ausente, `flip` não booleano, nome
  inválido, `texture:` sem declaração), PNG 4×4 no WARP na orientação do Iris (linha de cima em t = 0),
  costura filtrada pelo `s1` (média das colunas 3 e 0) e `clamp` com `s0`, o mesmo arquivo em dois estágios vira
  uma textura só.
- `policroma_iris_tests --pack` do Complementary: estabilidade 15→16 do `final` de 0,056 para 0,037 com o
  `noise.png` real.
- Em jogo (15/11, host B2F5F766, Policroma 0.7.1): Complementary aplicado em 1920×1009 sem erro; grão
  (laplaciano médio) nas nuvens de Kokiri de 36,3 (0.7.0) para ~4,0, vistas diferentes. Evidência em
  `logs/gfx-unify-001/policroma-v3-20261115/evidencia-071`.
- Parâmetros e uniforms (0.7.2): `cloudHeight` ao vivo pelo vetor 11 (2500 lido com o parâmetro) e constante sem
  a feature (900 da ativação); uniforms próprios (`if`, `in`, `smooth`, `%`, identificador desconhecido) no WARP;
  `LinkSpanIris` de 176 e de 192 bytes aceito.
- `policroma_iris_tests --pack` do Complementary com os uniforms: chão do `final` de 0,116 para 0,125,
  estabilidade 0,035.
- Em jogo (15/11, host 4E4481FB, Policroma 0.7.2): Complementary aplicado em 1920×1009 sem erro no log. Com
  `cloudHeight` 1400 a camada de nuvens corta a copa da Árvore Deku vista de Kokiri; com 3000 (padrão) passa
  acima. Evidência em `logs/gfx-unify-001/policroma-v3-20261115/evidencia-072`.

## Depreciação

Nenhuma. A V2 segue para packs Link-Span v2 e hosts antigos.
