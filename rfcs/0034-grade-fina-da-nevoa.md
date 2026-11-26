# RFC 0034 — Grade fina aninhada no serviço de névoa (`linkspan.oot.fog`)

Status: rascunho em 14/11/2026 (GFX-UNIFY-001, FogreMaster 0.29.4). Aguarda aprovação do mantenedor. Há um
protótipo local sem commit; ele não vale como contrato enquanto esta RFC não for aprovada.

## Motivação

O serviço aceita uma grade por quadro, uniforme, com no máximo 32×32 células (`LINKSPAN_OOT_FOG_MAX_SIDE`). O mod
tem de escolher entre alcance e resolução:

- Na vila Kokiri o mantenedor pediu névoa no campo todo. A grade de desenho ficou em 80 u por célula (2480 u de
  lado), com a simulação de fluido (25×25 a 40 u) entrando só perto do Link.
- O golpe de espada tem ~90 u de raio. A 80 u por célula ele ocupa duas células: o vão aparece, mas a borda
  empilhada e o giro que a simulação produz não chegam à tela. O pedido original é um buraco limpo com a borda
  enrolada, saído da simulação e não desenhado à mão.
- A simulação a 40 u também é grossa para isso. Um anel de 180 u de diâmetro pede umas oito células, isto é,
  ~20 u por célula.

Diminuir a célula da grade única devolve o problema anterior (névoa só num disco em volta do Link). O que falta é
o host aceitar duas resoluções no mesmo quadro.

## Proposta

Uma segunda grade opcional, pequena e fina, enviada junto com a grade atual. A grade atual passa a ser a "larga";
a nova é o "detalhe". Onde o detalhe cobre, o host usa a densidade e a velocidade dele; fora, as da larga; numa
faixa na borda do detalhe, mistura as duas.

### Contrato (aditivo, ABI compatível)

Novo bit de capacidade e de flag:

```c
/* The flow carries a finer grid nested inside the main one. */
#define LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID 1024u
```

Nova estrutura e novo ponteiro na cauda de `ShipOotFogFlowV2` (a struct já é versionada por `size`):

```c
typedef struct ShipOotFogDetailCellV1 {
    float density;                /* same unit as ShipOotFogCellV1.density */
    float velocity_x, velocity_z; /* u/s, used by the flow map */
} ShipOotFogDetailCellV1;

typedef struct ShipOotFogDetailV1 {
    uint32_t size;
    uint32_t width, depth;        /* 2..LINKSPAN_OOT_FOG_MAX_SIDE */
    float x_min, x_max, z_min, z_max;
    float blend;                  /* u: width of the band, inside the bounds, where it fades to the main grid */
    const ShipOotFogDetailCellV1* cells; /* row-major [z][x] */
} ShipOotFogDetailV1;

/* tail of ShipOotFogFlowV2 */
const ShipOotFogDetailV1* detail; /* read only with LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID */
```

Regras:

1. O detalhe só carrega densidade e velocidade. Chão, espessura, cor, extinção, faixa elevada e apoio superior
   continuam vindo da grade larga. Assim o detalhe não cria uma segunda fonte de verdade para o relevo.
2. Os limites do detalhe têm de estar dentro dos da grade larga. Fora disso o host devolve
   `SHIP_NATIVE_INVALID_ARGUMENT` e não desenha o quadro com detalhe.
3. `blend` maior que zero e menor que metade do menor lado. O peso do detalhe vai de 0 na borda a 1 a `blend`
   unidades para dentro, com curva suave.
4. O host copia as células, como já faz com a grade larga.
5. Host sem o bit em `features`: o mod não manda o ponteiro e o comportamento é o de hoje. Mod antigo num host
   novo: `size` menor que o deslocamento do campo, o host não lê.
6. Só vale com `LINKSPAN_OOT_FOG_FLOW_CPU_FIELD`. O campo na GPU (compute do host) não ganha detalhe nesta RFC.

### Host

- Uma textura a mais de 32×32 (RGBA float: densidade, velocidade X, velocidade Z, livre) e um bloco de
  constantes com os limites e o `blend`.
- No caminho compacto do `March()`: uma amostra extra por passo, só quando o ponto está dentro dos limites do
  detalhe. Densidade e velocidade passam a ser `lerp(larga, detalhe, peso)`. A altura do banco pela densidade, a
  compressão e o mapa de fluxo já existentes passam a enxergar a borda empilhada.
- Passos da marcha: dentro do detalhe o passo mínimo cai para a metade (o anel tem ~20 u de espessura), limitado
  ao trecho do raio que cruza os limites. Custo estimado: abaixo de 0,3 ms a meia resolução; medir com
  `PackGpuTimings`.
- Nada de virtual novo em `GfxRenderingAPI` nem mudança de layout de classe: o dado entra pelas estruturas que
  o envio de névoa já usa. (Uma virtual nova já quebrou TUs não recompiladas neste build.)
- Sem detalhe enviado, o shader segue o caminho atual sem amostra extra.

### Mod (FogreMaster)

- Na vila, a simulação passa de 40 u para 20 u por célula, com o lado de 25 para 32 (620 u em volta do Link). O
  custo da CPU sobe de 625 para 1024 células por tick.
- O detalhe é a própria grade da simulação. O que vai nele é o repouso filtrado mais o desvio simulado, a mesma
  conta que a 0.29.4 já faz para a grade larga.
- A grade larga continua a 80 u, só com o repouso (os bancos) e o chão.
- Parâmetros do golpe que hoje são dados em células (`ShallowBladeCells`, amortecimento por tick) precisam ser
  reavaliados a 20 u; os testes de giro e de vão medem isso.

## Alternativas descartadas

- **Grade única maior que 32×32.** Muda `FAST_FOG_GRID_SIDE`, o layout de classes do libultraship e o custo do
  envio em todas as cenas; resolve a resolução onde ninguém está olhando de perto.
- **Grade não uniforme.** O shader perde a amostragem bilinear direta da textura e o compute do host deixa de
  valer.
- **Afiar a borda no shader a partir da grade de 80 u.** Seria desenhar a borda à mão, que o mantenedor já
  rejeitou em 12/11.
- **Partículas para a borda.** As partículas da GPU seguem o campo de velocidade da mesma grade grossa.

## Riscos

- Costura entre as duas grades quando o Link anda: a faixa `blend` tem de ser mais larga que o passo de
  deslocamento do domínio (uma célula fina).
- Simulação a 20 u com o mesmo passo de tempo: a onda de gravidade (`ShallowWaveSpeed` 90 u/s) dá
  c·dt/Δx = 0,225 a 20 Hz, no limite do que o esquema aguenta. Pode pedir dois subpassos.
- O detalhe só ajuda quem está perto do Link. Golpes de inimigos longe continuam na grade larga.

## Critérios de aceite

1. Golpe dentro de um banco, visto de cima a 300 u: vão com borda mais densa que o banco em volta, visível como
   anel, e giro perceptível nos 2 s seguintes. Medido também pelo `stats` (`swirl`, `gap`, `rims`).
2. Andar em linha reta por 600 u: sem salto de densidade na borda do detalhe (quadros no mesmo tick de jogo).
3. Câmera livre girando e subindo: sem listras nem ondulação, como na 0.29.3.
4. Custo de GPU da névoa não sobe mais que 0,5 ms no p50 em relação ao exe `8B9C4FA2`.
5. Host sem o bit: o mod roda como a 0.29.4. Mod 0.29.4 no host novo: imagem idêntica.

## Resultado do protótipo local (14/11/2026)

Protótipo sem commit: exe `2CDD7A2F` e FogreMaster 0.30.0 (`EF4ADC5D`). Detalhe no handoff `GFX-UNIFY-001`,
seções de 14/11.

| Critério | Situação |
|---|---|
| 1. Anel e giro no golpe | Parcial, melhor desde 14/11 15:20: com a lâmina calibrada pela trajetória real da espada (`ShallowBladeCells` 3,4), o golpe em jogo dá `swirl` 50 u/s no pico e 21 u/s aos 2 s (antes ~5), e a névoa volta em fiapos curvos. Espiral nítida em quadro parado ainda não. Registro anterior: Buraco limpo de ~130–150 u; borda mais densa visível na câmera normal; na simulação a 40 u a borda chega a 0,94 contra repouso 0,60. Giro não confirmado: na sequência vista de cima (0,3 a 5,5 s) não há rotação, e aquele golpe registrou `swirl=0`. |
| 2. Andar sem salto na borda | Atendido em quadros parados: 600 u em linha reta, de (100,330) a (680,330), com captura a cada 200 u, sem emenda. Vídeo contínuo não feito. |
| 3. Sem listras com a câmera livre | Atendido em quadros parados: câmera livre a 12°, 35° e 4° (rasante), distâncias de 120 a 380 u, e rampa (-31,-80,820), sem listras. A névoa perto da câmera a 35° parece em degraus na imagem reduzida; ampliada, é lisa. |
| 4. Custo de GPU | Atendido na vista medida: march 2,2 ms e upscale 4,2–4,4 ms com e sem a grade fina (duas sessões seguidas). |
| 5. Compatibilidade | Atendido em uma vista: mod 0.29.4 no exe `2CDD7A2F` e mod 0.30.0 no exe `8B9C4FA2` carregam e desenham a névoa na rampa (-31,-80,820) com a mesma aparência. "Imagem idêntica" por pixel não foi medido. |

O que o protótipo ensinou e deve entrar na revisão do contrato:

- **Célula fechada na grade fina.** Zerar a densidade onde a simulação tem célula fechada abre buracos de borda
  serrilhada (40 u). A regra que funcionou: a grade fina leva o repouso nessas células e quem fecha é a máscara
  da grade principal. Vale deixar isso escrito como recomendação ao mod.
- **Teto de densidade 1,5 com o bit.** Proposta para o contrato: com `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`, o host
  aceita densidade em [0; 1,5] nas células da grade larga e da fina (1,5 é o limite que o shader já aplica).
  Sem o bit, `submit` e `submit_flow` seguem em [0, 1], e as faixas elevadas (`upper`) também. No protótipo
  (14/11 15:40, exe `00A0F4DE`), a simulação passou a guardar até 1,5. Na varredura com o golpe real, a borda
  num banco chega a 1,04–1,20. Com o teto 1,0 ela travava em 0,998 e perdia massa: 253,06 → 253,03 contra
  253,06 → 253,06. Em jogo, todos os 1391 envios foram aceitos. A imagem quase não muda, porque acima de ~0,9
  o banco já é quase opaco. O ganho é a névoa empurrada não sumir. O shader passou a erguer a névoa acima de 1
  (`+1,2·smoothstep(1,0; 1,3)` na altura do banco, exe `F00C3EC1`). Com isso, o monte empurrado pelo golpe
  aparece de lado. O banco em repouso não muda, porque fica abaixo de 0,9.
- **Chão só na grade principal.** No topo de um barranco fica uma faixa sem névoa de 80–150 u, da largura de uma
  célula da grade principal, e a grade fina não consegue estreitá-la. Levar chão na grade fina resolveria, ao
  custo de as duas grades poderem discordar do terreno, que é o que esta RFC evitou de propósito.
  Mitigação no mod, sem contrato novo (14/11 16:35): o mod recalcula o piso que o host desenha (média bilinear
  pesada pela densidade) e fecha a célula fina só onde esse piso fica acima do chão dela, ou seja, onde a névoa
  ficaria pendurada. A faixa cai para o triângulo do terraço junto da beirada. Vale como recomendação ao mod:
  a máscara da grade larga não precisa valer na fina onde o piso desenhado concorda com o terreno.
- **Velocidade total com o bit.** Sem a grade fina, o shader soma às células uma deriva fixa de ~37 u/s numa
  direção só, 3 a 5 vezes o vento real de Kokiri, e a névoa parece acelerada. No protótipo, quem manda o bit
  manda a velocidade total da superfície (vento da cena incluído) e o host não soma a deriva. Isso vira regra
  do contrato: com `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`, `velocity_x/z` das duas grades são velocidades totais.
  Com o bit, o host também alonga o ciclo do mapa de fluxo de 1,8 para 3,6 s e limita o deslocamento por
  ciclo a 120 u. Medido: a névoa parada muda de 2 a 4 vezes menos por segundo (handoff, 14/11 15:00).
- **Medição.** O host para de registrar os tempos de GPU da névoa depois de `FogReportLimit` relatórios; um A/B
  na mesma sessão precisa caber nos primeiros segundos de jogo.

## Fora de escopo

- Brilho da névoa em cena escura (Lost Woods): pede outra RFC. Um protótipo de 14/11 (handoff, seção 15:55)
  modulou a cor pela luminância da imagem atrás da névoa, e esse sinal não separa o Lost Woods de Kokiri. Por ora o
  mod resolve com um brilho próprio por cena: `FogreLostWoods` 60%, `FogreGraveyard` 45% e `FogreShadow` 45%.
  Para a noite há um sinal da cena: a altura do sol (`envCtx.sunPos.y`). Em cena com céu, o mod reduz o brilho
  para `FogreNight` 55% com o sol abaixo do horizonte. Entre esse ajuste e o da cena vale o mais forte (`min`),
  porque os dois corrigem a mesma coisa.
  Uma RFC só volta a fazer sentido com
  um sinal da cena, não do pixel.
- Detalhe no campo de GPU do host e em 2Ship.

## Emenda 1 (22/11/2026): grade fina até 128

Status da emenda: proposta (protótipo local, sem commit). GFX-UNIFY-001, FogreMaster 0.33.0. Não vale como contrato
até o mantenedor aprovar. Todas as regras acima seguem valendo, exceto o teto de lado da grade fina.

### Motivação

A grade fina herdou o teto da grade principal (`LINKSPAN_OOT_FOG_MAX_SIDE`, 32). Com 32 células a célula útil mais
fina fica em torno de 20 u, o que serve a um campo celular, mas não a um solver incompressível. O FogreMaster 0.33.0
roda Stable Fluids (Stam 1999, grade MAC, projeção de pressão, confinamento de vorticidade) em 96×96 células de 10 u
(janela de 960 u em volta do Link); 128 por lado é o teto medido na CPU. Reduzir 96 para 32 antes de enviar joga fora a
borda enrolada e o rastro do golpe de espada (~90 u de raio), que é justamente o que o solver existe para produzir. A
grade principal continua em 32: ela leva piso, espessura, cor e extinção, que não precisam de resolução, e seu lado
está embutido em `FAST_FOG_GRID_SIDE` e no layout de `FastFogVolume`.

### Mudança de ABI

Só constantes e um bit de capacidade em `oot_fog.h`; nenhuma struct muda de layout nem de `size`.

```c
#define LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE 128u   /* teto do lado da grade fina (a principal segue em 32) */
#define LINKSPAN_OOT_FOG_FLOW_DETAIL_WIDE 2048u /* bit de ShipOotFogV2::features: o host aceita detalhe > 32 */
```

- `ShipOotFogDetailV1.width/depth` passam de `2..LINKSPAN_OOT_FOG_MAX_SIDE` para `2..LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE`
  quando o bit está presente. `ShipOotFogDetailCellV1`, `ShipOotFogFlowV2` e `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID`
  (1024) ficam como estão; sem versão nova.
- O host anuncia `LINKSPAN_OOT_FOG_FLOW_DETAIL_WIDE` em `ShipOotFogV2::features`. Um host anterior à emenda valida
  `width/depth > LINKSPAN_OOT_FOG_MAX_SIDE` e devolve `SHIP_NATIVE_INVALID_ARGUMENT`, e a chamada inteira de
  `submit_flow` falha; o bit existe para o mod nunca chegar a esse ponto. Isto fecha a lacuna do rascunho (o bit
  `DETAIL_GRID` sozinho não diz se o host aceita mais de 32).
- Restante das regras do 0034 inalterado: limites dentro da grade principal, `0 < blend <=` metade do lado menor,
  densidade em `[0, 1.5]`, velocidades em `[-180, 180]` u/s, só campo de CPU.

### Regra de compatibilidade

- Sem o bit `DETAIL_WIDE`: o mod mantém `width` e `depth` do detalhe `<= LINKSPAN_OOT_FOG_MAX_SIDE` (32).
- Com o bit: até `LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE` (128).
- Mod ≤ 0.32 (detalhe ≤ 32) em host novo: comportamento idêntico. Mod 0.33 em host antigo: roda como 0.32, sem
  recusa e sem perder quadro.
- 2Ship e o campo de GPU do host seguem sem receber detalhe.

### Host (protótipo)

- As células finas vão num canal do host fora do `FastFogVolume` (`libultraship/include/fast/fog_detail.h`:
  `FAST_FOG_DETAIL_SIDE` = 128, `gFastFogDetailCells`), para não mudar o layout de uma struct já compilada em outras
  TUs. `FastFogVolume` continua com `detailBounds` e `detailGrid`.
- Textura de detalhe 128×128 `RGBA32F` (256 KB); sobe só o retângulo `width × depth` usado. Um `static_assert` liga
  `LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE` a `FAST_FOG_DETAIL_SIDE`. Sem método virtual novo em `GfxRenderingAPI`.

### Custo

| Item | Antes | Depois |
|---|---|---|
| Textura de detalhe (GPU) | 32×32×16 B = 16 KB | 128×128×16 B = 256 KB (fixa) |
| Upload por quadro | até 16 KB | `width×depth×16 B`: 96² = 144 KB, 128² = 256 KB |
| Estáticos de CPU do host | 3 × 16 KB | 5 × 256 KB = 1,25 MB |
| Marcha do raio | 1 amostra extra por passo | igual (mesmo número de amostras) |

Custo de GPU da marcha precisa ser remedido (`PackGpuTimings`); vale o aceite do §4 (até +0,5 ms no p50).

### Flow map limitado

O flow map do host passa a limitar o deslocamento a **1/4 de célula fina por ciclo**. Motivo: com velocidades de alta
frequência (ex.: curl-noise ambiente) o deslocamento de até 12 células craquelava a névoa densa (A/B de 22/11/2026).
Consequência: o desenho deixa de acompanhar instantaneamente velocidades altas; o transporte passa a vir da
simulação do mod, não do warp do host.

### Como testar

1. Contrato do host: `submit_flow` com `width = depth = 128` e o bit anunciado é aceito; 129 e 1 devolvem
   `SHIP_NATIVE_INVALID_ARGUMENT`; sem o bit, 33 é recusado; densidade 1,5 passa e 1,51 falha.
2. Mod com host sem o bit: detalhe fica em ≤ 32 e nenhum quadro é perdido.
3. A/B em jogo, mesma cena e mesmo tick: `gDeveloperTools.FogreStable` 0 versus 1 (0 = campo celular da 0.32; 1 =
   Stable Fluids a 96²). Com 1, borda enrolada nítida e sem listras nem emenda na faixa de mistura; com 0, idêntico à 0.32.
4. A/B do flow limitado: `gDeveloperTools.FogreStableCurl` 0 versus 12 com névoa densa. Com 12 não pode craquelar; sem
   o limite de 1/4 de célula craquelava.
5. GPU: marcha e upscale até +0,5 ms no p50 sobre o protótipo do 0034 a 96².
6. Mod: testes do Stable Fluids (`fog_stable_tests.cpp`) passam; divergência pós-projeção reportada.

Alternativas descartadas: subir `LINKSPAN_OOT_FOG_MAX_SIDE` para 128 (muda `FAST_FOG_GRID_SIDE` e o upload de toda
cena), pôr as células dentro de `FastFogVolume` (muda layout compartilhado) e reduzir a 32 no mod (perde a borda).
