# Hyrule Field Dynamic Vegetation 0.9.12

## Colocação e troca de LOD — 0.9.11 e 0.9.12

- **Sem grama na estrada (0.9.12).** Estrada e grama têm o mesmo tipo de superfície na colisão, então a estrada
  vem de uma máscara tirada de 26 capturas de cima do campo (`grass_road_mask.h`, gerado por
  `logs/gfx-unify-001/grass-paths/export_mask.py`). `grass_roads.h` projeta cada planta, com a altura real do
  chão, na captura de nadir mais próximo. Planta na estrada sai e planta na beira encolhe.
- **Sem grama em muro (0.9.11).** O provider lê o material do piso na colisão estática da cena. Só grama e grama
  alta aceitam planta; pedra e madeira recusam, e a planta vizinha de outro material encolhe.
- **Troca de LOD sem degrau (0.9.11).** O LOD sai do ponto mais próximo do chunk, sem histerese. Cada lâmina
  encolhe com a distância e chega a zero no ponto da troca. As plantas extras da janela detalhada crescem com a
  distância ao jogador, e o LOD mais distante usa a lâmina principal de todas as plantas.
- O status ganhou `materials=`, `types=`, `under=`, `mask_material`, `edge_plants`, `mask_road`, `road_edge`,
  `road_unknown` e `lingering`.

Testes do core: 663.031 verificações na 0.9.12. A troca de LOD ainda não foi conferida a olho em movimento, e o
banco de CPU abaixo é o da 0.9.10: ele não foi repetido nestas versões.

## CPU por quadro — 0.9.10

Repouso e grupos contíguos preparados por lâmina; metadados compactos no desenho;
topologia preparada no backend e arredondamento direto com guarda de faixa.
Cobertura guarda apenas seleção e posições estáticas, com invalidação explícita e
comparação exata de câmera/origem/alcance. Vento e luz continuam por quadro.
O solver ignora somente células exatamente zeradas e evita divisões no anel.
Entradas idênticas de normal/material reutilizam a luz calculada no mesmo chunk.

Banco com providers e backends reais, SDK real e callbacks simulados: **8.968 lâminas,
34.653 vértices**, LODs 3/11/6. Mediana de **33 janelas de 180 quadros por versão**,
três processos, 60 quadros de aquecimento, ordem A/B alternada:

| CPU (µs) | 0.9.9 | 0.9.10 | Redução |
| --- | ---: | ---: | ---: |
| Ciclo completo do mod | 2049,486 | 1358,599 | 33,7% |
| Desenho isolado (PatchDraw) | 1892,304 | 1307,575 | 30,9% |
| Deformação | 695,579 | 542,541 | 22,0% |
| Luz | 543,318 | 469,302 | 13,6% |
| Malha | 427,810 | 203,672 | 52,4% |
| Cobertura | 224,709 | 89,027 | 60,4% |
| Tick | 155,575 | 49,658 | 68,1% |
| Cache | 1,576 | 1,569 | 0,4% |

`Total` inclui OnFrame + PatchUpdate + PatchDraw; o desenho isolado usa um relógio
externo no banco. Cobertura inclui seus envios ao backend. As medianas independentes
não precisam somar o total. **Zero alocações observadas** nas janelas medidas.

Testes: **663.019/663.019** em `-O2` e debug (400.807 anteriores preservadas);
harness SDK **32/32**; equivalência completa **44,239,313 verificações**,
oito cenários × 32 capturas. Erros observados de posição e cor: **zero**;
topologia, alpha, coordenadas inteiras e comandos nativos idênticos.
Reserva adicional fixa: **15,680,928 bytes** (~14.95 MiB), no Init.
Sem mudanças de SDK, ABI pública, layout id ou campos/janelas do profiler.

Prova visual e desempenho em jogo, além da compilação MSVC, continuam pendentes.
Comandos, logs, CSV, tolerâncias e limites em `../validation/` e `../NOTAS.md`.

Implementação consolidada de GRASS-004 a GRASS-008. Um único ator agregador
mantém uma janela persistente de chunks ao redor do jogador. Cada chunk é
gerado no máximo uma vez por entrada no cache, contém três LODs pré-construídos
e produz uma única submissão de mesh por frame visível — nunca uma draw por
planta.

- `V`: liga/desliga, deixando o baseline vanilla sem desenho nem raycasts;
- `F7`: alterna `low`, `medium`, `high` e `ultra`;
- `F8`: alterna diagnóstico detalhado no status periódico;
- geração incremental: no máximo um chunk por frame;
- culling por distância e cone horizontal da câmera;
- gramado mais denso com até quatro lâminas por tufo próximo e duas na faixa média;
- sombras de contato com intensidade gradual nas raízes em terreno pouco inclinado;
- cobertura distante com malha simplificada, até 2.880 unidades no preset High e 3.520 no Ultra;
- a cobertura perde densidade, altura e contraste nas encostas mais afastadas;
- transições de LOD com histerese;
- lâminas afiladas de alturas variadas acompanham as encostas e são simplificadas à distância;
- ondas de vento atravessam o campo e as lâminas dobram com a passagem e os golpes de Link, com retorno por mola;
- o vento segue o da cena (`envCtx`, brisa ambiente sob céu aberto e rajadas), com as mesmas fórmulas e CVars do campo
  de vento do host unificado (`gDeveloperTools.WindField`, `WindAmbient`, `WindSpeedOverride`); sem vento ou com o
  campo desligado, a onda antiga fica igual; a rajada usa um relógio com a política do host (para na pausa,
  reinicia por cena e zera com o campo desligado), então segue em fase com o vento do host;
- a cor da vegetação segue a luz ambiente e solar, com pontas douradas em contraluz quando o sol está baixo;
- flores pequenas e esparsas aparecem de forma determinística;
- caminhos, entradas, água, estruturas dinâmicas, paredes e encostas íngremes
  permanecem sem vegetação;
- nenhuma dependência de save e nenhum recurso copiado da ROM.

Os SVGs, descrições de mesh e paleta em `assets/vegetation` são fontes
originais do projeto. A ABI v3 atual usa sua geometria e paleta compiladas como
vértices coloridos; os atlas SVG acompanham o pacote como fonte auditável.

O status expõe `full_rebuilds=0`, `draw_per_plant=0`, builds/evictions do cache,
rejeições de terreno, LODs, culling, submissões de mesh e vértices atualizados
pelo vento. Os contadores de dobra e contraluz mostram a atividade da simulação e o ângulo da luz. Os campos cover_* registram alcance, triângulos e custo da faixa distante.

## Custo por quadro e material nas rajadas — 0.9.8 (R029/R050/R054)

O status periódico mede CPU com `steady_clock`, sem log por quadro: `cpu_us_avg`,
`cpu_us_max`, `cpu_frames` e médias `us_tick`, `us_cache`, `us_deform`, `us_light`,
`us_mesh`, `us_cover`, em microssegundos. A janela zera em cada leitura de `status`.
Agrupa os callbacks por `play.state.frames`; `verts` e `blades` contam os vértices
e lâminas dos envios bem-sucedidos no último quadro da janela (incluindo cobertura;
vértices também incluem contato e partículas). Mede o trabalho CPU do mod, sem espera
da GPU, interpolação do host ou apresentação. `cover_draw_us` acompanha `us_cover`.

Rajadas locais acima de 1,12 podem soltar sementes claras e pétalas da paleta das
flores, apenas de plantas enviadas, no cone da câmera e até 600 unidades. Hash de
chunk, candidato e tick: probabilidade 3/1024 por planta, até três partículas novas
por tick, pool próprio de 192, independente das 256 aparas. Subida inicial, arrasto,
rajada, oscilação e queda lenta usam ticks de 20 Hz; pausa congela, cena/sessão ou
retrocesso zeram. Vida de 3–5,5 s, fade geométrico e luz atual de `grass_light.h`;
uma única malha reúne aparas e material ambiente. Sementes medem 1,2–1,6 unidades e tombam enquanto giram,
pétalas 2,4–3,4. Tocos e plantas em rebrota abaixo de 95% não emitem.

`ship.native.call("drift", "on")` controla o efeito ligado por padrão; aceita
`"off"` e `"toggle"`. `off` limpa só esse pool; o toggle global limpa ambos.
Status: `drift`, `drift_active` e `drift_spawned` (acumulado desde o reset).
`main.lua` já repassa o status integral a cada 180 quadros.

Validação 0.9.8: **114.141/114.141 verificações** em `-O2` e em
`-O0 -g -D_GLIBCXX_ASSERTIONS`, com todos os warnings exigidos como erro e
paridade do vento do host (113.053 anteriores + 1.088 novas). Provider/backend
passam em `-fsyntax-only` com o SDK indicado e na checagem adicional de warnings.
Harness com SDK real/callbacks simulados: **23/23**, incluindo lote de 448 peças,
contagens do status e ausência de alocação no draw. Comandos e logs em
`../validation/`; decisões e roteiro de coleta em `../NOTAS.md`. A coleta real em
jogo e a calibração visual das partículas ainda precisam ser realizadas.

## Corte pela espada (R049, 0.9.6)

O corte vem ligado e usa o mesmo evento da dobra: golpe comum com raio 64 e abertura
2,4 rad, giro com raio 90 e círculo completo; raízes até ±40 unidades da altura de Link.
O tufo fica com 22% da altura e a flor perde as pétalas. Após 400 ticks (20 s),
a rebrota usa smoothstep por 500 ticks (25 s); as pétalas voltam gradualmente.
O relógio usa `gameplayFrames` a 20 Hz, congela na pausa normal/debug e reinicia
por sessão, cena ou retrocesso de ticks. Render repetido não avança a simulação.

`ship.native.call("cut", "on")` controla o corte independentemente de `bend`;
também aceita `"off"` e `"toggle"`. `off` limpa cortes e aparas, restaurando a altura; o toggle global também
limpa esse estado. Os contadores `cut_events` (golpes), `cut_active` (plantas) e
`clippings` (fragmentos vivos) são por sessão/ciclo de ativação.

Tabela fixa de 4.096 entradas, chave chunk + índice original do candidato e despejo
da entrada cortada há mais tempo. O estado sobrevive à recriação do cache e troca
de preset. Só chunks marcados com corte ativo consultam escalas por planta na montagem
da malha; os três LODs de detalhe aplicam o corte. A cobertura distante permanece
simplificada, sem consulta adicional de cortes. Cada planta recém-cortada libera 2–4
aparas, até 256 vivas; excedentes são descartados. Um novo golpe num toco adia a
rebrota sem gerar mais aparas. Os fragmentos seguem gravidade, arrasto e rajadas do
vento da cena, giram, param na altura da raiz e encolhem por até 0,3 s ao pousar.
Vida máxima sorteada de 1,2–2,0 s. Uma submissão extra pelo backend por desenho,
somente enquanto houver aparas, com memória e orçamento reservados na inicialização.

Validação 0.9.6: 112.209/112.209 verificações puras em `-O2` e em
`-O0 -g -D_GLIBCXX_ASSERTIONS`, ambas com
`-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror` e paridade de vento do host.
Provider/backend passam em `-fsyntax-only` com os includes/defines de
`C:/FogM4/build/native-sdk/Release/OotNativeSdk.cmake` (layout `875d1455`).
O harness adicional com SDK e callbacks simulados passa 113/113 verificações;
isso não comprova aparência ou desempenho no jogo. Consulte `../NOTAS.md` e
os comandos completos e resultados em `../validation/`.

## Luz direcional nas lâminas — 0.9.7 (R051/R052)

As normais vêm dos triângulos após vento, dobra e corte; a face voltada à câmera
recebe difusa com wrap e contraste moderado. A transmissão cresce nas pontas em
contraluz e com sol baixo, preservando o aro de pôr do sol com a cor real de
`dirLight1`. Há oclusão leve do dossel na raiz e sheen fraco dependente da câmera.
O ambiente continua vindo de `lightCtx.ambientColor`; não há horário ou RGB dourado
fixo. `grass_light.h` contém a matemática pura, sem SDK, alocação ou log por quadro.

A cobertura usa quatro orientações médias inclinadas pelo vento, calculadas por
tile. Entre 192 e 384 unidades da câmera, o detalhe converge suavemente para essa
média, preservando a base de cor usada pelas sombras e GI do shaderpack.

Validação 0.9.7: **113.053/113.053 verificações** em cada configuração (`-O2` e
`-O0 -g -D_GLIBCXX_ASSERTIONS`), incluindo 844 novas verificações e paridade com o
vento do host, com todos os warnings exigidos tratados como erro. Provider e
backend passam em `-fsyntax-only` com os includes/defines do SDK indicado, sem
alteração de ABI ou layout. Logs, comandos e benchmark sintético em `../validation/`;
decisões, referência numérica e prova sugerida no jogo em `../NOTAS.md`.
Calibração em jogo (11/11, pack Full ligado, 17h contra o sol): com os valores iniciais a contraluz não
aparecia e a grama ficava mais escura que a 0.9.6. Ajustes em `grass_light.h`: envelope de transmissão
`0,14 + 0,46·low` (era `0,08 + 0,28`), difusa `0,68 + 0,32·wrap` (era `0,60 + 0,40`) e peso da transmissão
`t·(0,4 + 0,6t)` (era `t²`). Os 113.053 testes seguem passando; a referência sintética passa a
`17h30 contra` ponta 206,197,70 e `a favor` 171,170,61. Provas ao meio-dia, 16h (lateral) e 17h (contra e a
favor) no handoff GRASS-004-008; custo real de quadro ainda não medido.

## Backend de malha (GFX-UNIFY-001)

`grass_mesh_backend.h/.cpp` seleciona pelo header do SDK: com
`LINKSPAN_OOT_RENDER_MAX_MESH_VERTICES`, encaminha a malha original para
`draw_mesh`; sem ele, usa tipos locais com o mesmo layout e monta uma lista GBI
por submissão. O status informa `mesh_backend=host_draw_mesh` ou
`mesh_backend=native_dl` e o contador acumulado `mesh_overflow`.
O Init unificado exige V3 completa e os callbacks `export_current_matrix`,
`draw_native_display_list` e `get_frame_info`. O caminho legado conserva sua negociação.

O particionamento puro em `grass_mesh_batches.h` reproduz o algoritmo do
`DrawMesh` do host da GRASS-HOST-001 (`OotNativeViewGame.cpp`): preserva a ordem dos triângulos e
reaproveita índices em lotes de até 30 vértices. O caminho legado continua
usando esse particionamento no próprio host. O caminho nativo usa apenas
`__gSPVertex` e macros GBI; não referencia as funções `gSPVertex`/`gSPDisplayList`
do jogo. `CMakeLists.txt` mantém `OOT_NATIVE_COMPILE_DEFINITIONS` do SDK,
incluindo `F3DEX_GBI_2`, `GBI_FLOAT_MTX=1` e `GBI_S32_VTX=1` no SDK fornecido.
Nesse layout, `Vtx` tem 24 bytes, `ob` é s32, `Mtx` é float 4x4 de 64 bytes e
`Gfx` tem 16 bytes. A posição é arredondada para o tipo efetivo de `ob`, sem
conversão intermediária para s16; `flag` e `tc` ficam zero e `cn` recebe RGBA.
A matriz exportada pelo host é usada diretamente, preservando seu registro
de interpolação.

### Capacidade e duração

Uma alocação no Init contém três fatias fixas e scratch de particionamento.
A fatia avança quando `get_frame_info().frame` muda, inclusive em wrap ou
reinício do contador, sem limpar as outras duas fatias. Não depende de
`frame % 3`, não realoca e não é reiniciada por limpeza do cache de vegetação.
Submissões adicionais no mesmo frame continuam na mesma fatia.

O limite conservador considera todos os 32 chunks do cache, cada um com
1.920 triângulos de detalhe e 1.008 de contato, mais 7.200 de cobertura:

- `T = 32 * (1920 + 1008) + 7200 = 100896` triângulos por frame;
- até `3*T = 302688` vértices, incluindo duplicação entre lotes;
- para uma malha de `t` triângulos: `B(t) = ceil(t/10)` lotes e
  `C(t) = 7 + B(t) + floor((t+B(t))/2)` comandos no máximo;
- os sete comandos fixos são sync, OtherMode, textura, combine, geometria,
  matriz e fim; cada lote não final contém pelo menos dez triângulos;
- `32*(C(1920)+C(1008)) + 7*C(1024) + C(32) = 66084` comandos por fatia;
- três fatias: `3*(302688*24 + 66084*16) = 24965568` bytes (23,81 MiB),
  além de aproximadamente 41 KiB de scratch e dos cursores.

Sem espaço, nenhuma lista parcial é enviada: retorna `SHIP_NATIVE_FAILURE`
e incrementa `mesh_overflow`. As reservas são consumidas antes do callback
de envio, inclusive se esse callback retornar erro.

### Estado emitido

A base vem de `sSetupDL[25]` em
`GFX-UNIFY-001-host/soh/src/code/z_rcp.c:285`, com as substituições do
`DrawMesh` de referência para triângulos coloridos sem textura:

- `gDPPipeSync`;
- OtherMode completo: alpha dither NOTPATTERN, color dither MAGICSQ,
  combine key NONE, conversão FILT, filtro BILERP, LUT NONE, LOD TILE,
  detalhe CLAMP, perspectiva PERSP, ciclo 1CYCLE, pipeline NPRIMITIVE,
  alpha compare NONE e profundidade PIXEL;
- render mode `AA_ZB_OPA_SURF/SURF2` ou `AA_ZB_XLU_SURF/SURF2`;
- textura OFF e combine `SHADE/SHADE`;
- geometria substituída por ZBUFFER, SHADE e SHADING_SMOOTH, com CULL_BACK
  apenas sem DOUBLE_SIDED; FOG, LIGHTING e ambos TEXGEN ficam desligados;
- matriz corrente com MODELVIEW | LOAD, lotes via `__gSPVertex`, pares via
  `gSP2Triangles`, eventual ímpar via `gSP1Triangle` e `gSPEndDisplayList`.

A lista deixa o estado alterado, conforme o contrato unificado de
`draw_native_display_list`; não chama `Gfx_SetupDL_25Opa/Xlu`.

### Verificação desta alteração

Os testes puros em `grass_phase_v_tests.cpp` cobrem todos os tamanhos de 1
a 4.096 triângulos, com índices independentes, compartilhados, leques e
degenerados: preservação de cada canto, limite de 30 vértices, índices locais,
limites de comandos e rotação do anel. Comando sem SDK:

```powershell
C:/ProgramData/mingw64/mingw64/bin/g++ -std=c++20 -O2 -Wall -Wextra -Isrc src/grass_phase_v_tests.cpp src/grass_bend_field.cpp -o t.exe
./t.exe
```

Resultado: 112.209/112.209 verificações (0.9.6, com `-DGRASS_WIND_HOST_PARITY` e o header do host). O backend isolado também compilou com
MinGW usando cada header de referência e os tipos GBI reais do SDK; um probe
local com callbacks simulados verificou layouts, comandos OPA/XLU,
arredondamento s32, cópia de RGBA, pior caso de capacidade, overflow e
preservação por três fatias. Isso não valida o provider em MSVC nem o
comportamento visual/interpolação com shaderpacks no jogo, que ficam pendentes.
