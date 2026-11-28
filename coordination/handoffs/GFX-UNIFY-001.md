# Handoff — GFX-UNIFY-001

> **Onde estão os artefatos citados (20/11/2026).** Os caminhos `C:\FogM*` abaixo não existem mais em C:. Hoje todas as `FogM4`–`FogM24`, `FogMetal`, `GfxUnify`, `Policroma*` e `ShaderPack*` estão em `D:\Desenvolvimento\ship-lua-worktrees\playtest-artifacts\`. As junções `playable\assets` apontam para `playtest-artifacts\FogM19\playable\assets`. `C:\GfxUnify` ainda existe (cópia conferida por SHA-256 em `playtest-artifacts\GfxUnify`) até o usuário trocá-la por junção. Mapa geral em `ORGANIZACAO.md`.

## Retomada — 11/11/2026

**Próximo marco: M01 — build limpo de referência em D: e CTest.**
A [fila de marcos](../../docs/plans/gfx-unify-001-milestones.md) traz a ordem
vigente, os motivos, as dependências e o aceite. M02 corrige a composição
da névoa. Se M01 estiver bloqueado, registre o impedimento e consulte M04
para verificações que podem avançar com o jogável atual.
A fila inclui M10–M13 para nuvens, TAA, malha da água e efeitos de câmera.
As seções abaixo preservam o histórico. O corte da grama listado nas
pendências históricas já está na versão 0.9.6.

## Estado

released em 27/11/2026, noite. Ciclo de polimento da névoa do M02 fechado por Claude. Os trabalhos do Antigravity e do Claude
estão commitados; não ficou código sem commit nas worktrees da tarefa, só as pastas `.serena/`, que ficam de fora.
Branch: agent/GFX-UNIFY-001-host (host; a libultraship do submódulo está em `agent/GFX-UNIFY-001`, o mod em
`agent/FOGREMASTER-001` e esta coordenação em `agent/FOGREMASTER-001-plan`).

## Resultado

- Playtest da névoa contra os 4 pontos (27/11): o flicker foi corrigido em `f9da6d9`.
  - Placas e dentes nas bordas de barranco: caminho compacto do shader com divisão, `CliffSplitGate` e `LevelFloors`.
  - À noite a névoa escurece seguindo a luz direcional da cena (`NightDim`/`DirectionalPeak`, CVar `FogreNight`, padrão 24%).
    O relógio sozinho falhava com FreezeTime e na cena noturna da Seleção de Cena.
- WIP do Antigravity incluído nos commits, com autorização do mantenedor ("Junto com Antigravity"):
  - sliders de altura, velocidade e dispersão no `main.lua`, salvos em `ship.storage` e aplicados via `configure`;
  - camada mais rasa (altura 16, falloff 5, extinção 0,25);
  - ciclo do flow de 36/72 para 120/240 em `gfx_direct3d11.cpp`.
- LeakProbe retirado do host: `WorldPass.cpp` voltou ao HEAD e `gfx_direct3d11.cpp` ficou só com o ciclo do flow.
  - As sondas (`gfx_heap_stack_probe.h`, `gfx_leak_probe.h`) e os `*.pre-review`/`*.pre-flowmap` foram arquivados, não
    apagados, em `logs/gfx-unify-001/diagnostics-archive-20261127/`.
- Revisões em jogo: a faixa branca da r2_14 e os dentes da r2_02 sumiram. O vinco do terraço é a própria borda do terraço.
- Testado e descartado:
  - Desfoque [1,2,1] da máscara fina contra os dentes no pé da parede: com 2 e 4 passadas, a névoa recua da parede e os
    dentes ficam mais visíveis.
  - Névoa rala sobre a água da vila (CVar `FogreWaterMist`): em 100% deu só +2 a +3 níveis de brilho no riacho, média de
    3 capturas. Revertido; o patch e o pacote estão no arquivo acima.

## Commits

- `FOGREMASTER-001` (`agent/FOGREMASTER-001`): `adc4a53` — `fix(fogremaster): névoa escurece à noite e sliders de altura,
  velocidade e dispersão`. Antes dele, nesta rodada: `f9da6d9` (barranco com o fluido fino) e `935e970`.
- `GFX-UNIFY-001-host\libultraship` (`agent/GFX-UNIFY-001`): `3599f853` — `fix(fast): placas e dentes da névoa no
  caminho compacto e ciclo do flow mais longo`.
- `GFX-UNIFY-001-host` (`agent/GFX-UNIFY-001-host`): `ef79836f3` — `build(libultraship): atualiza para 3599f853`.
- **Push:** em 27/11 o mantenedor autorizou o push das três branches, todos fast-forward:
  - libultraship `1c4a267e..3599f853`;
  - Shipwright `0892a263d..ef79836f3`;
  - link-span-examples `agent/FOGREMASTER-001`, branch nova.

  Junto subiram os commits locais de 26–27/11 listados nas seções do fim deste arquivo. Os registros de coordenação
  deste fechamento estão só em commit local.

## Arquivos alterados

- Mod: `oot-native/fogremaster/{provider.cpp, main.lua, fog_color.h, fog_color_tests.cpp, fog_field.h,
  fog_field_tests.cpp, fog_stable_tests.cpp}`.
- libultraship: `src/fast/backends/fog_volume_shader.h` e `src/fast/backends/gfx_direct3d11.cpp`.
- Host: gitlink `libultraship`.
- Coordenação: este handoff, o claim e `docs/agents/Plans.md`.

## Validação executada

- Build Release do mod em `C:\LinkSpanPlaytest\GfxUnify-CleanBuild\fogremaster-build`. O pacote foi feito com
  `package-linkspan-mod.ps1`.
- CTest do mod: `fog_field`, `fog_stable` e `follow_hysteresis`.
  - O `fog_color` não roda pelo ctest (exe travado pelo antivírus, BAD_COMMAND). Rodou à parte em
    `scratchpad\fct\colortest.exe`.
- Playtest com MCP no jogável `C:\LinkSpanPlaytest\M02-Fog-Polish-Test` (soh.exe `71376F83`, layout `875d1455`).
  - Kokiri de dia e de noite pela Seleção de Cena, câmera livre e A/B por CVar no console.
  - Sessões em `logs/playtest/20261127-*`; a última é `20261127-182914-6225d5`, com as capturas W7–W9 e A0/A100.
- A/B da água por média de 3 capturas por ajuste. A parede é a região de controle, com delta 0,00.
- Pacote final recompilado depois de reverter o experimento da água. Comparado byte a byte com o F9CCAF43: só diferem
  4 bytes, os carimbos de data da DLL.

## Resultado da validação

- `fog_field`, `fog_stable`, `follow_hysteresis` e `colortest` passaram (3/4 no ctest e `fog_color` à parte).
- Em jogo: a névoa escurece à noite, as placas e os dentes da r2_02 sumiram, e a faixa da r2_14 também.
- Os sliders carregam e aplicam os valores salvos: stats `height_pct=100 speed_pct=225 dispersion_pct=40`.
  - O arraste na interface não foi testado; o computer-use não alcança o soh.exe.
- O jogável terminou com o pacote `FogreMaster-0.33.8` F9CCAF43 (equivalente ao `adc4a53`).
  - A config foi restaurada (`gOpenWindows.Menu=1`, sem CVars de teste).
  - O soh.exe do teste foi fechado.

## Pendências

- Dentes fracos no pé das paredes oblíquas.
  - Causa: degrau da máscara binária de 80 u da vila.
  - Correção provável: geometria de parede abaixo de 80 u, com raycast de piso por célula fina. Não foi feita.
- Arraste dos sliders na interface ImGui: teste manual do mantenedor.
- `fog_color` no ctest bloqueado pelo antivírus. Pedir exclusão do diretório de build ou rodar a cópia avulsa.
- Fila de marcos M02b e M03–M13 ([fila de marcos](../../docs/plans/gfx-unify-001-milestones.md)).
- Diffs do Codex C3–C6 ainda não integrados: M06 luz local, split de desempenho do shader, soak de heap e MM/W4 (seção de 27/11 manhã).
- Notas não bloqueantes de 27/11 manhã:
  - névoa vazando sobre o letterbox no Z-target;
  - arestas diagonais escuras no túnel de Lost Woods com o Policroma ligado.

## Riscos

- O push levou junto commits locais de 26–27/11 que só tinham revisão local. Os PRs Shipwright#41 (head `ef79836f3`) e
  libultraship#3 (head `3599f853`) estão abertos, sem nenhum check de CI nesses heads. A REV-GFX-UNIFY-001-A (27/11,
  Revisor Link-Span) devolveu o lote; correções em GFX-UNIFY-001-R1.
- O gitlink `extern/ship-lua` do host aponta para `581652d3`, publicado em 27/11 na branch
  `agent/GFX-UNIFY-001-ship-lua` do link-span depois do APROVADO da REV-A2.
- REV-A2 devolveu os commits antigos dos PRs: há conteúdo compilado no host (Cloth, Debris, Decals, Leaves, WaterRipple,
  Weather, PolicromaBridge, packs de exemplo, catálogo LabPBR de Kokiri, caixa de névoa do FogVolumeProbe) e mipmaps/
  anisotropia ligados por padrão no DX11 vanilla. O mantenedor decidiu migrar esse conteúdo para mods, em frente
  ligada a HOST-SLIM-001. O host mantém os ganchos genéricos. Os PRs Shipwright#41 e libultraship#3 ficam
  bloqueados para merge até concluir a migração. Os padrões de mipmaps e anisotropia serão corrigidos após a R1.
- Não há build, CTest, gate de símbolos nem WARP registrados nos heads `3599f853`/`ef79836f3`. Os 92/92 e 11/11 são de
  08:41, antes desses commits.
- `fog_color` fora do ctest: uma regressão nesse teste não aparece no gate automático enquanto o antivírus travar o exe.
- Regra do host: `OotNativeViewGame` recusa a grade inteira se uma célula fechada levar densidade. A névoa some sem log
  no mod. Qualquer mudança na máscara precisa manter densidade só em célula aberta.

## Próxima ação recomendada

Corrigir a REV-R1: manter a preferência de giro no armazenamento do mod e aplicar ao renderer apenas um ajuste
transitório, fora da configuração do host. O Revisor aprovou o ganho neutro de interiores e a continuidade do
fluxo no código. A declaração pelo Policroma, os gates do host e o reteste em jogo continuam pendentes.
Reenviar a correção e a coordenação ao Revisor. O submódulo ship-lua já está publicado e o commit está acessível.
Após a R1, corrigir os padrões de mipmaps e anisotropia. Concluir a migração para mods e aguardar CI verde e
autorização do mantenedor para merge dos PRs #41 e #3. Antes de retomar a máscara da vila, prototipar o raycast
de piso por célula fina para os dentes do pé da parede.

## Registro inicial — 09/11/2026 (histórico)

### Estado

claimed. A árvore unificada existe, compila e rodou em jogo com as duas frentes
no mesmo quadro. Falta um build limpo dessa árvore; o executável de prova foi
linkado à mão. Nada foi commitado.

### Resultado

- Worktree `GFX-UNIFY-001-host` (branch `agent/GFX-UNIFY-001-host`, base
  `ea5defb17`) com a libultraship em `GFX-UNIFY-001-host/libultraship` (branch
  `agent/GFX-UNIFY-001`, base `dc49904b`).
- Contém as alterações sem commit da FOGREMASTER-001 e o estado da
  SHADERPACK-001 de 09/11/2026 às 20:50.
- Merge de três vias de `soh/src/code/z_play.c` e
  `libultraship/src/fast/interpreter.cpp`. Três conflitos, resolvidos mantendo
  os dois lados. Os arquivos foram gravados com LF, como os blobs do commit.
- Ordem dos passes em `Play_Draw`: `ShaderPacks_DrawWorldPass` e depois
  `Play_DrawFogVolume`.
- Os diffs da árvore unificada somam exatamente os das duas origens
  (`interpreter.cpp` 340+/31−, `z_play.c` 69+).

### Commits

- Nenhum; commit não foi autorizado.

### Arquivos alterados

- Host: `soh/src/code/z_play.c`, `soh/soh/native/OotNativeEngine.cpp`,
  `soh/soh/native/OotNativeViewGame.cpp`, `soh/native-sdk/tests/EngineTests.cpp`,
  `soh/soh/OotFogBridge.h`, `soh/native-sdk/include/oot_fog.h`,
  `soh/soh/Enhancements/Graphics/ShaderPacks/**`.
- libultraship: `src/fast/interpreter.cpp`, os três backends e seus headers,
  `include/fast/fog_volume.h`, `include/fast/world_postprocess.h` e os headers
  `fog_*` em `src/fast/backends/`.
- Coordenação: este handoff e o claim, em `FOGREMASTER-001-core`.

### Validação executada

- Windows 11, MSVC 14.44, Release x64. Receita em `C:/GfxUnify/build/build.cmd`,
  derivada da receita de `C:/ShaderPackCutouts/build`.
- Compiladas da árvore unificada: `interpreter.cpp`, `z_play.c`, `WorldPass.cpp`,
  `PolicromaBridge.cpp`, `SunShadow.cpp`, `GeometryShadow.cpp`.
- Link LTCG com os demais objetos de `C:/FogM4/build` e a
  `C:/ShaderPackTest/relink/libultraship.lib` com o `interpreter.obj` trocado.
- `soh.exe` SHA-256 `d5e8dbd944b52032db766e409c655c076a423a0b28c526502f281af63db2a226`,
  60.427 símbolos pelo `linkspan_symdump`.
- Pasta de prova `C:/GfxUnify/playable`: DirectX 11, MSAA 4×, alvo de 60 FPS,
  FogreMaster 0.25.0 e Policroma 0.1.0 com `KokiriUnboundTransmission.zip`.
  A cópia do Policroma nessa pasta tem uma linha a mais no `main.lua` que ativa
  esse pack quando não há seleção salva; é fixture de teste.
- Sessão `logs/playtest/20261109-210156-f98284`.

### Resultado da validação

- Kokiri Forest: os vitrais e as luzes do pack e o volume do FogreMaster no
  mesmo quadro, HUD íntegro. Log do FogreMaster com `volumes=346 flows=346
  decks=33 cuts=2` depois de um golpe de espada e de pausa e retorno.
- Lost Woods: troca de cena pelo console, volume presente, saída com código 0.
- Sem linhas `[error]` no log da sessão.
- Uma das duas primeiras tentativas de `shiplua_open_file 0` derrubou o jogo em
  `Randomizer_SetSpoilerLoaded` (`OTRGlobals.cpp:2509`), sessão
  `20261109-205541-5a5e45`. As duas tentativas seguintes no mesmo executável
  passaram, e uma no executável de controle (`C:/GfxUnify/control`, exe do
  Policroma) também. Causa não identificada.

### Pendências

- Build limpo da árvore unificada. Os discos C: e D: têm menos de 4 GB livres;
  E: tem 24 GB.
- MSAA 1×, 2× e 8× com as duas frentes.
- Shadow Temple e Lake Hylia.
- Host sem mods, para confirmar que nada muda com as duas frentes desligadas.
- CTest da grade, WARP e testes de engine a partir da árvore unificada.
- Medição de custo dos dois passes somados.
- Repetir o crash de abertura de arquivo para saber se vem do link à mão.
- Trazer edições do Codex na SHADERPACK-001 posteriores a 09/11 às 20:50.

### Riscos

- O executável de prova mistura objetos de `C:/FogM4/build` compilados em
  09/11 às 08:59, quando fontes de uma versão anterior da SHADERPACK-001
  estavam na árvore da névoa. Ele prova que as duas frentes convivem; não
  substitui um build limpo.
- A névoa é desenhada depois do pack inteiro. Passes finais do pack (bloom,
  curva tonal) não enxergam a névoa.
- `SunShadow.cpp` tem lista fixa de cenas e `WorldPass.cpp` tem código
  específico de pack dentro do exe.

## Atualização — 09/11/2026 21:22 — segundo executável, ainda sem prova em jogo

- O disco E: é um pendrive USB 2.0 em exFAT; a configuração do CMake ali foi
  interrompida. Sobrou uma cópia parcial do vcpkg em `E:/GfxUnify`, que pode ser
  apagada.
- Os submódulos `torch` e `extern/ship-lua` foram montados na árvore unificada
  como worktrees nos commits fixados.
- `C:/GfxUnify/rebuild2.ps1` recompilou da árvore unificada os 77 objetos que o
  build compartilhado alterou depois de 07/11 às 14:00 (62 do host, 15 da
  libultraship) e refez o link. Saída em `C:/GfxUnify/build2/soh.exe`.
- Esse executável **não foi aberto nem testado**. Falta gerar o `soh.symbols`
  com `linkspan_symdump`, copiá-lo para a pasta de prova e repetir o roteiro,
  incluindo MSAA 1× e a abertura de arquivo que falhou uma vez.

## Atualização — 10/11/2026 01:36 — prova do segundo executável

- `C:/GfxUnify/build2/soh.exe`, SHA-256
  `a62604bc1627dd4a3a46caaec2e5991661fedef140cb88116b9ef6e88f54e84f`, 60.770
  símbolos. Instalado em `C:/GfxUnify/playable` com o `soh.symbols` novo.
- MSAA 4×, sessão `logs/playtest/20261110-013155-af2d38`: Lake Hylia, Kokiri
  Forest (vitrais do pack e volume no mesmo quadro, `volumes=215 flows=215
  decks=33 cuts=2`, golpe, pausa e retorno), Lost Woods, saída com código 0.
- MSAA 1× (`MSAAValue` 1 na configuração da pasta de prova), sessão
  `20261110-013318-34d5b3`: mesmo roteiro, saída com código 0. A captura não
  distingue visualmente 1× de 4×; a contagem de amostras não foi lida do log.
- Abertura de arquivo por `shiplua_goto_file_select` e `shiplua_open_file 0`:
  4 de 4 passaram neste executável (as duas sessões acima e
  `20261110-013431-396040`, `20261110-013508-abb93e`). O crash em
  `Randomizer_SetSpoilerLoaded` só apareceu uma vez, no primeiro executável.
  Não foi reproduzido nem explicado.
- A configuração da pasta de prova voltou para MSAA 4×.

Seguem sem cobertura: build limpo por CMake, MSAA 2× e 8×, Shadow Temple, água
do Lake Hylia em quadro, host sem mods, CTest/WARP da árvore nova e custo
somado dos passes.

## Atualização — 10/11/2026 — commits locais

Commit autorizado pelo mantenedor em 10/11. Sem push.

- libultraship, branch `agent/GFX-UNIFY-001`: `b44b22b8` (sobre `dc49904b`).
- Host, branch `agent/GFX-UNIFY-001-host`: `d1415e064` (sobre `ea5defb17`),
  36 arquivos, com o ponteiro do submódulo em `b44b22b8`.
- As seções "Commits" e "Estado" acima descrevem a situação anterior a estes
  commits.
- Este handoff e o claim seguem sem commit em `FOGREMASTER-001-core`.

## Atualização — 10/11/2026 08:30 — edições do Codex de 10/11 integradas (sem commit)

- Trazidos da SHADERPACK-001 (trabalho do Codex): `WorldPass.cpp`,
  `GeometryShadow.cpp/.h`, `PolicromaBridge.cpp/.h`, `PassSource.h` e
  `include/fast/world_postprocess.h`, no estado de 10/11 às 07:58.
- Aplicado `logs/shaderpack-001/policroma-fogre-solar-backend.patch` (Codex) na
  libultraship unificada. `gfx_direct3d11.cpp` e `fog_volume_shader.h` ficaram
  idênticos aos de `logs/shaderpack-001/fog-sun-temporal`.
- Ajuste meu: as três linhas que zeram `worldFogSun` no início de
  `Interpreter::Run`, que só existiam na cópia de `fog-sun-build`.
- `C:/GfxUnify/rebuild3.ps1` recompilou 7 objetos (Fast3dWindow, gfx_dxgi,
  interpreter, gfx_direct3d11, GeometryShadow, PolicromaBridge, WorldPass) e
  refez o link em `C:/GfxUnify/build2`. `soh.exe` SHA-256
  `977475242f165db8d822785cf0cdf0f2bd8b07a92d3e2eef6db45dae3bac1a7d`. O
  anterior ficou em `build2/soh-a62604bc.exe`.
- Pasta de prova com Policroma 0.5.0 e `Policroma-Kokiri-Sol.zip` pré-selecionado
  (o 0.1.0 foi para `C:/GfxUnify/playable-old-mods`).
- Sessão `logs/playtest/20261110-082644-f4635f`, MSAA 4×: Kokiri com
  `Fast3D fog solar=1`, depois 2 e 0 pela CVar `gDeveloperTools.FogSunTest`,
  alvo `960x506 R16_FLOAT`; Lost Woods voltou a `solar=1`; sem `[error]`;
  saída com código 0.
- Sem cobertura nesta rodada: MSAA 1×, sombra de luz pontual (packs de vidro e
  de duas luzes, no aquário), medição por pixel como a do Codex.

## Atualização — 10/11/2026 08:45 — módulos de água e vegetação (subagentes Codex)

Dois `codex exec` (gpt-6.1-sol, esforço alto) escreveram módulos isolados em
C++20, sem integração no jogo. Cópias em `logs/gfx-unify-001/codex-agua` e
`logs/gfx-unify-001/codex-veg`, cada uma com `INTEGRACAO.md`.

- R034, água: `water::Field` (grade 128×128 de onda amortecida, dois buffers,
  CFL validada, janela que segue o jogador, `PackTextureRGBA16`) e
  `water_ripple.hlsli`.
- R047/R048, vegetação: `grass::BendField` (grade 64×64, mola amortecida,
  `PushCapsule`, `PushArc`, `PushRadial`) e `ApplyToBlade` sem alongar a lâmina.
- Conferência minha: os dois testes compilaram no MSVC 14.44 com `/W4` e
  passaram. O código dos módulos é do Codex; não o alterei.
- Nada disso roda no jogo ainda. A água precisa de entrada nova de pass
  (`WorldPass.cpp`, `PolicromaBridge.h` e o catálogo do Policroma, arquivos do
  claim ativo da SHADERPACK-001). A vegetação roda em outro host (layout
  `baf60220`, ABI de malha v3 da OOT-GRASS-HOST-001), que não está na árvore
  unificada.

## Atualização — 10/11/2026 09:05 — água ligada ao jogo (R034, sem commit)

- Novo `soh/soh/Enhancements/Graphics/WaterRipple/`: `water_ripple_field.h/.cpp`
  (Codex, sem alteração) e `WaterRipple.h/.cpp` (meu). O campo só é alocado e
  simulado quando o pack ativo declara `LinkSpanWaterRipple`.
- Eventos: `EffectSsGRipple_Spawn` e `EffectSsGSplash_Spawn`
  (`z_effect_soft_sprite_old_init.c`) chamam `WaterRipple_OnRipple/OnSplash`.
  `Play_Draw` chama `WaterRipple_Tick` (3 passos de 1/60 s por tick; reset em
  troca de cena; para após 12 s sem eventos; pausa congela).
- `WorldPass.cpp`: a reflexão aceita o cbuffer `LinkSpanWaterRipple` em b5 e a
  textura `LinkSpanWaterRippleField` em t4; `PrepareWaterRipple` cria a textura
  128×128 RGBA16F e a atualiza. Não mexi em `PolicromaBridge.h` nem no mod
  Policroma: a entrada não passa pelo manifesto.
- Pack de teste `KokiriUnboundRipple.zip` (Transmission + `InteractiveRipple` em
  `water.hlsli`, ganho 5 no gradiente). Scripts e ZIP em
  `logs/gfx-unify-001/agua-integracao/`.
- `C:/GfxUnify/rebuild4.ps1`: 5 objetos e link. `soh.exe` SHA-256
  `f099f8f7cf48b58055eb5e1e2e23be8b3d866841e9a53375324555254ada496b`, 60.792
  símbolos. Depois do build só mudou a indentação de uma linha em `z_play.c`.
- Prova, MSAA 4×, Lake Hylia: pack-sonda mostrou o campo ativo e variando em
  torno do Link (`20261110-085908-9360f0`); com o pack normal, a superfície
  distorce atrás do Link nadando e acalma com ele parado
  (`20261110-090003-851dfa`). Troca para Kokiri sem erro, saída com código 0.
- Limites: prova só visual, sem medição de propagação nem de amortecimento em
  jogo; um único plano Y por vez (o último evento escolhe); sem máscara de
  margem; a geometria da água não se desloca (R033 segue separado); os ganhos
  de impulso foram escolhidos a olho; MSAA 1× não repetido.
- O claim da SHADERPACK-001 cobre `WorldPass.cpp`: esta versão diverge da do
  Codex e precisa de merge quando ele integrar.

## Atualização — 10/11/2026 09:10 — pack de antialiasing (R071, parte de R070)

- Subagente Codex escreveu `PolicromaSMAA.zip`: quatro passes HLSL (arestas,
  pesos analíticos sem as tabelas do SMAA, mistura de vizinhança, RCAS 0,20).
  Fontes, scripts e notas em `logs/gfx-unify-001/codex-aa`. Validação dele:
  4/4 compilam como `ps_4_0` e passam na reflexão; referência em CPU.
- Conferência minha: o host unificado aplicou o pack em MSAA 1×
  (`Shader pack DX11 aplicado: PolicromaSMAA.zip (1920x1012, MSAA 1x, 4
  passes)`), imagem íntegra no Lake Hylia, saída com código 0. Sessão
  `logs/playtest/20261110-090647-fa10cb`.
- Sem comparação A/B com o pack desligado, sem medição de custo e sem teste em
  movimento. Não é o SMAA de referência; R070 fica só com a nitidez (sem EASU
  nem upscale). Um pack por vez: não combina com o pack de mundo.

## Atualização — 10/11/2026 09:20 — vegetação no provider, só em cópia (R047/R048)

- Subagente Codex ligou `grass::BendField` a uma cópia do provider da fase V:
  campo por mundo, reset de cena, cápsula do corpo, golpes, mola, dobra
  desligável. Explosões ficaram como TODO. Entrega em
  `logs/gfx-unify-001/codex-veg-provider` (`PATCH.diff`, `NOTAS.md`).
- Validação dele: 61/61 testes no g++, provider só com `-fsyntax-only`.
- Não conferi no MSVC, não gerei DLL nem pacote, e não há prova em jogo: o
  provider roda no host da OOT-GRASS-HOST-001 (layout `baf60220`), fora da
  árvore unificada. Os originais em `LINK-GRASS-003` não foram tocados.

## Atualização — 10/11/2026 — segundo par de commits locais

Commit autorizado pelo mantenedor em 10/11. Sem push.

- libultraship, `agent/GFX-UNIFY-001`: `05aba673` (backend solar da névoa),
  sobre `b44b22b8`.
- Host, `agent/GFX-UNIFY-001-host`: `cbfd5c7e4` (sombras de luz pontual do
  Codex, água R034, ponteiro do submódulo em `05aba673`), sobre `d1415e064`.
- O `soh.exe` provado (`f099f8f7…`) foi linkado antes de um ajuste de
  indentação em `z_play.c`; o resto do conteúdo commitado é o que rodou.
- Ficam fora do commit: o pack de antialiasing e o patch da vegetação, que vivem
  em `logs/gfx-unify-001/`, e este handoff e o claim.

## Atualização — 10/11/2026 10:15 — vegetação em jogo e céu (R047/R048, R027/R052)

- Vegetação: o patch do Codex (`logs/gfx-unify-001/codex-veg-provider`) foi
  compilado no MSVC a partir de uma cópia da fonte
  (`logs/gfx-unify-001/grass-bend-src`, build em `grass-bend-build`); CTest 1/1
  e os 61 testes do core no MSVC. Pacote
  `logs/gfx-unify-001/Hyrule-Field-Dynamic-Vegetation-0.8.1-bend-layout-baf60220.shipmod`
  (o 0.8.0 com a DLL trocada).
- Prova no host da OOT-GRASS-HOST-001 (`soh.exe` 2DB617ED…), numa cópia do
  runtime em `logs/gfx-unify-001/grass-runtime`, pelo harness da GRASS com
  input de teclado (cópia em `logs/gfx-unify-001/agua-integracao/grass-bend-test.ps1`).
  Sessões `grass-bend-1` e `grass-bend-2`, ambas válidas: `bend=1`,
  `bend_steps` avança 6 por tick, `bend_arcs=1` depois do golpe,
  `render_fail=0`, `draw_per_plant=0`. Na corrida pela grama ela abre em volta
  do Link; parado, volta a ficar em pé. Prova visual por captura, sem A/B com a
  dobra desligada e sem medição de custo.
- Céu: o Codex escreveu `KokiriUnboundSky.zip` (Rayleigh/Mie, perspectiva
  aérea, luz traseira na folhagem; `logs/gfx-unify-001/codex-sky`). O host
  unificado aplicou o pack (2 passes, MSAA 4×) em Hyrule Field e Kokiri sem
  erro, saída 0 (sessão `20261110-101026-955008`). Só de dia: pôr do sol e
  noite não foram vistos em jogo, só na referência em CPU do Codex.

## Atualização — 10/11/2026 10:20 — mipmaps e anisotropia (R018, sem commit)

- Patch do Codex (`logs/gfx-unify-001/codex-mip/PATCH.diff`) aplicado na
  libultraship unificada: `mip_gen.h/.cpp` (box filter com alpha ponderado e
  cobertura de recorte preservada), sampler MIP_LINEAR com anisotropia,
  `default.shader.hlsl` com LOD no 3-point, CVars `gSettings.TextureMipmaps`
  (padrão 1) e `gSettings.TextureAnisotropy` (padrão 8). Testes dele: 35 casos
  CPU e 64 compilações HLSL.
- `C:/GfxUnify/rebuild5.ps1`: 8 objetos (5 da libultraship, incluindo
  `mip_gen`, e GeometryShadow/PolicromaBridge/WorldPass, que incluem o header
  alterado) e link. `soh.exe` SHA-256
  `2ad569a748c2cc8a242d0adbfb6ff2bcc8363e33f0203016b46a2c84c9440091`.
- O shader vive no `soh.o2r`: `C:/GfxUnify/patch_o2r_shader.py` trocou só a
  entrada `shaders/directx/default.shader.hlsl` na pasta de prova (original em
  `C:/GfxUnify/playable-old-mods/soh.o2r.orig`). Não foi gerado por
  GenerateSohOtr.
- Prova em Hyrule Field, MSAA 4×, sessão `20261110-101641-665394`: variância do
  laplaciano no chão distante 369 com mipmaps e 1032 com `TextureMipmaps 0`
  (câmera quase igual, ~1° de pitch de diferença); HUD íntegro; sem `[error]`.
- Sem cobertura: OpenGL/Metal, custo de memória medido, folhagem com recorte
  vista de perto e de longe, troca de CVar sem recarregar a cena.

## Atualização — 10/11/2026 10:20 — fluido da névoa (R024/R026), só módulo

- O Codex acrescentou ao `fog::Field` advecção semi-lagrangiana (RK2 +
  MacCormack limitado) e projeção de pressão (20 iterações), com o transporte
  antigo como padrão. Entrega em `logs/gfx-unify-001/codex-fluid`. Conferência
  minha: os testes passam no MSVC (divergência 1,157 → 0,0016; massa preservada
  em 200 passos; 10.000 passos estáveis).
- Custo na CPU: 26 µs por passo no caminho antigo e 847 µs no novo (33×).
  Não integrado ao FogreMaster nem testado em jogo.
- 10:22: variante de prova do FogreMaster compilada a partir de uma cópia
  (`logs/gfx-unify-001/fog-fluid/oot-native/fogremaster`, define
  `FOGREMASTER_FLUID` que liga `Transport::SemiLagrangian` em `resetFields`;
  build em `logs/gfx-unify-001/fog-fluid-build`, CTest verde). Rodou no host
  unificado em Kokiri, sessão `20261110-102018-79005e`: dois golpes abriram a
  névoa em volta do Link (`cuts=4`) e ela voltou a fechar; sem `[error]`, saída
  0. Sem A/B com o transporte antigo e sem medição do custo no quadro. A pasta
  de prova voltou ao FogreMaster 0.25.0 original.

## Atualização — 10/11/2026 10:50 — sombras do sol em cascata (R012, sem commit)

- O Codex fez até 3 cascatas: divisão log/linear da profundidade, esfera
  envolvente com snap ao texel, atlas 3072×1024 e cbuffer `LinkSpanSunShadow`
  estendido. Packs com o tamanho antigo seguem válidos e veem a cascata 0. A
  CVar é `gDeveloperTools.SunCascades` (padrão 3, 1 = comportamento antigo). A
  entrega está em `logs/gfx-unify-001/codex-csm`, com o pack
  `KokiriUnboundCascades.zip`.
- Aplicação minha no host: `git apply --directory=soh/soh/Enhancements/Graphics/ShaderPacks`
  em GeometryShadow.cpp/.h e WorldPass.cpp, mais o novo `SolarCascades.h`.
  Build manual (2 objetos + link) gerou o exe `87BC289B…`.
- Prova em jogo, MSAA 4×, sessão `20261110-104009-d7aaab`:
  - o log registra `mapa de geometria … 3072x1024`;
  - em Hyrule Field de dia, a 3 cascatas a encosta distante recebe sombra que
    não aparece com 1 cascata, porque fica fora do mapa único (diferença média
    de 7 níveis de luminância no quarto superior da tela; recorte
    `csm-field-hill-c3-top-c1-bottom.png`);
  - perto de Link não há diferença visível;
  - sem `[error]` e saída 0.
- Kokiri estava à noite, então lá não houve comparação útil.
- Sem cobertura: tremor ao girar a câmera, custo por cascata, transições de
  hora, pack antigo de 64 bytes no host novo.

## Atualização — 10/11/2026 13:30 — águas rasas na ondulação (R035/R042, sem commit)

- O Codex acrescentou a `water::Field` um modo de águas rasas linearizadas: velocidades nas faces, transporte upwind pela corrente base (R042), conservação de volume e empacotamento opcional do fluxo X/Z no canal A. A onda amortecida continua sendo o padrão. A ponte ganhou `WaterRipple::Configure`.
  - Entrega em `logs/gfx-unify-001/codex-swe`.
  - Testes g++ verdes: conservação, √(gH), 10.000 passos, determinismo.
  - Custo medido: 0,67 ms por Step+Pack em 128².
- Aplicação minha:
  - os quatro fontes do patch;
  - a CVar `gDeveloperTools.WaterSolver` (0 = onda amortecida, 1 = águas rasas), lida no `WaterRipple_Tick`, que chama `Configure` na troca.
  - Exe `B6C3C59D…`.
- Prova com o pack-sonda em Lake Hylia, MSAA 4×, sessão `20261110-132740-f8e687`:
  - com 1, anéis e esteira em volta do Link e fundo neutro (`swe-probe-shallow`);
  - com 0, no mesmo percurso, a janela inteira desce para altura negativa (`swe-probe-damped`), o desvio que o modo novo elimina;
  - sem `[error]`.
- Sem cobertura:
  - o pack normal com o modo novo;
  - o fluxo no canal A, que nenhum pack consome;
  - corrente de rio em cena real.

## Atualização — 10/11/2026 13:40 — chuva e molhamento (R030, sem commit)

- O Codex criou `soh/soh/Enhancements/Graphics/Weather/`:
  - `wet_surface_state.h`, unidade pura: sobe 0,08/s sob chuva, seca 0,01/s, congela na pausa, zera em troca de cena ou skybox e em interior;
  - `WetSurface.cpp`, ponte: lê `envCtx.unk_EE[1]`, `gWeatherMode`, `sLightningFlashAlpha` e o vento;
  - `LinkSpanWeather` em b6 no `WorldPass.cpp`;
  - a chamada `WetSurface_Tick` no `z_play.c`;
  - o pack `KokiriUnboundWet.zip`, com película escura, especular, poças procedurais e anéis.
  - Entrega em `logs/gfx-unify-001/codex-wet`.
- Ajustes meus:
  - include de CVar trocado para `libultraship/bridge/consolevariablebridge.h`;
  - `soh_WetSurface.rsp` criado e `WetSurface.obj` posto no `link.rsp` (backup `link.rsp.bak-wet`).
  - Exe `7C5E62BE…`.
- Prova em Hyrule Field, MSAA 4×, sessão `20261110-133540-adb3d3`, com o comando de console `rainstorm 1`:
  - depois de ~20 s, o chão ganha poças com reflexo e brilho (`wet-field-rain20s`);
  - com `set gDeveloperTools.Wetness 0` elas somem na hora (`wet-field-rain-off`);
  - sem `[error]`.
- A comparação não é limpa: nesse intervalo anoiteceu.
- As poças estão grandes e manchadas na encosta. O ajuste artístico fica pendente.
- Sem cobertura: Kakariko, secagem, pausa.

## Atualização — 10/11/2026 13:40 — HDR e exposição (R013), só entrega

- O Codex entregou mundo linear FP16, redução de log-luminância até 1×1, adaptação claro/escuro com histórico persistente entre quadros (`"persistent"`, `"size"`, `history:`), ACES e saída SDR.
  - Entrega em `logs/gfx-unify-001/codex-hdr`.
  - Testes puros verdes e 18 compilações ps_4_0 com D3DReflect.
- Não integrado, por dois motivos:
  - usa b6 para `LinkSpanHistory`, que conflita com `LinkSpanWeather` e precisa ir para b8;
  - o pack só carrega pela nova `LinkSpan_GetPolicromaBridgeV2`, que o provider Policroma (repositório de exemplos) ainda não chama.

## Atualização — 10/11/2026 13:55 — GI em espaço de tela, SH e SSS (R008/R009/R017), só pack

- O Codex fez o pack `KokiriUnboundGI.zip`, sem mexer no host:
  - GI difusa em meia resolução, com filtro bilateral;
  - ambiente SH L2 sintético;
  - SSS opcional, desligado por padrão.
  - Entrega em `logs/gfx-unify-001/codex-gi`.
  - Validação: 15 compilações ps_4_0 e harness numérico.
- Prova em Hyrule Field de dia, MSAA 4×, sessão `20261110-135042-f1e250`:
  - o log mostra `aplicado … 5 passes`;
  - a mesma vista com só cascatas (sessão de 10:40) fica em média 4,6 níveis de luminância abaixo, ganho distribuído pela tela;
  - sem `[error]` e saída 0.
- A primeira tentativa (`20261110-134814-504a94`) caiu na seleção de arquivo, em `Rando::Context::IsSeedGenerated` via `DrawSeedHashSprites`, antes de carregar a cena. É instabilidade do roteiro automático, não do pack: esperar 60 frames entre `shiplua_goto_file_select` e `shiplua_open_file` evitou a queda nas três sessões seguintes.
- Sem cobertura: A/B na mesma sessão, interiores, custo de GPU.

## Atualização — 10/11/2026 14:00 — decals de impacto (R063, sem commit)

- O Codex criou `soh/soh/Enhancements/Graphics/Decals/`:
  - `decal_pool.h`, anel de 32 marcas;
  - `ImpactDecals.cpp`, com linha de colisão contra a cena;
  - `LinkSpanDecals` em b7 no `WorldPass.cpp`;
  - os ganchos de golpe (`z_player.c`, `func_80842DF4`) e de explosão (`EffectSsBomb2_Spawn*`);
  - o reset no `Play_Init`/`Play_Destroy`;
  - o pack `KokiriUnboundDecals.zip`.
  - Entrega em `logs/gfx-unify-001/codex-decal`.
- Ajustes meus:
  - `soh_z_player.rsp` e `soh_ImpactDecals.rsp` criados, `Z_PLAYER.OBJ` trocado no `link.rsp` (`C:/GfxUnify/wire_decals.py`, backup `link.rsp.bak-decal`).
  - O primeiro link falhou com `LNK1318`, porque C: tinha 26 MB livres. Movi seis backups de exe, o PDB antigo e a pasta `C:/GfxUnify/build` para `logs/gfx-unify-001/exe-backups` e `build-v1-C`.
  - Exe `A1F696E9…`.
- Em jogo, sessão `20261110-135849-be3a71`:
  - o pack carregou, sem `[error]` e com saída 0;
  - um risco escuro em zigue-zague apareceu no chão depois de golpes contra o paredão, mas o A/B com a CVar não ficou limpo: a câmera girou, e desligar a CVar parece limpar as marcas;
  - uma repetição com câmera fixa à noite não mostrou diferença atribuível.
- **A marca não está confirmada em jogo.**

## Atualização — 10/11/2026 14:25 — fronteira mundo/HUD e dynres ativo (R069/R070, sem commit)

- O Codex entregou a fronteira em `logs/gfx-unify-001/codex-hudb`:
  - na libultraship: `PATCH-lus.diff`, com `include/fast/world_presentation.h`, `world_presentation_gate.h` e `Fast3dWindow.cpp`;
  - no host: `graph.c` abre e fecha o quadro com `FastBeginWorldPresentationFrame`/`FastEndWorldPresentationFrame`, e `z_play.c` emite o marcador `FAST_GFX_WORLD_POSTPROCESS` subcódigo 5 depois do bloco da pausa, antes de `GameInteractor_ExecuteOnPlayDrawEnd`.
- O `z_play.c` só autoriza a fronteira sem pausa, sem letterbox e sem `gDeveloperTools.DebugEnabled`.
  - O perfil de teste tinha `DebugEnabled 1`, e o log avisava que o host não tinha fronteira mundo/HUD.
  - Com `set gDeveloperTools.DebugEnabled 0`, o dynres passou a atuar.
- Meu trabalho:
  - o patch de dynres da libultraship (`dynres_controller`, `spatial_upscale_shader.h`, campos novos no interpreter e no RenderingAPI) mudou o layout de duas classes. Recompilei a clausura inteira de includes (69 objetos, `C:/GfxUnify/rebuild6.ps1`) e acrescentei `dynres_controller.obj` e `graph.obj` ao lib/link (backup `link.rsp.bak-dynres`);
  - exe `DF8C7C4D…`.
- Prova em Lake Hylia, câmera fixa, orçamento de 1 ms, MSAA 4×, sessão `20261110-141010-5af240`. Variância do laplaciano por região:

  | Captura | chão | paredão | botões HUD | rúpias | mapa |
  |---|---|---|---|---|---|
  | `DynamicResolution 0` | 4,5 | 10,6 | 121,6 | 194,9 | 64,1 |
  | `DynamicResolution 1` | 4,1 | 5,6 | 132,4 | 178,0 | 64,8 |
  | `+ SpatialUpscale 1` | 3,8 | 5,1 | 65,2 | 177,4 | 64,4 |

  - O mundo perde detalhe e o HUD mantém o seu: o mundo é renderizado em resolução menor.
  - A queda dos botões na última linha vem da etiqueta "Navi", que sumiu nessa captura.
  - Numa captura anterior, no pôr do sol, a placa caiu de 1050 para 38 e a torre de 1024 para 101.
  - Pausa (START) e volta renderizaram normalmente com o dynres ligado. Sem `[error]`, saída 0.
- Sem cobertura: caixa de texto, transições de cena, custo medido do controlador e alvos auxiliares do HUD.

## Atualização — 10/11/2026 14:40 — HDR com histórico e ponte V2 (R013, sem commit)

- O Codex entregou em `logs/gfx-unify-001/codex-hdr2`:
  - no host: `PATCH-host.diff`, com `PackHistory.h`, `PackManifest.h`, `PassSource.h`, `PolicromaBridge.*` e `WorldPass.cpp` (histórico em b8);
  - no provider: `PATCH-provider.diff`, com a ponte V2 preferida e fallback para V1;
  - o pack `KokiriUnboundHDR.zip`.
- Meu trabalho:
  - patch do host aplicado com `git apply --directory=…/ShaderPacks` (backup em `logs/gfx-unify-001/pre-hdr-backup`), recompilados `WorldPass` e `PolicromaBridge`;
  - DLL do provider compilada por CMake em `logs/gfx-unify-001/policroma-v2-build` (layout `875d1455`);
  - DLL reempacotada no shipmod com `C:/GfxUnify/repack_policroma.py`; o original ficou em `playable-old-mods/Policroma-0.5.0-v1.shipmod`.
- **Defeito 1, calibração:** a chave 0,18 é absoluta e o conteúdo do OoT é display-referred.
  - Média geométrica linear medida: casa 0,052, Kokiri de dia 0,054, Lost Woods 0,011.
  - O pack aplicava ~3,4× na casa e em Kokiri e 8× no Lost Woods, e a imagem ficava lavada.
  - Brilho médio do mundo em Kokiri: 136,9 no pack original contra 67,4 com o HDR desligado.
- **Defeito 2, adaptação travada:** o histórico 1×1 era FP16, cujo ulp é 0,0039 para log2 entre 4 e 8.
  - Com τ escuro, o passo por quadro (gap × 0,0104) fica abaixo de meio ulp quando o gap é menor que ~0,19 stop.
  - Prova sem névoa, sessão `20261110-142937-a41dd4`: o adaptado ficou cravado em −4,20 por 5 s, enquanto o atual era −4,33 e −4,45.
- Medição: variante sonda que pinta a exposição e os dois logs num canto de 96×96 (`C:/GfxUnify/read_probe.py`).
  - O FogreMaster desenha névoa por cima da saída do pack e contamina a sonda, então as provas foram feitas com ele fora da pasta. Ele já foi devolvido.
- Correções minhas:
  - **host:** `WorldPass.cpp` cria alvos persistentes de até 64×64 em `R32G32B32A32_FLOAT`; o histórico de tela cheia continua FP16. Exe `B049F8DB…`.
    - Prova, sessão `20261110-143741-82dfb8`: o pack original do Codex passa a convergir (adaptado = atual em Kokiri e na vista do chão).
  - **pack:** exposição relativa a uma referência (log −4,3), adaptação parcial de 0,5, faixa de 0,5× a 2×, curva identidade até 0,8 com ombro até o branco, e passo mínimo de 0,6 stop/s.
    - Gerado por `make_hdr_variant.py final`. Variantes e scripts em `logs/gfx-unify-001/hdr-variants`.
    - Instalado como `shaderpacks/KokiriUnboundHDR.zip` (`D9700123…`) e selecionado.
- Prova da versão calibrada, sessões `20261110-143109-e0c42f` (calib) e `20261110-143300-1ea405` (HDR desligado):

  | Cena | exposição | brilho, HDR off | brilho, calib |
  |---|---|---|---|
  | casa | 1,04 | 71,0 | 72,1 |
  | Kokiri | 1,04 | 67,4 | 69,1 |
  | Lost Woods | 2,01 (teto) | 37,7 | 54,9 |

  - A troca de cena reinicia o histórico no primeiro quadro (adaptado = atual).
  - `PackHistory 0` desliga o histórico, e voltar a 1 reinicia.
  - O adaptado alcança o atual em ≤10 quadros depois de girar a câmera.
  - Conferência final com a névoa, sessão `20261110-143938-9ae7e3`: 6 passes, saída 0.
- Sem cobertura:
  - 30/144 FPS e fades;
  - HUD durante a adaptação;
  - host V1 rejeitando o pack, que exigiria um exe antigo com a DLL nova;
  - debug layer e custo de GPU.

## Atualização — 10/11/2026 15:55 — decals provados em jogo (R063, sem commit)

- Exe `B049F8DB…`, sem recompilar. A tentativa das 14:00 não mostrou a marca por dois motivos:
  - a câmera travada pelo MCP (`camera_set` com `mode=free`) impede o Link de golpear: o B não faz nada. Golpear com `mode=normal` e travar a câmera só depois;
  - o primeiro alvo foi uma raiz inclinada, onde o Link fica preso e o golpe não sai.
- Diagnóstico: variante `KokiriUnboundDecals-probe.zip` (`C:/GfxUnify/make_decal_variant.py`, cópia em `logs/gfx-unify-001/decal-variants`).
  - Canto 96×96: R = quantidade/32, G = versão ABI, B = capacidade anunciada.
  - A caixa do projetor aparece em roxo e o padrão em magenta.
  - Sessão `20261110-154932-4a6bcd`, Kokiri, de dia, FogreMaster fora da pasta.
- Resultado com a sonda:
  - antes de qualquer impacto: 0 marcas, versão 1, capacidade presente;
  - bomba gerada com `spawn 16 0 800 0 720` em chão plano: **1 marca**, uma estrela de fuligem centrada no ponto e alinhada ao piso;
  - 3 golpes contra o tronco em (≈960, 0, 600): **6 marcas** (dedup de meio raio por 0,18 s), na face atingida;
  - o Link, na frente da parede, encobre a marca corretamente: chapéu e escudo não recebem pigmento;
  - depois de ~60 s: 0 marcas, ou seja, a espada expira (25 s) e a bomba também (45 s).
- A/B com o pack real `KokiriUnboundDecals.zip`, mesma câmera, `ImpactDecals 1` → `0`, sessão `20261110-155732-47838d`:
  - **bomba:** o diff fica isolado no disco de fuligem (fora dele, só partículas, Link e HUD animado). Brilho da região −9,8% (43,4 contra 48,1);
  - **espada:** risco escuro irregular, isolado no diff junto ao chapéu do Link, mas discreto: pigmento escuro sobre casca escura, raio 12;
  - desligar a CVar limpa as marcas no tick seguinte;
  - sem `[error]`, saída 0.
- Sem cobertura em jogo: pausa congelando a idade, troca e recarga de cena, mais de 32 marcas, troca para pack sem b7, custo de GPU. Esses casos têm só os testes de unidade do Codex.
- Qualidade, para ajuste no pack: a marca de espada é pouco visível em superfície escura. Opções: raio maior, pigmento menos escuro com borda clara, ou um realce especular no corte.
- Runtime restaurado: FogreMaster de volta, `KokiriUnboundHDR.zip` selecionado, sonda fora de `shaderpacks`.

## Atualização — 10/11/2026 16:35 — terceiro par de commits locais e pack unificado

Commit autorizado pelo mantenedor em 10/11 ("você decide o próximo passo"). Sem push.

- libultraship, `agent/GFX-UNIFY-001`: `e587e4e1` (mipmaps R018, dynres e fronteira mundo/HUD R069/R070), sobre `05aba673`.
- Host, `agent/GFX-UNIFY-001-host`: `05e61f8e9`, sobre `cbfd5c7e4`. Contém:
  - cascatas R012;
  - águas rasas R035/R042;
  - molhamento R030;
  - decals R063;
  - fronteira mundo/HUD;
  - HDR R013 e o FP32 do histórico;
  - ponteiro da libultraship.
- Antes do commit:
  - o código desta tarefa passou no clang-format 14 (`.tools/clangfmt14`), três passadas, sem CRLF. As bases do upstream já estavam formatadas, então só o código novo mudou;
  - os 17 arquivos formatados recompilaram numa pasta à parte (`C:/GfxUnify/compile_check.ps1`).
  - O exe provado (`B049F8DB`) é anterior à formatação, que só mexeu em espaço.
- Corrigido um comentário com mojibake do Codex em `z_player.c`.

**Pack unificado `KokiriUnboundFull.zip`** (`9CE32984`), fonte em `logs/gfx-unify-001/unified/pack`, gerado por `unified/build_pack.py`.

- Base Cascades, mais GI, molhado, decals e HDR calibrado. O `unbound.hlsl` foi fundido à mão; o merge de 3 vias deixou conflitos aninhados nas saídas antecipadas:
  - uma saída única `passthrough` exige ausência de efeito de área, céu, molhado e decals;
  - a saída do mundo é em luz linear.
- O host e o provider aceitam no máximo 8 passes, e o primeiro zip tinha 9; o provider recusou com "O manifesto exige version 2 e de 1 a 8 passes". Ficou com 8:
  - o medidor passou a 32×32 (`KOKIRI_METER_TILES`);
  - a exposição reduz a grade inteira direto, sem o passe 8×8.
- Ordem dos passes: contact, gi, gi_filter, diffuse, world, log, exposure, display.
- Marca de espada refeita: sulco claro (×2,3 em luz linear, `KOKIRI_SWORD_GROOVE_GAIN`) com borda escura (×0,42). Antes era só pigmento escuro, que sumia na casca.
- Validação estática: `unified/validate_pack.py` reusa o compilador do Codex. Os 8 passes compilam em `ps_4_0` estrito com avisos como erro, com e sem as capacidades do host. Slots b6/b7/b8 sem colisão.
- Em jogo, sessão `20261110-162142-56fbd0`, com o FogreMaster presente:
  - log: `aplicado … 8 passes`, sem `[error]`, saída 0;
  - bomba em Kokiri: fuligem no A, ausente no B, região −8,6%;
  - espada: sulco claro em zigue-zague com borda escura, visível no A e isolado no diff;
  - chuva em Hyrule Field (`rainstorm 1`, ~20 s): com o molhado, a ponte ganha reflexo de céu e perde contraste, estável entre duas capturas. Desligado, as capturas oscilam porque o HDR readapta a exposição.
  - Em Kokiri o molhado não atua: só molha sob os skyboxes da lista `ExposedSky` (`WetSurface.cpp`). Há relâmpagos clareando o tronco nas duas condições.
- Selecionado em `C:\GfxUnify\playable`. `gDeveloperTools.Wetness` voltou a 1: estava 0 desde a prova do R030.
- Sem cobertura: GI e HDR comparados com os packs isolados na mesma vista, custo de GPU dos 8 passes, interiores.

## Atualização — 10/11/2026 16:40 — R029 poeira e vaga-lumes (só pack, sem commit)

Trabalho meu, sem Codex (cota de 5 h esgotada até 18:25).

- `unified/pack/shaders/lib/motes.hlsli` (novo), chamado em `unbound.hlsl` depois da atmosfera, nos dois caminhos (área Unbound e área com céu).
- Como funciona:
  - grade 3D fixa no mundo, célula de 46 unidades. O raio de cada pixel percorre a grade por DDA (Amanatides-Woo), no máximo 28 células, até a superfície ou 520 unidades;
  - cada célula tem uma partícula com probabilidade 0,38 (hash da célula). A posição base fica dentro da célula; a deriva senoidal de amplitude 0,17×célula nunca cruza a borda, então a busca por célula basta;
  - tempo: `SceneData[0].z` / 20 (ticks de jogo), o que congela na pausa;
  - dia: poeira na cor do sol, só onde o sol chega (`SunOcclusion` no centro da partícula), mais forte contra o sol (`pow(dot(raio, sol), 8)`);
  - noite: 22% das partículas viram vaga-lumes verdes que piscam;
  - perto da câmera ela some: fade de 24 a 60 unidades (`KOKIRI_MOTE_NEAR`), porque a sonda mostrou que a 20 unidades ela vira mancha de lente;
  - longe, a pegada mínima de 0,7 px conserva energia (raio²/pegada²), então não cintila.
- Nenhum passe novo: o pack continua com 8.
- Validação estática: `validate_pack.py`, 8 passes em `ps_4_0` estrito, com e sem capacidades do host.
- Sonda `KokiriUnboundMotesProbe.zip` (`C:/GfxUnify/make_motes_probe.py`, cópia em `logs/gfx-unify-001/decal-variants`): poeira magenta ×11 com raio 1,6; metade das partículas vira vaga-lume com noite forçada.
- Em jogo com a sonda, sessão `20261110-163441-55c9f3`, Kokiri de dia:
  - as partículas aparecem separadas das faíscas vanilla de Kokiri (brancas, em estrela);
  - o HUD fica por cima delas;
  - deriva: em 12,5 s com a câmera parada, a poeira andou poucos pixels e os vaga-lumes acenderam e apagaram;
  - presas ao mundo: girando a câmera, poeira e tronco deslocam ~250 px juntos.
- Em jogo com o pack real `KokiriUnboundFull.zip` (`348A463E`), sessão `20261110-163722-eded70`, mesma vista: pontos quentes de 1–2 px, discretos. Comparação lado a lado em `compare-probe-vs-full.png` nessa sessão.
- Nas três sessões: sem `[error]`, saída 0.
- Sem cobertura:
  - noite de verdade (sem comando de hora; só a noite forçada da sonda);
  - custo de GPU do DDA;
  - interiores;
  - vento. O `WetSurface` zera o vento fora de `ExposedSky` e só publica o valor instantâneo. Somar `vento × tempo` no shader faria a poeira pular a cada troca de vento. Acoplar o vento exige o host publicar um deslocamento integrado (pendência de host).
- Ajuste em aberto: a poeira real pode ficar mais visível (`KOKIRI_MOTE_DUST` 0,55, raio 0,45) se o mantenedor quiser feixes mais evidentes.

## Atualização — 10/11/2026 19:25 — vento R054, folhas R049/R050, destroços R057/R058, gorro R059/R060 (host)

### Autoria

- **Codex** (`gpt-6.1-sol`, esforço alto, três tarefas paralelas em `logs/gfx-unify-001/codex-debris`, `codex-leaves` e `codex-hat`):
  - as unidades puras `Debris/rigid_debris.h`, `Leaves/leaf_sim.h` e `Cloth/hat_chain.h`;
  - a cola C++ `PersistentDebris`, `DetachedLeaves` e `HatPhysics`;
  - os ganchos em `z_effect_soft_sprite_old_init.c`, `z_en_kusa.c`, `z_en_wood02.c` e `z_player_lib.c`;
  - os testes puros e de cola com stubs, e as `NOTAS.md`.
- **Meu**:
  - R054 `WindField`: `Weather/wind_field.h`, `WindField.h/.cpp`, b6 com 4 vetores em `WorldPass.cpp`, `wind.hlsli`, advecção da poeira, e a lista `AmbientSky`, que deixa a brisa só sob céu aberto;
  - a aplicação dos patches e o merge à mão em `z_play.c` (tick do vento, destroços e folhas antes da captura, desenho dentro dela);
  - os ajustes aos headers reais: `macros.h`/`variables.h`, `uintptr_t` no `gSPSegment`, `(Gfx*)` na DL OTR, e o `DrawBody` fora do namespace anônimo. Dentro dele, a declaração local do `OPEN_DISPS` saía com ligação C++ e dava LNK2001;
  - clang-format 14;
  - as duas correções de comportamento achadas em jogo (abaixo);
  - os logs de diagnóstico atrás de CVar, padrão 0: `gDeveloperTools.PersistentDebrisLog` e `gDeveloperTools.HatPhysicsLog`.

### Correções achadas em jogo

1. **Destroços**: nenhum caco entrava no pool. A cola exigia `objectCtx.status[slot].segment != NULL`, mas o SoH não faz DMA de objeto, então o segmento é nulo e o recurso vem pelo caminho OTR. O `EffectSsKakera_Draw` vanilla usa o segmento assim mesmo. A exigência saiu. O `Cull` continua revalidando slot, carga e o mesmo ponteiro de segmento.
2. **Folhas**: a ponta `gCuttableShrubTipDL` é uma lâmina em pé, no eixo +Y. A escala Y de 0,15 a encolhia e deixava as normais na horizontal, e a folha saía cinzenta sob o sol. Agora ela é deitada com `Matrix_RotateX(-90°)` e escala uniforme, numa faixa maior (0,14–0,24; a ponta vanilla vai de 0,15 a 0,42).

### Build

- Híbrido em `C:\GfxUnify\build2`.
- A base sumiu em 10/11 (`LNK1181`). Refeita com `rebuild_base.py`: 1172 objetos, `/Zc:inline`, sem `/Z7`, 905 MB.
- Scripts `build_r057*.ps1`, todos com link 0.
- Exe final `F2F96C57`, instalado em `C:\GfxUnify\playable`. O anterior, `F98B58DA`, está em `logs/gfx-unify-001/exe-backups`.

### Padrão das CVars

- `PersistentDebris`, `DetachedLeaves` e `HatPhysics` agora vêm com **padrão 0** (opt-in): sem shaderpack, eles mudam o visual vanilla, o que fere a regra OOT-VANILLA-001 (sem mods = upstream).
- `ImpactDecals`, `Wetness` e `WindField` seguem em 1, porque só aparecem através do pack.
- No `playable`, os três estão ligados pela config.
- Smoke do exe final (sessão `20261110-192343-f2b34b`): cacos no chão depois de quebrar um pote, sem `[error]`.
- As provas acima foram feitas com os builds intermediários, com o padrão ainda em 1. Entre eles e o final mudou só esse literal.

### Provas em jogo

Todas as sessões terminaram sem `[error]` e com saída 0.

- **R054, interior**, sessão `20261110-190245-daf388`: o log dá `cena 0x34 skybox 7 … efetiva 0` na casa do Link e `cena 0x51 skybox 1 … efetiva 40` em Hyrule Field.
- **Folhas**:
  - primeira versão (achatada): Kokiri, sessão `190245`, 12 folhas pousadas, mas cinzentas;
  - versão corrigida: Kakariko, sessão `20261110-191547-c37f9c`:
    - `leaves-v2-air.png`: lâminas verdes no ar;
    - `leaves-v2-landed2.png`: pousadas planas aos ~2,5 s;
    - aos ~8,5 s tinham sumido, como manda o tempo de vida (6 s + 1,5 s de fade);
  - CVar 0: pontas vanilla (`vanilla-bush-tips.png`, sessão `190245`).
- **Destroços**, sessão `20261110-191909-b930e0`, três potes `Obj_Tsubo` (`object_tsubo`):
  - 45 cacos aceitos e desenhados (`debris-v2.png`);
  - aos 27 s, os 45 continuam ativos e dormindo (estado 1), em `debris-v2-20s.png`;
  - andar por cima move os cacos do caminho e deixa os outros no lugar (`debris-v2-walk.png`);
  - os caules do arbusto são recusados pela lista positiva;
  - CVar 0: Kakera vanilla (`pot-vanilla-0b.png`, sessão `190245`).
- **Gorro**, criança, sessão `191547`, log por tick:
  - parado: ~1,5°;
  - partida: 18–24°;
  - corrida a 110 u/s: 3–25°;
  - parada (110→20 u/s): pico de 34,6°, depois oscilação amortecida até menos de 1° em ~2 s, sem deriva;
  - `viavel` sempre verdadeiro; vento ambiente de 8–9 u/s.
  - Em captura isolada a diferença 1×0 é pequena, porque o quadro não está travado no tick. O efeito estático do vento é de 4–8° pelo projeto (arrasto 0,07 contra mola 4,9).

### Testes puros

- `test_wind_field.cpp`: PASS.
- Testes do Codex compilados contra os headers reais do host:
  - `rigid_debris`: 0 falhas;
  - `leaf_sim`: OK;
  - `hat_chain`: todos passaram.

### Sem cobertura

- Folha de árvore (`En_Wood02`): duas tentativas de rolar contra a árvore do Kakariko passaram rente. O gancho compila, mas não está provado.
- Destroços:
  - na água;
  - com bomba (o save não tem bombas);
  - acima de 64 corpos (reciclagem);
  - troca de cena;
  - pausa e FPS alto;
  - caixa pequena, pote de masmorra e `bombiwa` (só `object_tsubo` foi provado).
- Folhas na água, com ondulação.
- Gorro:
  - adulto, nado, inventário e cutscene;
  - o eixo +Y contra a malha real (risco do próprio Codex);
  - A/B travado no tick.
- Custo de CPU e de GPU.

## Atualização — 10/11/2026 19:45 — neblina com o vento da cena (R054 → R023/R024)

Trabalho meu (Claude). A cota do Codex estava apertada, então não houve delegação nesta parte.

### Decisão

- Nenhum serviço novo no host. A FogreMaster já lê o `PlayState`, então passa a ler `envCtx.windDirection`/`windSpeed` e `skyboxId`.
- As fórmulas puras do `wind_field.h` do host foram copiadas para `fog_wind.h`: base no plano, brisa ambiente sob céu aberto e rajada.
- As CVars do `WindField` vêm por `ShipOotMovementV1::get_setting_int`: `WindField` (padrão 1), `WindAmbient` (40) e `WindSpeedOverride` (-1).
- Um serviço `linkspan.oot.wind` público exigiria RFC, mudaria o layout id e forçaria recompilar os mods.

### Mudanças

Na cópia `logs/gfx-unify-001/fog-fluid/oot-native/fogremaster`, que já tinha o fluido do Codex:

- `fog_field.cpp`: o transporte padrão usava `wind[] = {±16, ±5}` fixo e agora usa `options_.windX/Z`, com padrão (16, 5). `Field::setWind(x, z)` troca só o portador, sem zerar o acumulador nem as estatísticas. Vale para os dois transportes.
- `fog_wind.h`, novo: `Base()` e `Carrier()`. Com o campo desligado no host, volta ao vento fixo da 0.25.0, sem rajada.
- `provider.cpp`, `updateWind()` por tick de simulação:
  - rajada no centro da grade;
  - relógio do vento zerado na troca de cena;
  - stats com `windbase=x,z wind=x,z` (u/s × 10).
- `main.lua`: registra no log quando a base muda.
- `CMakeLists.txt`: `FOGREMASTER_FLUID` virou opção, desligada por padrão. Com `WIND_FIELD_HOST_DIR`, os testes comparam número a número com o header do host.
- O FogreMaster canônico (`FOGREMASTER-001/oot-native/fogremaster`, sem rastreio no git e parado desde 08/11) não foi tocado.

### Build e testes

- `logs/gfx-unify-001/fog-wind-build`: MSVC Release, SDK `C:/FogM4/build/native-sdk` (layout `875d1455`), CTest 1/1.
- `fogremaster.dll` SHA-256 `65805012e24c…`.
- 12 casos `wind` novos:
  - `setWind(16,5)` igual bit a bit ao vento fixo, com golpe e recuperação;
  - sem vento, o buraco na névoa fica parado (deslocamento 0,00);
  - a 60 u/s, ele anda 60,00 unidades em 1 s;
  - base, brisa ambiente, interior parado, override e campo desligado;
  - faixa da rajada;
  - paridade exata com o `wind_field.h` do host em 4000 amostras.

### Prova em jogo

- Sessão `20261110-193906-6ffbef`, exe `F2F96C57`, Kokiri.
- Pacote 0.25.0 com a DLL e o `main.lua` trocados por `C:/GfxUnify/repack_fog_wind.py`. A original está em `playable-old-mods/FogreMaster-0.25.0-legacy.shipmod`; para voltar, `repack_fog_wind.py legacy`.
- Resultados:
  - padrão: `windbase=67,67`, ou seja (6,7; 6,7) u/s, a brisa 40 na diagonal (80, 80, 80). O `WindField` do host registrou a mesma cena com `efetiva 40`. A rajada levou o portador a 5,9–6,3;
  - `WindSpeedOverride 255`: `windbase=424,424` (60 u/s), com rajada a 50,6;
  - `WindField 0`: `windbase=160,50`, o vento fixo antigo.
- Sem `[error]`, saída 0. As CVars de teste foram removidas da config com `set_cvar.py`.
- O pacote com vento ficou instalado no `playable`.

### Sem cobertura

- Prova visual da deriva: a grade de Kokiri tem 80 u por célula e, a 60 u/s, o buraco anda menos de uma célula por segundo. As capturas `fog-wind-255-t0/t1` não mostram diferença clara.
- Shadow Temple, sala 2 (interior, vento 0), e Graveyard.
- Transporte semi-lagrangiano com vento variável em jogo.
- Custo.

### Grama

- O Codex foi lançado sobre a cópia `grass-bend-src` (0.8.1) e parado logo depois, sem entrega.
- A grama canônica está no `LINK-GRASS-003` (claim GRASS-004-008, Codex). Ela já passou pela 0.9.2 e estava sendo editada às 19:30 (`ComputeWind(seconds, worldX, worldZ, phase, strength)` próprio).
- Não editei esses arquivos.
- Para ligar o vento da cena lá, copie o `fog_wind.h` (sem o vento fixo) e o `updateWind()` do provider da neblina. O serviço `movement` serve para as CVars. A base e a rajada entram por chunk, somadas à onda atual. Com vento zero, a onda antiga fica igual.

## Atualização — 10/11/2026 23:45 — grama no host unificado com shaderpack

Detalhes completos no handoff GRASS-004-008 (`LINK-GRASS-003`), seção da mesma hora.

### O que mudou

- Grama 0.9.3: consome o vento da cena (R054). O Codex escreveu o `grass_wind.h`, o vento do core e do provider e os
  testes. Prova no host da grama: ambiente `66,66`, override `424,424`, desligado `0,0`.
- Grama 0.9.4: backend de malha por display list nativa, do Codex (`grass_mesh_backend`, `grass_mesh_batches.h`).
  Roda no host unificado sem mudar host, API ou layout id. Pacote
  `build/grass-094-unified-pkg/...0.9.4-phase-v-layout-875d1455.shipmod` (SHA-256 `b96526e8…c946`), instalado em
  `C:\GfxUnify\playable\mods`.

### Prova com `KokiriUnboundFull.zip`

- Sem falhas: `mesh_backend=native_dl`, `render_fail=0`, `mesh_overflow=0`, 0 erros no log.
- Hora fixa por `gCheats.FreezeTime` + `gGeneral.PrevTime`, trocada ao vivo com `set gGeneral.PrevTime <n>`
  (43690 = 16h, 47800 = ~17h30).
- Capturas em `LINK-GRASS-003/build/grass-094-unified-pkg/evidence-shader/`.
- A grama acompanha a luz do dia, dourada ao pôr do sol.
- **Não recebe nem projeta a sombra do sol**: a lâmina dentro da sombra do Link fica clara.
  - O ator desenha dentro de `Actor_DrawAll`, entre `ShaderPacks_CaptureWorldGeometry(1/0)` (`z_play.c:1745-1748`).
  - A causa está com o Codex (`scratchpad/codex-grass-shader`).
- Config e save restaurados do backup `C:\GfxUnify\backup-grass-shader-232803`.
- A grama 0.9.4 ficou instalada no runtime jogável (trocada pela 0.9.5 na seção seguinte).

## Atualização — 11/11/2026 00:00 — relógio da rajada (revisão do Codex) e diagnóstico da sombra

### Revisão do vento pelo Codex

A revisão está em `scratchpad/codex-wind-review/REVISAO.md`. Ela apontou 3 bugs de relógio e 1 risco de teste:

1. A grama fazia a rajada correr durante a pausa. Corrigido na 0.9.5 (handoff GRASS-004-008).
2. A neblina reiniciava a rajada ao entrar numa sala suportada (ex.: Shadow Temple, sala 2).
3. A neblina não zerava o relógio quando o campo do host era desligado e religado.
4. O teste de equivalência não pegava uma troca de sinal em Z.

### Correção na neblina (Claude)

Arquivos em `logs/gfx-unify-001/fog-fluid/oot-native/fogremaster/`. Cópia de antes em `fogremaster-before-clock-20261110/`.

- `fog_wind.h`: `fogwind::Clock`, com a mesma política de tempo do `WindField::State` do host.
- `provider.cpp`:
  - o relógio anda no topo do `update`, antes de qualquer retorno: em toda sala, com a neblina desligada e respeitando
    a pausa;
  - saiu o reinício em `resetFields` e saiu o `+= StepSeconds`.
- `fog_field_tests.cpp`:
  - buraco andando a favor do vento em ±x e ±z, o que pega o mutante do Codex;
  - relógio (pausa, salto, campo desligado, cena);
  - paridade bit a bit com o `WindField::State` real;
  - o rótulo do teste de 16,5 deixou de dizer "antigo".
- Validação:
  - MinGW `-Werror` com paridade e MSVC Release (`fog-wind-build`): CTest 1/1;
  - pacote refeito com `C:\GfxUnify\repack_fog_wind.py wind`;
  - em Kokiri, `windbase=67,67 wind=61,61`, pausa e retorno sem falha;
  - Shadow Temple, sala 2, não foi rodado em jogo.

### Sombra do sol na grama

Resumo da análise do Codex (`scratchpad/codex-grass-shader/RELATORIO.md`) no handoff GRASS-004-008.

- Pelo código, a grama recebe e projeta sombra CSM.
- A falta de contraste observada ainda não tem causa provada. Hipóteses:
  - a sombra no chão pode ser a de pé do OoT;
  - `contact` em meia resolução e upsample;
  - bias e PCF contra lâminas finas.
- Estouro da captura é improvável: o log mostra 1.315 opacos no campo.
- Próximo passo: variante de diagnóstico do pack (`contact.b`/`SunOcclusion` por pixel) com um tufo isolado e um
  bloco opaco.

## Atualização — 11/11/2026 01:00 — sombra do sol na grama: causa fechada

Material em `logs/gfx-unify-001/shadow-diag/` (geradores, ZIPs de teste, relatório e revisão do Codex) e capturas em
`LINK-GRASS-003/build/grass-095-unified-pkg/evidence-shadow-diag/`.

### Método

`make_shadow_diag.py` gera, a partir do `KokiriUnboundFull.zip`, um `world` que alterna a cada 5 s de jogo, com um
quadrado no canto marcando o modo:

- normal;
- `contact.r` filtrado, que é o que o pack aplica;
- `SunOcclusion` em resolução cheia;
- `contact.b` bruto em meia resolução.

Falsa cor: vermelho = ocluído. Tudo na mesma sessão, com câmera e hora fixas (16h). Sessão
`logs/playtest/20261111-004850-e79326`.

### Resultado

- **A grama recebe e projeta a cascata.** No modo direto:
  - a lâmina dentro da sombra do Link fica vermelha, assim como as lâminas sob a sombra do muro;
  - o chão tem as manchas das sombras das lâminas.
- **O filtro do pack perde metade:** só 47% dos pixels em sombra no modo direto continuam em sombra no filtrado (61% no
  bruto). O upsample bilateral (`FilteredShadow`) rejeita amostras nas bordas lâmina/chão, e `weights / max(0.15, …)`
  atenua o resto. Sobre o gramado, a sombra vira manchas com buracos.
- **A cascata é fraca na imagem final:** longe dos pés, o rastro do Link escurece ~9–12% (razão 0,88–0,91). O escuro
  forte (razão 0,28) fica junto aos pés e é a sombra de pé do OoT (`ActorShadow_DrawFeet`), desenhada só no polígono do
  chão. Foi ela que deu a impressão de "lâmina clara dentro da sombra".
- Também tiram contraste: a GI do `diffuse` soma luz sem olhar a sombra, e a mistura do `world` limita o escurecimento
  (`lerp(1, tint, 0.82·sombra)`).

### Correções testadas (pack, sem API, mod ou host)

`make_shadow_ab.py` alterna três variantes. Sessão `logs/playtest/20261111-005210-2a99f9`, ~16h50:

- **A:** original.
- **B:** `shadow = max(filtrado, SunOcclusion·SunDaylight·0,88)` no `world`, em resolução cheia, só na cascata. O
  contato de tela segue filtrado.
- **C:** B com `lerp(1, (0.36, 0.46, 0.60), 0.94·sombra)`.

Resultado:

- B quase não muda o quadro nesta vista.
- C mostra as sombras das lâminas no chão (manchas escuras) e escurece um pouco o rastro (razão 0,77 → 0,74).
- Imagens: `comparativo-sombra-ABC.png` e `tela-A-vs-C.png`.
- Custo de GPU de B/C (até 16 leituras a mais por pixel) não medido.
- A escolha da força é estética e fica com o usuário.
- O pack Full não foi alterado; o runtime voltou ao `KokiriUnboundFull.zip`.

## 11/11/2026 01:15 — variante C aplicada ao pack Full

O usuário escolheu a C.

### Mudança

`logs/gfx-unify-001/unified/pack/shaders/unbound.hlsl`, no `world`:

- `shadows.x = max(filtrado, SunOcclusion·SunDaylight·0,88)` quando `distance < CameraInfo.y - 1`. A cascata entra em
  resolução cheia e o contato de tela segue filtrado. O mesmo `shadows.x` alimenta a mistura, o brilho de folhagem e
  o molhado.
- Mistura `lerp(1, (0.36, 0.46, 0.60), 0.94·sombra)`. Antes era `0.82` com `(0.52, 0.65, 0.75)`.

Backup do fonte e do ZIP anterior (`KokiriUnboundFull.zip.orig`, `E8AD503A…`) em
`logs/gfx-unify-001/unified/pack-before-sombra-c-20261111/`.

### Validação

- `python validate_pack.py`: 24 PASS, 0 FAIL, cobrindo host, host sem vento e sem capacidades.
- `python build_pack.py` gera o novo `KokiriUnboundFull.zip` (`712E05F4…`, 25 arquivos). Em relação ao anterior, só
  `shaders/unbound.hlsl` difere.
- O ZIP foi instalado em `C:\GfxUnify\playable\shaderpacks\`, e o storage seleciona esse pack.

### Prova em jogo

Hora congelada em ~16h55.

- Sessão `logs/playtest/20261111-010443-b411b9`:
  - campo (yaw 210, pitch -32, distância 200): as sombras das lâminas aparecem no chão;
  - Kokiri (yaw 320, pitch -22, distância 260): a névoa e a luz dos vidros continuam dominando.
- A/C em Kokiri, mesmo enquadramento (sessão `logs/playtest/20261111-010607-d5f413`):
  - luminância média 94,9 → 95,0;
  - a parede já em sombra à direita fica com razão 0,914;
  - o resto da diferença vem da névoa animada, dos atores e dos motes (`diff-A-C-x4.png`).
  - Conclusão: C não escurece a cena inteira, só aprofunda o que já era sombra.
- Log com 0 `[error]` nas duas sessões. Runtime restaurado:
  - config sem FreezeTime, PrevTime ou InfiniteHealth;
  - save idêntico ao backup `C:\GfxUnify\backup-grass-shader-232803`;
  - `KokiriSombraAB.zip` fora de `shaderpacks/`, com cópia em `shadow-diag/`.

### Riscos e pendências

- Vale para todas as cenas de `UnboundArea`: Kokiri, Lost Woods, cemitério, Shadow Temple (0x07), 0x57 e campo
  (0x51). Só o campo e Kokiri foram vistos.
- Custo de GPU não medido. São até 16 leituras a mais do mapa de sol por pixel, fora do céu.
- Não mexi na GI do `diffuse`, que continua somando luz sem olhar a sombra. A sombra de pé do OoT (`ActorShadow_DrawFeet`) segue igual.

## 11/11/2026 01:50 — chão gramado do campo (R004/R053, só pack)

Pedido do usuário: integrar a cor e a textura do chão à grama distante. A ideia é que a encosta continue parecendo
gramada quando as lâminas do mod já não aparecem.

### Mudança

- `unified/pack/shaders/lib/meadow.hlsli` (novo) e `unbound.hlsl`.
- `ApplyMeadow` roda depois dos decals, como pigmento, antes da luz e das sombras, só no campo (0x51).
- **Máscara do chão gramado:**
  - matiz HSV da cor SDR depois de equilibrar o branco pela cor do sol (`SceneData[3]`, dirLight1);
  - croma, valor e inclinação pela normal reconstruída (aceita encosta).
  - Medido ao meio-dia: chão 0,18–0,19 e trilha de terra ~0,137, então o corte em 0,140–0,166 deixa as trilhas de
    fora.
  - As lâminas do mod ficam de fora, porque a normal nelas não é de chão.
- **Cor:** razão de croma multiplicativa sobre o chão vanilla, que preserva o tom da luz ao pôr do sol.
  - Viçoso: média raiz/ponta da paleta do mod (`material.toml`), razão (0,742/1,068/0,840).
  - Seco: palha, razão (1,080/0,967/0,756).
  - A mistura viçoso/seco segue manchas de ruído (820 e 260 unidades) e touceiras (46).
- **Textura:** oitavas de touceira (46), tufo (13) e fios orientados pelo vento da cena (16×3,2). Cada oitava se
  apaga conforme o tamanho do pixel no chão (`MeadowOctave`), para não cintilar.
- **Dossel:** escurece 0,90 perto e 0,76 longe, porque a grama coberta é mais escura que o chão vanilla.
- **Rajadas:** faixas claras de +14% longe, com `WindGust` do campo de vento (R054).
- Força 0,75 perto e 1,0 a partir de ~1.500 unidades.
- Modo de depuração `KOKIRI_MEADOW_DEBUG`:
  - gerado com `make_meadow_debug.py`;
  - escolhe o modo por `(dayTime) mod 4` com FreezeTime, pelo console `set gGeneral.PrevTime N`;
  - nesta build, PrevTime 32766 liga, 32767 desliga e 32768 mostra a máscara (dayTime = PrevTime+2).

### Validação

- `validate_pack.py`: 24 PASS.
- `KokiriUnboundFull.zip` `54762B81…`, 26 arquivos, instalado no playable.
- Backup do pack anterior (com a C da sombra, `712E05F4`) em `unified/pack-before-meadow-20261111/`.
- **Prova em jogo**, campo com Link na entrada `cd`, câmera yaw -45 / pitch -5 / distância 240:
  - Meio-dia, ligado contra desligado (sessão `20261111-012933-6785c3` contra `20261111-014353-963265`): a encosta
    fica verde e texturizada, com o vermelho caindo ~15% e manchas visíveis. A trilha não muda.
  - 17h30 (sessões `20261111-013444-7139c3` e `-013625-e9af21`): com a razão multiplicativa, o tom quente se mantém
    e a encosta fica verde-oliva. A primeira versão trocava o croma e deixava a encosta verde demais sob céu
    laranja; foi descartada.
- Perto da câmera, a exposição automática do HDR compensa o escurecimento. O efeito ali é sobretudo de matiz.
- Evidência em `LINK-GRASS-003/build/grass-096-unified-pkg/evidence/`: `chao-gramado-antes-depois.png`,
  `m3-1730-off.png`, `m4-1730-on.png`, `final2-noon-meadow.png`.

### Riscos e pendências

- Mudar `PrevTime` no meio da sessão não refaz a luz ambiente do OoT. A luz ficou presa no pôr do sol até
  reabrir o jogo. Para provas de horário, ajustar antes de abrir.
- **Crash ao abrir o arquivo, segunda ocorrência:** `Rando::Context::IsSeedGenerated` em `DrawSeedHashSprites`
  (FileChoose), sessão `20261111-013307-c04b48`. É intermitente, aconteceu antes do gameplay e o save ficou intacto.
  Mesma família do `Randomizer_SetSpoilerLoaded` de 09/11.
- A máscara depende da cor: um chão gramado muito amarelo (matiz < 0,14) fica sem o efeito.
- Fora do campo não há efeito, por decisão: só 0x51.
- O custo de GPU não foi medido. São ~4 ruídos de valor e um HSV por pixel de chão.

## 11/11/2026 05:40 — feixes de sol (R028, só pack), destroços com bomba e folhas de árvore provados

Sem commit. Nenhuma mudança de host, SDK, ABI ou layout id.

### Destroços com bomba (R057/R058) e folha de árvore (R050): provados

Sessão `logs/playtest/20261111-014722-c08dae`, Kakariko (cena 82), pack Full e host unificado. O save não tem
bombas, então a bomba veio do console do SoH: `spawn 16 0 x y z` cria um `En_Bom` aceso.

- **Potes:** três `Obj_Tsubo` em (−384, 240, 1510/1539/1568) e `spawn 16 0 -405 240 1539`. Os três quebraram, os
  cacos se espalharam pelo chão e a explosão deixou o decal na parede e no piso. Os cacos seguiam no chão ~12 s
  depois (`bomba-potes-1.png`, `bomba-potes-12s.png`).
- **Árvore:** Link em (−740, 0, 522) e `spawn 16 0 -830 0 522`, ao lado do `En_Wood02` em (−860, 0, 522). As
  folhas caíram em volta do tronco depois da explosão e já tinham sumido na captura seguinte, após a vida de
  6 s + 1,5 s de fade (`arvore-folhas-1.png`, `arvore-folhas-depois.png`).
- Seguem sem cobertura: cacos na água, gorro adulto e nadando.

### Feixes de sol (R028)

- **Autoria:** marcha, fades, dither e composição bilateral do Codex (gpt-6.1-sol, esforço alto). Entrega dele
  preservada em `logs/gfx-unify-001/codex-shafts-r028/` (PROMPT, RESPOSTA, NOTAS, PATCH.diff, validation.log:
  27/27 PASS na versão de 9 passes). A adaptação para 8 passes, a calibração e a prova em jogo são minhas.
- **Por que não entrou como o Codex entregou:** ele criou um nono passe (`shafts`), e o host recusa mais de 8
  (`PackManifest.h:14`, `sources.size() > 8`). O pack já tinha 8.
- **Como entrou:** a marcha virou `lib/shafts.hlsli` (`SunShafts`) e roda dentro do passe `contact`, que já é
  meia resolução, já lê a profundidade e tinha o canal alfa livre. O `contact` passa a devolver
  `float4(sombra, distância, sombra do mundo, feixes)`. O `display` (tonemap.hlsl) recebe mais duas entradas,
  `contact` em t2 e `scene.depth` em t3, e compõe antes da exposição com o filtro bilateral do Codex, usando a
  distância linear do próprio `contact` como guia e `distância ≥ far − 1` como classe céu.
- `SunDaylight()` saiu de `sunshadow.hlsli` para `world.hlsli`, sem mudar a fórmula.
- Controles em `lib/shafts_config.hlsli`: `KOKIRI_SUN_SHAFTS` (1), `KOKIRI_SHAFTS_STRENGTH` (0,40),
  `KOKIRI_SHAFTS_SAMPLES` (28) e `KOKIRI_SHAFTS_DEBUG` (0).
- **Limite herdado do `contact`:** ele só roda em `UnboundArea` (as cinco áreas do Unbound mais o campo), a mesma
  lista de `SkyEffectsArea`. Uma área nova de céu precisa entrar nas duas.

### Validação

- `python validate_pack.py`: 24 PASS (8 passes × 3 variantes), em `unified/validation-shafts.log`. `display` usa
  t0–t3 e b0/b1; `contact` segue em t1/t2 e b0–b2.
- Variantes extras compiladas sem diagnóstico: depuração ligada, `KOKIRI_SUN_SHAFTS=0`, `SAMPLES=1` e
  `STRENGTH=0`. Com os feixes desligados, o `display` volta a usar só t0/t1.
- Pack `KokiriUnboundFull.zip` `584E6658`, 28 arquivos, instalado e selecionado em `C:\GfxUnify\playable`.
  O anterior (chão gramado, `54762B81`) está em `unified/pack-before-shafts-20261111/`.
- `unified/make_debug_pack.py meadow|shafts` gera os packs A/B (substitui o `make_meadow_debug.py`). O A/B dos
  feixes escolhe pelo resto de dayTime mod 4: 0 ligado, 1 desligado, 2 só o campo ×8, 3 na força 0,16.
  **O deslocamento entre `PrevTime` e dayTime muda por cena:** +2 no campo, 0 em Kokiri.

### Prova em jogo

- **Força:** com 0,16 (valor do Codex) a diferença ligado/desligado ficava em ≤3 níveis de 255 em Kokiri e ~3 no
  céu do campo, abaixo do ruído da cena. Subi para 0,40.
- **Campo, 17h, sol atrás da árvore e da corrente da ponte** (sessão `20261111-052812-411431`, câmera
  eye (330, 20, 1040) → at (110, 50, 1040)): o céu em volta do sol ganha um brilho quente (+16 R, +6 G) e o campo
  isolado mostra os raios radiais recortados pela muralha, pela corrente e pela árvore.
- **Campo, 16h, mesma câmera** (sessão `20261111-053314-370733`): +13 níveis no céu perto do sol, +9 no canto
  oposto do céu, +2 na muralha e +3 na grama próxima.
- **Kokiri, 17h** (sessão `20261111-020143-243755`): +3 no vermelho junto à cerca alta, zero no chão. O sol
  baixo fica atrás do paredão e quase não há céu no trajeto.
- O pack final (sem depuração) rodou ao meio-dia e às 16h com 0 `[error]`.
- Evidência em `logs/gfx-unify-001/unified/evidence-shafts-20261111/`: `feixes-17h-antes-depois.png`,
  `feixes-16h-antes-depois.png` e as capturas soltas.

### Riscos e pendências

- **O efeito é mais um brilho em volta do sol do que raios nítidos.** A fase `cos⁶` é larga e, às 16h, o céu
  inteiro sobe ~9 níveis. Se a intenção for raio marcado, o caminho é estreitar a fase ou pesar pela variação de
  visibilidade, não subir a força.
- O véu leitoso contra o sol às 16h junto ao fosso **não é dos feixes**: aparece igual com eles desligados (é a
  neblina do FogreMaster).
- Não medi custo de GPU. São até 28 leituras de profundidade a mais por pixel de meia resolução no `contact`,
  só com sol à frente da câmera.
- Sem cobertura: Kokiri de manhã (sol alto entre as copas), noite, interiores, resolução ímpar, câmera em
  movimento (cintilação do dither).
- **Queda intermitente na tela de arquivos, terceira ocorrência:** `FileChoose_UpdateRandomizer` →
  `Rando::Context::SetSpoilerLoaded`, `0xc0000005`, sessão `20261111-052609-7ee9b8`. Antes do gameplay, save
  intacto. Mesma família das duas anteriores; é do host, não do pack.
- Recarregar a cena (`entrance cd`) depois de trocar `PrevTime` também não refaz a luz. Só reabrindo o jogo.

## 11/11/2026 06:35 — feixes refeitos (R028 v4), emissivos (R014) e GGX/IBL (R002/R005)

Pack `KokiriUnboundFull.zip` **`C96D68C5`** (antes `584E6658`), instalado em `C:\GfxUnify\playable`. Três frentes:
o usuário pediu para eu decidir sobre os feixes ("brilho ou raio, do pack ou do jogo"); emissivos e GGX vieram de
dois subagentes Codex (gpt-6.1-sol, esforço alto) rodando em paralelo.

### Feixes de sol (R028): decisão e mudança (Claude)

- **De quem é o quê.** O disco do sol e o brilho estrelado em volta dele são do próprio jogo (aparecem iguais com
  os feixes desligados). O pack soma o espalhamento por cima.
- **Por que lia como brilho.** A fonte era o céu inteiro e o ganho vinha igual em qualquer distância. A diferença
  liga/desliga a 17h mostrou o real problema: a corrente da ponte, a pedra e o chão a poucos metros da câmera
  ganhavam +10 a +21 níveis, o mesmo véu do céu (`evidence-shafts-20261111/v4-ar/v3-diferenca-x8-veu-sem-ar.png`).
- **Mudanças em `lib/shafts.hlsli`, `lib/shafts_config.hlsli` e `tonemap.hlsl`:**
  - fonte estreita em volta do sol (`KOKIRI_SHAFTS_SOURCE_RADIUS` 0,16 → **0,07** da altura da tela, ~4°);
  - amostragem por importância `t = 1 − (1 − u)²` com peso `1 − u`: as 28 amostras se juntam perto do sol e a média
    continua a do trajeto inteiro (sem decaimento 0,95);
  - **fator de ar** no `display`: `1 − exp(−distância / KOKIRI_SHAFTS_AIR_DEPTH)`, com 1.500 unidades; céu recebe
    tudo. Perto da câmera quase não há meio para espalhar a luz;
  - força 0,80 → **1,0**; modo 2 do A/B passou de ×8 para ×4 (×8 saturava).
- **Medida (campo, 17h, câmera fixa, exposição convergida 150 quadros nos dois lados), níveis sRGB on − off:**

  | Região | Fonte larga, sem ar | v4 |
  | --- | ---: | ---: |
  | Sol | +15 | +16 |
  | Árvore (longe) | +17 | +15 |
  | Horizonte | — | +8 |
  | Muro à direita | +10 | +4 |
  | Chão sob a árvore | +21 | +4 |
  | Pedra à esquerda | +12 | +1 |

- **O que esperar.** É espalhamento em volta do sol com a sombra das silhuetas que o cruzam (a árvore escurece o
  brilho atrás dela). Raio nítido só aparece com oclusor recortado perto do sol, como copas. No campo, a neblina do
  FogreMaster esconde o sol e o efeito vira um halo rosado nela, sem véu nos objetos próximos.
- Evidência: `logs/gfx-unify-001/unified/evidence-shafts-20261111/v4-ar/` (`17h-antes-depois.png`, campo ×4,
  com/sem). Sessões `logs/playtest/20261111-060356-e0a08f`, `-061138-1b96ee`, `-061730-81d298`.

### Emissivos com halo analítico (R014)

- **Codex:** `lib/emissive.hlsli` (máscara de emissor perto das luzes pontuais do jogo, ganho HDR 4×, halo
  gaussiano ocluído pela profundidade, mais forte à noite e em interiores) e o gancho único em `unbound.hlsl`
  (`ShadeWorld` + `ApplyEmissive`, cobre as saídas curtas). DXBC idêntico com `KOKIRI_EMISSIVE=0`, 24 PASS, 15
  variantes, 9 testes numéricos. Entrega em `logs/gfx-unify-001/codex-emissive-r014/`.
- **Claude, depois da prova:** a máscara não pegava chama nem fada. Esses sprites translúcidos não gravam
  profundidade, então o pixel deles mostra o fundo e a distância em mundo até a luz ficava enorme. Quando o pixel
  está atrás da luz, a distância passa a ser medida na tela, convertida para mundo na profundidade da luz, com raio
  efetivo dobrado (o sprite passa do núcleo de 2–16 unidades). Parede entre a câmera e a luz continua pela distância
  em mundo. O teste Python do Codex não cobre esse caminho novo.
- **Prova (Kokiri, 22h, tocha `Obj_Syokudai` acesa gerada com `spawn 94 1024 -10 -80 860`):**
  - modo 3 (só halo): brilho amarelo em volta da chama, cortado pelo poste à frente;
  - modo 2 (máscara): antes da correção, 26 px num filete; depois, **427 px cobrindo a chama** e nada mais na cena;
  - chama sem → com: RGB médio (231, 206, 18) → (242, 228, 23).
  - No campo à noite a Navi entra como luz e ganha halo branco largo (`campo-noite-navi-*`). Em Kokiri ela não
    aparece na lista de luzes do host.
- Evidência: `logs/gfx-unify-001/unified/evidence-emissive-20261111/`. Sessões `20261111-062102-4945b3`,
  `-062602-d32c1e`, `-062812-185650`.

### GGX, Smith, Schlick e céu como IBL (R002/R005)

- **Codex:** `lib/brdf.hlsli` (D GGX, visibilidade Smith correlacionada, Fresnel Schlick, `EnvBRDFApprox`
  analítico no lugar da LUT) e `PrefilteredSky` em `lib/atmosphere.hlsli`; usados na água (`lib/water.hlsli`) e
  na película de chuva (`lib/weather.hlsli`). Macros `KOKIRI_BRDF_GGX` e `KOKIRI_SKY_IBL`; desligadas, DXBC
  idêntico (24/24). Entrega em `logs/gfx-unify-001/codex-ggx-r002/`.
- **Revisão e prova (Claude):** fórmulas conferidas. No fosso do castelo às 17h, a água ganha o reflexo do céu
  variando pelas ondas (antes chapado), média 4–8 níveis mais escura
  (`evidence-ggx-20261111/agua-ggx-antes-depois.png`). Chuva não foi provada.

### Validação

- `python validate_pack.py`: **24 PASS**. Variantes compiladas: feixes (debug, desligado, 1 amostra, força 0) e
  `unbound` (debug R014, R014 desligado, GGX+IBL desligados, halo e IBL desligados).
- Pack de A/B combinado (`KokiriABAll.zip`, debug de feixes e de emissivos pelo resto de `dayTime` mod 4) só no
  runtime durante a prova; removido depois.
- Runtime restaurado: `shipofharkinian.json` e `shiplua-storage.bin` do backup, `KokiriUnboundFull.zip`
  selecionado, save igual ao backup byte a byte em todas as sessões.

### Riscos e pendências

- **`gGeneral.FreezeTime` não existe.** A trava é `gCheats.FreezeTime`; sem ela o tempo correu e um Stalchild matou
  o Link no campo (sessão `20261111-060047-1bccca`, saída sem salvar, save intacto).
- R014: parede clara da cor da luz e colada nela ainda pode passar na máscara; halo da Navi no campo é largo
  (pico 0,35 por canal); custo de GPU não medido.
- R028: sem prova em Kokiri de manhã (copas) nem com câmera em movimento.
- GGX: chuva, interiores e custo de GPU sem prova.

## 11/11/2026 07:05 — GGX na chuva, antisserrilhado e nitidez (R070/R071), relevo de detalhe (R003) desligado

Pack vivo: **`KokiriUnboundFull.zip` `1B65C298`**, instalado e selecionado. Backup do estado anterior (`C96D68C5`) em
`logs/gfx-unify-001/pack-before-aa-20261111/`.

### GGX na chuva (prova que faltava)

- Campo, `rainstorm 1`, 20 s de chuva, câmera fixa (eye 160,60,1250; at 260,0,1750), pack atual contra o mesmo pack
  com `KOKIRI_BRDF_GGX 0` e `KOKIRI_SKY_IBL 0` (`make_debug_pack.py noggx`, pack trocado entre sessões).
- Com GGX as poças da encosta refletem o céu nublado com rugosidade e somem as manchas esbranquiçadas da versão
  sem GGX. Médias 0,6–2 níveis abaixo; mediana da encosta 72 → 70,7. Sem erro no log.
- Evidência: `evidence-ggx-20261111/chuva-ggx-antes-depois.png`. Sessões `20261111-064341-b1b264` e
  `-064649-2784ed`.

### Antisserrilhado de bordas e nitidez no `display` (R071/R070)

- **Codex (gpt-6.1-sol):** `lib/aa.hlsli` e gancho em `tonemap.hlsl`. Borda tipo FXAA sobre a luma depois da curva
  (cada vizinho passa pela mesma exposição, curva, contraste e saturação; o termo de ar/feixe do centro é constante
  nos vizinhos, então os feixes não viram borda), busca de até 3 px, mistura máxima 0,35; nitidez tipo RCAS na cruz,
  limitada ao mínimo/máximo local e atenuada onde houve AA. Só `Load`, sem passe, entrada ou sampler novo.
  5 leituras fora das bordas, 13 no pior caso; 165 → 536 instruções estáticas. DXBC idêntico com os dois desligados,
  39 variantes, 6 testes numéricos. Entrega em `logs/gfx-unify-001/codex-aa-r071/`.
- **Prova (Claude), `make_debug_pack.py aa`, modo pelo resto de dayTime:**
  - campo às 17h: a máscara (modo 3) pega as bordas das lâminas, das árvores e do castelo, e também textura ruidosa
    ao longe; ligado × desligado, a copa da árvore perde o serrilhado (laplaciano 16,4 → 11,1), castelo e encosta
    perdem ~15% de alta frequência sem borrão visível no recorte ×3;
  - Kakariko às 17h (cerca, placa, paredões): sem artefato.
  - Evidência: `evidence-aa-20261111/` (recortes ×3, desligado em cima). Sessão `20261111-065224-3d3e96`.
- Não medido: custo de GPU; movimento; resolução dinâmica abaixo da nativa.

### Relevo de detalhe a partir da textura (R003), v1 entregue e desligada

- **Codex:** `lib/detailnormal.hlsli` e gancho em `unbound.hlsl`: normal de iluminação pela luma em base tangente
  reconstruída da profundidade, com rejeição de céu, água, grama, bordas e vincos; usada no termo de sol, nas luzes
  locais e no brilho da chuva. 24 PASS, 18 variantes, 8 testes. Entrega em `logs/gfx-unify-001/codex-detail-r003/`.
- **Prova:** em Kakariko às 17h o modo 2 (N·L em cinza) saiu chapado em chão, cerca e rocha. As texturas do OoT são
  ampliadas (~10–15 px por texel perto da câmera, filtro bilinear), a luma quase não muda entre pixels vizinhos e a
  aceitação zera; mesmo aceita, a inclinação seria ~3° e o termo de sol do pack só soma até 14%.
- **Decisão:** `KOKIRI_DETAIL_NORMAL 0` por padrão (DXBC do `unbound` igual ao anterior, custo zero). A v2 está com o
  Codex (`scratchpad/codex-bump2`): amostras a 3 px, termo de sombreamento de relevo próprio e calibração.

### Validação

- `python validate_pack.py`: 24 PASS no pack vivo; `build_pack.py` → `1B65C298`.
- `make_debug_pack.py` ganhou `emissive`, `aa`, `detail` e `noggx`.
- Runtime restaurado após cada sessão: config e storage do backup, saves iguais byte a byte.

### Feixes (R028) em Kokiri de manhã

- 8h (`PrevTime 21844`), câmera orbitando o Link na entrada `ee`, olhando para o sol. A neblina da manhã do
  FogreMaster cobre a vila e não sobra contraste para raio recortado: os feixes viram brilho em volta do sol
  (+12 níveis perto dele, +2 a +4 no céu e na casa, 0 no chão; `evidence-shafts-20261111/kokiri-manha-*.png`).
- Uma faixa azul/magenta na linha do horizonte à esquerda aparece com os feixes ligados e desligados, então não é do
  R028. A câmera orbital estava a 1,2 unidade do chão (eye y −78,8, chão −80): é o chão visto rente, com a textura
  esticada. Não é defeito do pack.
- Sessão `20261111-070754-234556`. Raio entre copas segue sem prova; pede hora sem neblina ou outra cena.

### Armadilhas novas

- `set gCheats.FreezeTime 1` pelo console não ativa a trava (o hook só registra no boot). Gravar
  `CVars.gCheats.{FreezeTime, InfiniteHealth}` no `shipofharkinian.json` antes de abrir; restaurar depois.
- `rainstorm 1` liga o céu fechado e, sem vida infinita, Stalchildren mataram o Link no campo (sessão
  `20261111-063822-d55155`, saída sem salvar).

## 11/11/2026 07:40 — bloom (R015) dentro do teto de 8 passes, só pack

### O que entrou (trabalho do Codex gpt-6.1-sol, entrega em `logs/gfx-unify-001/codex-bloom-r015/`)

- O alvo `log` virou um atlas 64×32 RGBA16F: a metade esquerda é o medidor de exposição original, intacto (teste
  CPU do Codex: os 1024 pares RG e a média final iguais, diferença 0, em 8 resoluções); a metade direita guarda a
  média por tile do bright-pass linear (`lib/bloom.hlsli`, joelho suave antes da exposição).
- O `display` troca a entrada `scene.depth` pelo atlas (t3) e reconstrói o bloom com B-spline cúbica 4×4 por
  `Load`, somado antes da exposição e da curva e antes do `aaPreCurve` (o AA não vê o halo como borda).
- Para liberar o t3, os feixes (R028) passaram a ler a distância de `contact.g` (vizinho mais próximo) em vez da
  profundidade cheia. Manifesto: só `log.size` 32×32→64×32 e `display.inputs[3]`. Seguem 8 passes.
- `make_debug_pack.py bloom` → `KokiriBloomAB.zip` (0 ligado, 1 desligado, 2 só o bloom ×4, 3 bright-pass).

### Ajuste meu: limiar e força

- O padrão do Codex (limiar 2.0, força 0.18) ficou invisível em jogo: na tocha de Kokiri às 22h o modo 2 (×4)
  teve pico de 10/255 em todo o recorte; a chama passa no bright-pass (modo 3), mas o tile de ~60×33 px dilui.
- Passei para **limiar 1.0, força 1.0** (`lib/bloom.hlsli`, comentário com a medida). Prova:
  - Kokiri 22h, tocha (`spawn 94 1024 -10 -80 860`): modo 2 mostra halo amarelo em volta da chama e um brilho na
    Navi; o modo 0 ganha um halo quente maior que o do R014 sozinho.
  - Campo 17h (pose da corrente) e campo 12h recarregado na hora: modo 2 e modo 3 pretos, ou seja, céu e paredes
    ao sol não passam do joelho (a média geométrica do OoT linear fica perto de 0,05).
- Pack vivo **`3F90C43A`** (`validate_pack.py` 24 PASS), instalado em `C:/GfxUnify/playable`.

### Feixes depois da troca de entrada

- Mesma pose (eye 330,20,1040 → at 110,50,1040, 17h) com o pack anterior e o novo, modos 0 e 2: diferença só numa
  linha de 1 px nas silhuetas da corrente e da torre, como o Codex previu (`evidence-bloom-20261111/feixes-*`).
  O campo dos feixes é o mesmo.

### Achado: a névoa do FogreMaster é composta depois do pack

- Com o FogreMaster ligado, em Kokiri às 22h a névoa cobre a cena como uma faixa branca, e nos modos 2/3 (o
  `display` escreve quase só preto) ela continuou clara por cima, com Link e Saria recortados em preto na frente.
  Sem o FogreMaster (mod tirado só para a sessão e devolvido), os mesmos modos saem pretos e a cena noturna fica
  limpa (`evidence-bloom-20261111/kokiri-22h-com-fogremaster-so-bloom-x4.png` contra `...-1.0-so-bloom-x4.png`).
- Ou seja: a névoa entra depois do tonemap, sem exposição, curva nem bloom. O tom alaranjado do pôr do sol nas
  capturas das 17h também some sem o FogreMaster. O desenho é do interpretador (`DrawFogVolume` em
  `libultraship/src/fast/interpreter.cpp` ~5446); o Codex está mapeando a ordem do quadro e o ponto de encaixe
  (`scratchpad/codex-fogre-order`, só leitura).

### Sessões

- `20261111-072339-0b11c5` (feixes, pack novo), `20261111-072451-dc50a6` (feixes, pack anterior),
  `20261111-072720-71127f` (tocha com FogreMaster), `20261111-072959-bee0b0` (tocha sem FogreMaster, padrão do Codex),
  `20261111-073157-97e8cb` (limiar 1.0 / força 1.0: tocha, 17h e 12h).

## 11/11/2026 07:50 — relevo de detalhe v2 (R003): integrado e desligado por padrão

- **Codex (gpt-6.1-sol):** v2 em `lib/detailnormal.hlsli` + `unbound.hlsl` — taps de 3 px, força 7, teto de 20° com
  redução em contornos fortes, fator acromático próprio (`DetailShade`, 0,75–1,25) e consultas de água
  reaproveitadas; 24 PASS, 14 testes numéricos, DXBC desligado idêntico. Arquivo em
  `logs/gfx-unify-001/codex-detail-r003-v2/`.
- **Achado meu:** o relevo só roda em `UnboundArea` (0x55, 0x5B, 0x53, 0x07, 0x57, 0x51). Kakariko é 0x52: a prova da
  v1 lá (seção 07:05) e a primeira da v2 deram aceitação zero por isso, não pelo limiar. Refeita no campo (0x51).
- **Prova no campo às 17h** (eye 0,80,1500 → at 300,60,900; sessão `20261111-074202-8e6cad`): a aceitação cobre muros,
  pedra e montanha e exclui grama e gramado, como previsto; mas o fator ficou em 1 ± 0,4–1,4% e ligado/desligado
  diferem 0,2–0,5 nível de 255 nos muros (`evidence-detail-v2-20261111/muro-desligado-ligado-fator.png`).
- **Decisão:** `KOKIRI_DETAIL_NORMAL 0` por padrão (código mantido; `make_debug_pack.py detail` agora liga o relevo
  para o A/B). Custo ligado ~+16% de instruções no `world` para uma mudança invisível. Relevo de verdade nas
  texturas do OoT pede mapas de normal num pack de texturas HD, não derivada de luma.
- Pack vivo **`2EDB3817`** (24 PASS): bloom ligado, relevo desligado. Backup antes da v2 em
  `logs/gfx-unify-001/unified/pack-before-detail-v2-20261111/`.

## 11/11/2026 11:30 — M02 (névoa antes da composição), FogreMaster 0.26.0 e bloom v2 (R015)

Tudo sem commit. Evidência em `logs/gfx-unify-001/evidence-m02-20261111/`. Mesma pose em Kokiri (eye −150,−30,1050 →
at −10,−50,860), tocha `spawn 94 1024 -10 -80 860`, `gCheats.FreezeTime`, MSAA 4×, 1920×1009.

- **FogreMaster 0.26.0 — cor da névoa pela luz da cena.** Feito pelo **Codex (gpt-6.1-sol)**: `fog_color.h` e 19
  testes. A cor vem de `envCtx.lightSettings` (ambiente, direcional e névoa) mais os `adj*`, com filtro temporal de
  0,75 s, e o interruptor `settings.scene_color` serve de A/B. Arquivo em `logs/gfx-unify-001/codex-fogre-cor`
  (na pasta do Codex; patch aplicado em `fog-fluid/oot-native/fogremaster`, backup em `fog-fluid-before-0260`).
  - Minha parte: build MSVC em `fog-wind-build` (ctest 2/2), pacote por `C:/GfxUnify/pack_fog_0260.py`
    (`FogreMaster-0.26.0-layout-875d1455.shipmod`, `93C98B1A…`) e instalação, com backup da 0.25.0 em
    `C:/GfxUnify/backup-mods-fogre-0250`.
  - Em jogo às 22h, `fog_rgb` = 0,682/0,733/0,771 contra 0,73/0,80/0,84 fixo: só ~9% mais escuro. A luz noturna
    de Kokiri não é escura em valor absoluto. Calibrar os pesos depois do M02b.
- **M02 — névoa entre a preparação e a composição do pack (host).** Patch do **Codex**: fases 6/7 no opcode 0x50,
  com o mesmo ticket. Na preparação rodam recursos, sombras e a publicação de `worldFogSun`; na composição, a
  captura e os passes. Em `z_play.c`: `ShaderPacks_PrepareWorldPass` → `Play_DrawFogVolume` →
  `ShaderPacks_ComposeWorldPass`.
  - Ajuste meu: o contador de replay saiu da classe `Interpreter` para `Fast::WorldPostProcessReplay()`
    (`world_postprocess.h`), sem mudar o layout da classe.
  - Revisão: a névoa e os comandos do pack vão para `OVERLAY_DISP`, na mesma ordem; o caso 5 (apresentação) segue
    tratado.
  - Build por `C:/GfxUnify/rebuild7.ps1`: 6 TUs (interpreter, Fast3dWindow, gfx_direct3d11, WorldPass, z_play,
    GeometryShadow), lib e link. **`soh.exe` `355D9CA4…`** instalado em `C:/GfxUnify/playable`, com backup do
    `F2F96C57` em `exe-backups`.
  - Patches: `logs/gfx-unify-001/host-fog-order/` (`PATCH-codex.diff`, `PATCH-aplicado-soh.diff`,
    `PATCH-aplicado-lus.diff`, NOTAS).
  - **Aceite direto:** no debug "só bloom ×4", a média da região do mundo era 135,5/255 com a ordem antiga (névoa
    pintada por cima) e é **1,08** agora (`kokiri-22h-m02-so-bloom-x4.png`). Pausa, HUD e sombra do sol às 12h estão
    ok; os três mods carregaram (layout `875d1455`) e não houve `[error]`.
  - **Efeito colateral (achado):** `diffuse`/`world`/`contact` tratam a cor enevoada como albedo. Sombras do sol e
    das cercas, luz da tocha e GI saem desenhadas por cima da névoa, e o chão enevoado clareia
    (`kokiri-22h-depois-m02.png`). Correção em curso: **M02b**, com a névoa numa camada própria composta depois do
    `world` (Codex, `scratchpad/codex-fog-layer`). Até lá, M02 fica **em andamento**.
- **R015 v2 — escala fina do bloom.** Feito pelo **Codex**:
  - atlas `log` de 192×64 (medidor intacto, larga 32×32, fina 128×64);
  - mistura de 0,65 fina com 0,35 larga, força total 1,0;
  - `log` com 3 leituras de `world`, `display` com 34–51 leituras/pixel;
  - 24 PASS, diferença 0 nos 1024 RG do medidor.

  Arquivo em `logs/gfx-unify-001/codex-bloom-r015-v2/`. Integrei sem ajuste. **Pack vivo `2B67F7B1`**, com backup
  do `2EDB3817` em `logs/gfx-unify-001/pack-before-bloom2-20261111/`.
  - Em jogo às 22h com a tocha (sessão `20261111-112552-672226`): o modo 3 (fina ×4) mostra o núcleo na chama, pico
    102/255; o modo 2 mostra o halo total. No núcleo, ligado/desligado diferem +7,3 níveis.
  - Diferenças de região fora do núcleo são ruído da névoa animada.

## 11/11/2026 11:40 — M04 parcial: gorro nadando e cacos de pote (exe `355D9CA4`)

Sessão `20261111-113112-36b175`, com `HatPhysicsLog` e `PersistentDebrisLog` ligados pelo console. Evidência em
`logs/gfx-unify-001/evidence-m04-20261111/`.

- **Gorro, criança nadando e mergulhando (Lake Hylia, `entrance 102`):** provado.
  - Nado na superfície a ~80 u/s: correção mediana de ~16°, máxima de ~26°.
  - Parado na água: 2–6°, acima do 1,5° em terra, por causa da oscilação do nado.
  - Mergulho (A): até ~19° na virada; picos de 35° só nos golpes de Tektite.
  - `viavel` sempre verdadeiro, sem NaN (`hatphysics-log-nado.txt`).
- **Gorro adulto em terra:** provado (sessão `20261111-113931-cb42e8`).
  - O console não troca a idade; o botão *Change Age* fica em Cheats (`SohMenuEnhancements.cpp:2058`). Fiz pelo
    save: `linkAge` = 0 no `Save/file1.sav`, com backup antes. O original (`3499287f…`) foi restaurado depois; o
    jogo tinha regravado o arquivo na sessão.
  - Correndo a 120 u/s: mediana de 8–19°, pico no teto de 35°. Parado: 0,3–1° em ~1,5 s.
  - `viavel` sempre verdadeiro (`hatphysics-log-adulto.txt`).
- **Gorro adulto nadando:** pendente. Sem o Templo da Água concluído, o Lake Hylia adulto fica seco, e o rio do
  Hyrule Field junto à saída do Zora's River é raso: o Link atravessou andando. Tentar a parte funda do Zora's
  River.
- **Cacos de pote em terra (Zora's Domain):** de novo em jogo, com 30 cacos aceitos e dormindo
  (`cacos-terra-zora.png`).
- **Cacos na água:** pendente.
  - Pelo `z_obj_tsubo.c:251`, um pote parado só quebra com o efeito de água se `yDistToWater > 15`; um pote
    jogado quebra pelo `bgCheckFlags & 0x40`, na linha 317.
  - Potes criados por `spawn 273 16641 …` no lago dos peixes (10 de fundo) e no lago principal ficaram inteiros
    no fundo (`pote-afundado-sem-quebra.png`). Os dois jogados da borda (x≈280, z≈260) bateram na rocha.
  - Próxima tentativa: jogar o pote da plataforma do Zora em (−800, −420) direto na água aberta a leste.
- **Feixes entre copas:** inconclusivo. Testei Kokiri às 8h sem a FogreMaster (shipmod fora só na sessão
  `20261111-113757-502552`, devolvido depois, `93C98B1A…`) e com a câmera contra a luz. O céu de Kokiri não mostra
  o disco do sol, e o R028 precisa do sol na tela. Repetir numa cena com o sol à vista e copas na frente.
  - Sem névoa às 8h, a transmissão colorida dos vidros vermelho e azul (R006) aparece forte no chão
    (`shafts-8h-sem-fogre-padrao.png` na sessão).

## 11/11/2026 12:05 — M02b compilado e não instalado; diagnóstico da sombra "puxada"

### M02b (camada de névoa linear depois do `world`)

- Trabalho do Codex (`logs/gfx-unify-001/host-fog-layer/`: PROMPT, RESPOSTA, NOTAS, PATCH, PACK, validação).
  Revisei o patch inteiro e apliquei por repo (`PATCH-lus.diff` com `-p2` na libultraship e `PATCH-soh.diff` na raiz).
  Os arquivos de antes estão em `host-fog-layer/antes-m02b/`.
- No pack vivo entrou `"fog": "over"` no passe `world` (24 PASS, ZIP `A23AB239…`, 33 arquivos). É uma chave nova do
  contrato do pack e pede RFC antes de qualquer merge.
- Build com 8 TUs (lus: interpreter, Fast3dWindow, gfx_direct3d11, gfx_dxgi; soh: WorldPass, z_play,
  GeometryShadow, PolicromaBridge) e link manual. Resultado: exe `D3DA6EF6…`, em `C:/GfxUnify/build2`.
  O `rebuild7.ps1` abortava no aviso de `vswhere` do vcvars quando a saída ia para arquivo; agora usa `2>nul`.
- Em jogo (sessão `20261111-115426-714169`, Kokiri 12h, MSAA 4×), a névoa ficou muito mais opaca que no M02. O chão
  some a ~200 u e o Link fica lavado a ~65 u (`evidence-sombra-20261111/m02b-12h-nevoa*.png`). O log mostra extinção
  0,0054/u e `fog_rgb` 0,73/0,78/0,78. A escala está certa (`ToLightSpace` é só sRGB→linear). A causa provável é
  que, no M02, o pack sombreava a névoa como albedo e a escurecia, e agora ela entra com a própria cor. Isso é
  calibração da FogreMaster no caminho linear, não erro de profundidade (não provado: falta A/B na mesma sessão).
- **Por isso o jogável voltou ao M02:** exe `355D9CA4…` e pack `2B67F7B1…`. O M02b fica só na working tree do host,
  sem commit, até calibrar a densidade e a cor. O atalho `fogremaster_toggle` disparado pelo console é recusado
  ("called on wrong thread"), então ele não serve para A/B com e sem névoa.

### Sombra do sol "deformada/puxada" (pergunta do usuário)

Sessão `20261111-115835-51ebbb`, exe `355D9CA4`, pack de diagnóstico `make_shadow_diag.py` sobre o `2B67F7B1`,
Kokiri, Link em (−10, −80, 900), câmera eye (−150, −30, 1050) → at (−10, −50, 860). Evidência em
`logs/gfx-unify-001/evidence-sombra-20261111/`.

- O sol cria sombra: as cascatas usam `envCtx.sunPos` (`WorldPass.cpp:104`), que acompanha a hora. Às 12h a
  sombra do Link na cascata é curta, sob os pés. Às 16h a casa do Link cobre de sombra o chão perto da câmera, com
  borda diagonal longa, coerente com sol baixo (`16h-filtrado.png`).
- **Os riscos diagonais junto à base da escada e ao lado dos pés do Link estão no quadro normal e não aparecem na
  cascata** (`comparacao-12h-escada.png`). Vêm da sombra de contato em espaço de tela (`contact.hlsl`, meia
  resolução) ou do upsample dela, não do mapa do sol.
- Às 16h, a borda da cascata no contato bruto sai serrilhada em degraus (`16h-contato-bruto.png`). É o texel do
  mapa projetado no chão com sol baixo.
- O mapa de colisão de `SunShadow.cpp` (direção fixa e texel não quadrado) não entra neste pack: o `world` só lê
  `scene.geometryshadow`.
- O ciclo de modos do `make_shadow_diag.py` (por `SceneData[0].z`) só alternou 0 e 2 com o tempo congelado. O
  Codex vai entregar um diagnóstico novo, com modo escolhido pelo `PrevTime`.
- Codex em curso: `scratchpad/codex-shadow-stretch` (causas com números, tabela por hora, diagnóstico novo e
  correções atrás de defines), `codex-gpu-timings` (M03, tempos por passe) e `codex-camera-fx` (M13).
  Entregues e ainda não integrados: M05 (`codex-water-current`: PATCH 13,8K, PACK 4,9K) e M10 (`codex-clouds`:
  +9,6% de instruções no `world`, DXBC idêntico desligado).

## 11/11/2026 12:20 — sombra corrigida, M03 medindo, M05/M10/M13 integrados (exe `39848FF9`, pack `CF2AD5F6`)

Trabalho do Codex em todas as frentes abaixo; aplicação, build e prova em jogo foram minhas. Arquivos de cada
entrega em `logs/gfx-unify-001/`: `shadow-stretch/`, `host-gpu-timings/`, `host-water-current/`, e os patches de pack
M10/M13 em `scratchpad/codex-clouds` e `codex-camera-fx` (backup antes em `pack-before-m10-m13-20261111/`).

### Sombra "puxada": resolvida no pack

- Diagnóstico do Codex (`shadow-stretch/NOTAS.md`): a marcha da sombra de contato ia de 5 a 122 unidades, com
  espessura de até 52,8, e virava oclusor falso na direção do sol em tela. O upsample de meia resolução (rejeição
  até 43,2 a 1000 u) espalhava o erro. A projeção está certa: tiles 1024² quadrados, U/V com erro < 2e−7, eixo up
  sem degenerescência, `sunPos` = `dirLight1` no exterior. Sombras longas às 16–17h são físicas (L/H 1,74 e 3,74).
- Correção opt-in `KOKIRI_CONTACT_LOCAL` (raio 32, espessura 2–5) em `lib/shadow_stretch_config.hlsli`, mais
  `KOKIRI_CONTACT_EDGE_GUARD` (não testado em jogo, segue 0).
- A/B em jogo, Kokiri, MSAA 4×, mesma câmera, 12h e 16h (sessões `20261111-121558-ef3606` base e
  `20261111-121709-5dea61` local): os riscos junto à escada e a mancha ao lado do pé somem, e a sombra da casa fica.
  Evidência: `evidence-sombra-20261111/antes-depois-contato-local.png`, `base-*.png`, `local-*.png`.
- **`KOKIRI_CONTACT_LOCAL` agora é 1 no pack vivo.** Risco: contato fino a mais de 32 u some (a cascata cobre o
  resto).

### M03: tempos de GPU por passe (CVar `gDeveloperTools.PackGpuTimings`)

- Aplicado só o código (WorldPass.cpp, gfx_direct3d11.cpp/common.h, `PackGpuTimings.h`, `PackGpuTimingsDX11.h`).
  Testes, stubs e `extrai_tempos.py` ficaram em `host-gpu-timings/`, fora da raiz do host.
- Funciona no DX11 real. Kokiri, 16h, 1920×1009, MSAA 4×, medianas em ms: cascatas 0,07; setup 0,17; contact
  0,23; gi 0,29; gi_filter 0,48; diffuse 1,17; **world 2,66**; log 0,72; exposure 0,04; tonemap 0,68. Total
  10,9, dos quais 4,39 entre as fases (névoa). Linhas em `host-gpu-timings/kokiri-16h-base.txt`.

### M05 (corrente em Zora's River): integrado, sem prova em jogo

- Host: 4 arquivos do `WaterRipple`; pack: `lib/water.hlsli`. Direção e velocidade saem do leito (`z_player.c:11361`,
  `z_bgcheck.c:4481..4502`), sem tabela inventada. X/Z vão no canal A, com erro ≤ 8 u/s. CPU sintética de
  1,93 ms/tick contra 0,47 do legado. Modo 0 é bit a bit igual.
- Falta o protocolo das NOTAS: Zora's River com `gDeveloperTools.WaterSolver 1`, medir o ponto P no leito e
  comparar com a CVar em 0.

### M10 (nuvens): integrado e **ligado por padrão** (`KOKIRI_CLOUDS 1`, `KOKIRI_CLOUD_SHADOWS 1`)

- Hyrule Field, sessão `20261111-121014-f4c582`, pack de depuração (`evidence-m10-20261111/`):
  - 12h com forma e volume plausíveis;
  - 17h com tom de pôr do sol, mas escuras e sem borda iluminada;
  - noite com nuvens escuras e frias;
  - chuva com cobertura alta e base escura.
- Defeitos:
  - **granulação em faixas** (dither espacial fixo, 12 passos, sem histórico), forte perto do horizonte;
  - a sombra no chão quase não aparece: −1,5% de luminância e fator quase uniforme (desvio ~1 nível), porque o
    termo solar do pack pesa pouco diante da luz assada.
- O seletor de depuração muda de deslocamento entre cenas: em Hyrule Field, 32770 deu o modo 0, 32771 o 1, 32768
  o 2 e 32769 o 3.

### M13 (efeitos de câmera): integrado, tudo desligado

- Vinheta, aberração, flare e bokeh no `display`, com +13/+88/+213/+423 instruções. DoF e motion blur foram
  descartados, com as alternativas nas NOTAS. Sem prova em jogo.

### Estado do jogável

- Exe `39848FF9…`: M02 + M02b + M05 + M03, sem commit. O manifesto vivo está **sem** `"fog": "over"`, então a
  névoa segue o caminho do M02. A M02b só liga num pack de teste com a chave.
- Pack `CF2AD5F6…`. Save `3499287f…` intacto.
- Codex de calibração da névoa (`scratchpad/codex-fog-calib`, PROMPT pronto) **não lançado**: a janela de 5 h do
  Codex estava em 81% (volta às 15:59).

## 11/11/2026 12:55 — sombra solar em Hyrule Field com árvores (diagnóstico, sem mudança de código)

Pedido do usuário: ver a sombra em Hyrule Field com árvores. Sessão `20261111-124401-83d087`, exe `39848FF9…`, pack
de diagnóstico `shadow-stretch/KokiriShadowStretchDiag-cf2a.zip` (`abd5dbd8…`, gerado do `CF2AD5F6`), MSAA 4×,
1920×1009, `gCheats.FreezeTime 1`. Link em (−990, 0, 1110), ao lado da árvore En_Wood02 de (−1041, 0, 1022).
Seletor em Hyrule Field: 32770/43690/46422 = modo 0, +1 = cascata, −1 = sem sombra do pack. Evidência em
`logs/gfx-unify-001/evidence-sombra-hyrule-20261111/` (`comparacao-hyrule-sombra.png`,
`link-16h-sombra-do-jogo.png`, `diff-16h/17h-sombra-pack.png` e os quadros de cada modo). O pack vivo `CF2AD5F6` foi
restaurado depois, e o save segue `3499287f`.

- **A copa das árvores não projeta sombra.** Só o tronco entra na cascata. A pedra projeta uma sombra nítida às 12h.
  Causa no código: o En_Wood02 desenha o tronco no OPA e a folhagem no `POLY_XLU_DISP` com `Gfx_SetupDL_25Xlu`
  (`z_en_wood02.c:474-485`). A captura da cascata exige `Z_CMP|Z_UPD` e nenhum `FORCE_BL`
  (`interpreter.cpp:2061-2065`), e os marcadores `FAST_WORLD_GEOMETRY_BEGIN/END` só entram no `polyOpa`
  (`WorldPass.cpp:1684-1689`). A folhagem cai fora pelos dois motivos. Ela também não grava profundidade: no modo
  cascata, os pixels da copa recebem a profundidade da parede ou do chão atrás e o pack ilumina a copa como se fosse
  o fundo.
- **A sombra visível do Link é a do próprio jogo** (a dos pés, do OoT), como o usuário notou. Às 16h, o recorte do
  Link no modo normal é igual ao do modo sem sombra do pack. A cascata não mostra o rastro longo esperado
  (L/H 1,74). A causa está aberta: o Link desenha no OPA, dentro do `Actor_DrawAll` armado, e a pedra (também ator)
  projeta sombra. Próximo passo: contar os triângulos capturados durante o desenho do Player.
- **Às 17h, a sombra do pack quase não aparece.** A razão normal/sem sombra fica em 0,975 de mediana. `SunDaylight()`
  vai a 0 entre 0,66 e 0,75 do dia (16h–18h; 0,445 às 17h, `lib/world.hlsli:103`). A sombra máxima fica em
  0,445 × 0,88 = 0,39.
- **As faixas altas na muralha ao meio-dia são físicas.** Com o sol quase a pino (S = (0, 3000, 500)), a parede
  recebe a luz rasante (N·L ≈ 0,16) e a sombra do tronco estica uns 6× na vertical.

Correções propostas, nenhuma aplicada:
1. Host: capturar a folhagem XLU com textura alfa como recorte na cascata, com limiar de alfa e marcadores também no
   `polyXlu`. Restringir por material para não sombrear água, fumaça e feixes. Uma lista declarada pelo pack, como
   `transmissionMaterials`, muda o contrato do manifesto e exige RFC.
2. Pack: amarrar o fim da luz solar à elevação do sol e não à hora, para a sombra seguir forte às 17h.
3. Investigar por que o Player não entra na cascata.

## 11/11/2026 16:25 — sombra simulada no lugar da do jogo, com copa (exe `8C700392`, pack `F2582C42`, sem commit)

Pedido do usuário: em vez da sombra do jogo, uma sombra simulada como a do Complementary Unbound, em que tudo projeta,
inclusive a copa. Sessões `20261111-160743-05a680` (exe `8647458D`) e `20261111-161456-a0b46e` (exe `8C700392`),
pack de diagnóstico `shadow-stretch/KokiriShadowStretchDiag-f258.zip` (`a33da4ba`, gerado do `F2582C42`), MSAA 4×,
1920×1009, mesmos seletores da seção 12:55. Evidência em `logs/gfx-unify-001/evidence-sombra-hyrule-20261111/` e
`logs/gfx-unify-001/evidence-copa-sombra-20261111/` (`comparacao-copa-e-link.png`, diffs e quadros por modo).
Backups: `logs/gfx-unify-001/host-sombra-simulada/antes/` (5 arquivos), `.../pack-antes/world.hlsli` e
`logs/gfx-unify-001/host-copa/antes/` (6 arquivos). O pack vivo `F2582C42` está restaurado no playable; as CVars
mexidas voltaram ao padrão (`FreezeTime 0`, `PackGpuTimings 0`, `FoliageShadows 1`).

Causa de o Link não projetar (item 3 acima): a grama dinâmica 0.9.10 passa de 300 mil vértices por quadro, o teto
era 180 mil e `ReadWorldGeometry` devolvia vazio ao estourar, levando cenário e Link juntos.

Mudanças (minhas, salvo a copa):
- `world_postprocess.h`/`interpreter.cpp`: `MaxWorldGeometryVertices` 540000. Ao encher, a captura mantém o que
  coube (`WorldGeometryOverflowed()` para o aviso).
- `WorldPass.cpp`: aviso de estouro, de recusa (motivo em `GeometryShadow::lastFailure`) e de sucesso, uma vez por
  cena. Distância das cascatas limitada a `gDeveloperTools.SunShadowDistance` (padrão 4000 u, 500–20000). Com o
  plano distante de 12800 u, a cascata 0 tinha ~3500 u e o Link cabia em ~3 texels.
- `ShaderPacks_ReplacesVanillaShadows()` (WorldPass.cpp) entra no `LinkSpan_RenderSuppressVanillaShadows()`
  (`OotNativeView.cpp`): com mapa solar ativo, cena em `UsesSolarGeometry` e sol acima de ~2°, a sombra dos pés e os
  círculos do jogo somem. `gDeveloperTools.KeepVanillaShadows 1` os devolve. À noite e fora dessas cenas, a do jogo
  volta (não há sombra da lua).
- Pack `lib/world.hlsli`: `SunDaylight()` passa a seguir a elevação do sol (2° a 7°), não a hora.
- **Copa (Codex, `gpt-6.1-sol`, PATCH `6831e3c6…` em `logs/gfx-unify-001/host-copa/PATCH-codex.diff`).** Opção (a):
  - marcadores também no `polyXlu` com `FAST_WORLD_GEOMETRY_CUTOUT_ONLY`, que só admite recorte, nunca sólido;
  - filtro genérico em `alpha_cutout.h`: estatística do alfa no `UploadTexture` (≥2% buracos, ≥2% sólido, ≤5%
    intermediário), redução simbólica do combiner até uma textura, blender `src·a + dst·(1−a)`, `ZMODE_XLU`;
  - variante do PS do jogo (`PSFoliageShadow`, `clip(a − 0,5)`) só para o mapa;
  - CVar `gDeveloperTools.FoliageShadows` (padrão 1).
  Ajuste meu: a CVar no `WorldPass.cpp` lida pelo mesmo caminho do resto do arquivo (o `CVarGetInteger` do Codex não
  tinha include garantido). Limites de recorte inalterados (1 Mi floats, 512 lotes).

Build: `rebuild7.ps1` com lus `interpreter, Fast3dWindow, gfx_direct3d11, gfx_dxgi` e soh `WorldPass, GeometryShadow,
z_play` (os headers mudam o layout de `TextureData`, `ShaderProgramD3D11` e `WorldCutoutBatch`). Compilou e linkou
sem aviso. O exe anterior ficou em `exe-backups`.

Prova em jogo (Hyrule Field):
- Link em (300, 0, 2400), 16h, perto: a faixa da sombra fica em 0,76 (p50) do quadro sem sombra do pack, contra 0,97
  no chão aberto. Às 17h fica em 0,76 e projeta comprida. A sombra do jogo não aparece. A grama projeta riscos.
- Copa em (−990, 0, 1110), A/B pela CVar na mesma sessão, com o quadro estabilizado (média 85,8 × 86,0):
  - 12h: manchas de folhagem junto aos troncos;
  - 16h: o recorte das duas copas aparece na parede (p5 0,78, p25 0,86);
  - no modo cascata, a copa vira oclusor;
  - o rio não muda (p50 1,00; o resto é a animação da água);
  - nenhum `World cutout capture full` nem `Foliage shadow shader unavailable` no log;
  - `sun_cascades` com copa: 0,10–0,12 ms.

Não verificado:
- outras cenas com geometria solar (Kokiri, Lost Woods, Cemitério) com `FoliageShadows 1`;
- MSAA 1×;
- A/B bit a bit com a CVar em 0 contra o exe `8647458D`.

Limite conhecido: a copa XLU continua sem gravar profundidade, então o pack ilumina e sombreia os pixels da copa pela
profundidade do fundo (opção (b) do Codex, que muda o desenho principal).

## 11/11/2026 16:45 — resolução do mapa de sombra nas configurações (exe `FC19CA63`, pack `F2582C42`, sem commit)

Pedido do usuário: poder escolher a resolução do mapa de sombra nas configurações. Trabalho meu.

- Menu: Settings → Graphics → Advanced Graphics Options → **Shadow Map Resolution** (`gSettings.ShadowMapResolution`):
  Low 512, Medium 1024 (padrão), High 2048, Ultra 4096 por cascata. Rótulos em inglês, como o resto do menu do SoH.
- `SolarCascades.h`: `MinTileSize`/`MaxTileSize`, `ClampTileSize()` (potência de dois em 512–4096) e `Build(…, tileSize)`.
  4096 × 3 cascatas = 12288 de largura, dentro do limite de 16384 do DX11.
- `GeometryShadow`: o lado da cascata deixa de ser constante. `CreateTarget()` cria a textura,
  `ResizeSolar()` recria só ela em jogo (em falha mantém a anterior) e o texel e as viewports seguem `solarTile`.
  Luz pontual continua em 512 por face.
- `WorldPass.cpp`:
  - a escolha vai no snapshot;
  - o Prepare redimensiona antes de desenhar e registra `mapa de sombra solar: A → B por cascata`;
  - um tamanho recusado pela GPU não é tentado de novo a cada quadro;
  - a criação do pack cai em 1024 se o tamanho pedido falhar, num objeto novo para não vazar recursos.
  - A conta de memória e o log do mapa usam o tamanho vivo.
- O pack não muda: lê o tamanho do atlas por `GetDimensions`, e o texel vem nas constantes. A névoa do FogreMaster também
  usa `GetDimensions`.

Build: `rebuild7.ps1 -Lus @() -Soh WorldPass,GeometryShadow,SohMenuSettings`. Compilou e linkou limpo. Backup em
`logs/gfx-unify-001/host-resolucao-sombra/antes/`.

Prova em jogo: sessão `20261111-163659-d1e852`, Hyrule Field 16h congelado, Link em (−990, 0, 1110), MSAA 4×,
1920×1009, pack normal. Evidência em `logs/gfx-unify-001/evidence-resolucao-sombra-20261111/`
(`comparacao-resolucao-sombra.png` e `r512…r4096.png`).

| Resolução | `sun_cascades` (mediana) | Pack inteiro (mediana) | Memória do atlas |
| --- | --- | --- | --- |
| 512 | 0,057 ms | 7,96 ms | 3 MB |
| 1024 | 0,118 ms | 8,02 ms | 12 MB |
| 2048 | 0,289 ms | ~8,1 ms | 48 MB |
| 4096 | 0,878 ms | 8,77 ms | 192 MB |

Na parede, o recorte das folhas vai de borrão (512) a folha por folha (2048 e 4096). O gradiente médio no recorte da
parede sobe de 9,02 para 10,49.

Não verificado:
- o menu aberto na tela (`gWindows.Menu` pelo console não abre a janela; a string está no exe);
- falta de memória de vídeo em 4096.

Armadilha: `set gCheats.FreezeTime 1` pelo console não liga o gancho do cheat. Ele só vale se já estiver 1 na
config ao abrir o jogo. Sem isso o horário corre, cai a noite e aparecem Stalchildren. A config ficou em 1024,
`FreezeTime 0` e `PackGpuTimings 0`.

## 11/11/2026 17:15 — copa grava profundidade (exe `95228178`, pack `F2582C42`, sem commit)

Pedido do usuário: a copa (XLU) deve gravar profundidade, com 3 subagentes Codex. Três abordagens em paralelo
(`gpt-6.1-sol`, esforço alto), pastas em `scratchpad/codex-copa-prof-{a,b,c}`:

- **Codex A (host, adotado)**: passe extra só de profundidade, sem mexer no desenho de cor.
  - Mesmo filtro genérico da sombra da copa (`xluCandidate` + `IsCutoutTexture`), sem lista de objetos.
  - `interpreter.cpp`: CVar `gDeveloperTools.FoliageDepth` (padrão 1; 0 = comportamento anterior) e `pendingFoliageDepth`.
    Lote separado quando muda e, depois do `DrawTriangles`, `mRapi->DrawFoliageDepth(n, MainDrawFramebuffer())`.
  - `gfx_direct3d11.cpp`: `GetFoliageDepthShader()` (PS do jogo + `clip(a − 0,5)`; sob MSAA, variante `ps_4_1` por
    amostra com `SV_SampleIndex`) e `DrawFoliageDepth()`.
    - Só no framebuffer do mundo (RTV/DSV conferidos), fora de decal e de stencil.
    - Clona o depth-state vivo com escrita ligada e usa blend com máscara de cor 0.
    - Restaura PS, depth, blend e raster.
  - `gfx_rendering_api.h`: virtual nova depois de `DrawTriangles` (muda a vtable: todos os TUs que usam `mRapi`
    foram recompilados); `gfx_direct3d_common.h`: caches. `WorldPass.cpp` liga o recorte XLU também quando só a
    profundidade está ativa.
- **Codex C (host, não usado)**: promover o próprio desenho XLU (escrita de profundidade + descarte no desenho de cor).
  Um draw só, mas muda a borda das folhas e a sobreposição entre folhas da mesma árvore.
- **Codex B (pack, não adotado)**: `ReconstructSurface` com confiança, correção pelo plano do receptor no PCF, halo e
  contraluz (`unified-copa-b/`, pack `7C1A3DA3`, validate 24/0). Não adotado pelo A/B abaixo.

Ajuste meu: a leitura da CVar no `WorldPass.cpp` passou para `Ship::Context…GetConsoleVariables()->GetInteger`.
Backup em `logs/gfx-unify-001/host-copa-profundidade/antes/`, patch do Codex A em `…/PATCH-codex-a.diff`.

Build pelo `rebuild7.ps1`. Recompilados: no lus, interpreter, Fast3dWindow, Fast3dGui, gfx_direct3d11, gfx_dxgi,
gfx_opengl e gfx_metal; no soh, WorldPass. Compilou e linkou limpo.

Prova em jogo: sessão `20261111-170420-10f3ff`, Hyrule Field, Link em (−990, 0, 1110), câmera eye (−820, 280, 1480)
at (−1030, 60, 1030), horário congelado. Evidência em `logs/gfx-unify-001/evidence-copa-profundidade-20261111/`
(`comparacao-copa-profundidade.png`).

- Diagnóstico 12h, MSAA 4×:
  - com `FoliageDepth 0` a copa some do diagnóstico, porque os pixels herdam a profundidade da parede;
  - com 1 ela aparece com a cor da própria cascata.
- MSAA 1× (`msaa1-depth1-16h-diag.png`): mesma coisa, e a sombra das folhas na parede aparece.
- Quadro normal 12h/16h:
  - a árvore de trás perde o tom marrom que vinha da parede;
  - sobre o rio, a copa deixa de receber o tratamento de água do pack.
  - Fora da copa, a diferença 0×1 é só animação (grama, coração, partículas).
- Log sem erro nem WARN.

A/B do pack com a profundidade ligada: sessões `20261111-170754-7a58e8` (A, pack vivo `F2582C42`) e
`20261111-170954-a87947` (B, `7C1A3DA3`). 12h/16h/17h, MSAA 4×, 1920×1009, `PackGpuTimings`. Medianas em ms:

| Passe | A vivo | B Codex |
| --- | --- | --- |
| contact | 0,28–0,29 | 0,38–0,39 |
| gi | 0,44 | 0,65 |
| gi_filter | 0,49 | 0,72 |
| diffuse | 1,19 | 1,66 |
| unbound | 3,72–3,78 | 4,57–4,63 |
| **total** | **8,05–8,07** | **9,92–9,94** |

- Visualmente B quase não muda: luma média da copa ±1 nível (`ab-copa-A-vs-B.png`).
- Com a profundidade do host, o pack vivo já não mostra acne nem halo visível na copa.
- Decisão: **B não entra**; custa +1,87 ms (+23%).
- O total de A (8,05) bate com a medida anterior em 1024 (8,02): o passe de profundidade fica no desenho do mundo, fora
  dessa conta, e não foi medido à parte.

Não verificado:
- outras cenas solares (Kokiri, Lost Woods, Graveyard);
- interpolação de quadros;
- custo isolado do draw extra de profundidade.

Ao fim: pack `F2582C42` reinstalado; config com `FreezeTime 0`, `PackGpuTimings 0`, `FoliageDepth 1`, MSAA 4 e 1024.

## 11/11/2026 18:05 — crash da vtable corrigido; copa em outras cenas (exe `7E4B4EF8`, pack `F2582C42`, sem commit)

**Crash no exe `95228178`:** 0xc0000005 ao entrar em Kokiri Forest (`entrance 211`, sessão `20261111-175415-0742dd`,
log em `game-crash.log`). A pilha cai em `GfxRenderingAPIDX11::GetFramebufferTextureId`, chamado de `SubmitFogGrid`
(`soh/soh/native/OotNativeViewGame.cpp:227`, névoa do FogreMaster).
- Causa: a virtual `DrawFoliageDepth` entrou no meio do `GfxRenderingAPI`. O `OotNativeViewGame.obj` não foi
  recompilado e chamava `SupportsFogVolume()` pelo slot antigo, que passou a ser outra função.
- Hyrule Field não caiu porque lá a névoa não passa por esse caminho.
- Correção minha: `DrawFoliageDepth` deixa de ser virtual. A vtable volta à original, e com ela os objetos antigos e
  as DLLs de mod.
  - Declaração no `GfxRenderingAPIDX11` (`gfx_direct3d_common.h`), sem `override`.
  - O interpreter chama por `static_cast<GfxRenderingAPIDX11*>`: `pendingFoliageDepth` só liga quando o filtro já
    achou o backend DX11.
- Backup em `logs/gfx-unify-001/host-copa-profundidade/antes-abi/`.
- Rebuild dos TUs compilados com a vtable errada:
  `rebuild7.ps1 -Lus interpreter,Fast3dWindow,Fast3dGui,gfx_direct3d11,gfx_dxgi,gfx_opengl,gfx_metal -Soh WorldPass`.
  Limpo.

**Outras cenas** (sessões `20261111-175415-0742dd` e `20261111-180008-53ce0a`, `FoliageDepth` 1×0):
- Kokiri Forest: carrega sem crash no `7E4B4EF8`.
- Nas quatro cenas abaixo, a diferença 1×0 fica entre 0,1% e 3% dos pixels e é só animação (partículas, Link).

| Cena | Copa XLU recortada em vista? | Observação |
| --- | --- | --- |
| Kakariko (`entrance db`, En_Wood02 em (−860, 0, 522)) | sim | igual a olho; Kakariko está fora da `UnboundArea` |
| Kokiri Forest | não (vila e céu) | igual |
| Lost Woods (`entrance 11e`) | não | igual |
| Graveyard (`entrance e4`) | não | igual |

## 11/11/2026 18:20 — diagnóstico e custo da copa com profundidade (exe `CBF84C3D`, pack `F2582C42`, sem commit)

Pedido do usuário: continuar com subagentes Codex. A cota semanal estava em 88%, por isso lancei 2 Codex
(`gpt-6.1-sol`, esforço alto) em vez de 3, pastas `scratchpad/codex-copa-{filtro,diag}`.

**Codex "filtro" (análise, sem patch):** `work/NOTAS.md`, com 214 arquivos XLU varridos.
- Lista dez candidatos que podem passar no filtro: teias da Deku Tree, cerca do curral, caniços e vitórias-régias da
  pescaria, penas de cucco, outras árvores do En_Wood02, broto da Deku Tree, terra das lápides, chamas, marca de
  impacto e bolhas.
- Todos são condicionais: sem os texels da ROM não dá para confirmar.
- O "bug de build" que ele relata é falso: ele leu o host durante a minha correção da vtable.

**Codex "diag" (patch de host, aplicado):** `logs/gfx-unify-001/host-copa-diag/PATCH-codex-diag.diff`. Apliquei a
versão `…-ajustado.diff`, com o contexto sem `override`. Backup em `host-copa-diag/antes/`. Nada muda com as CVars em 0.
- `gDeveloperTools.FoliageDepthDebug 1` pinta de magenta a 50% os texels que o draw extra grava.
- `FoliageDepthCounts` sai a cada 300 quadros, com draws e triângulos.
- Seção `foliage_depth` no `PackGpuTimings`: soma dos intervalos de GPU por quadro, anel de 8 quadros, até 256
  intervalos.
- Sem virtual nova. O patch muda o layout do `GfxRenderingAPIDX11`, então recompilei todos os TUs que incluem
  `gfx_direct3d_common.h`: `rebuild7.ps1 -Lus interpreter,Fast3dWindow,gfx_direct3d11,gfx_dxgi -Soh WorldPass`.
  Compilou e linkou limpo.

Prova em jogo: sessão `20261111-181318-7b581b`, evidência em
`logs/gfx-unify-001/evidence-copa-diagnostico-20261111/`.

- **Hyrule Field, Debug 1** (`hf-debug1.png`): magenta só nas copas, as duas árvores e as distantes. Água, cerca,
  grama e Link ficam sem magenta.
- **Custo** (Debug 0, MSAA 4×, 1920×1009): `foliage_depth` com mediana **0,104 ms**, p95 0,11, por 7 draws e 21
  triângulos por quadro.
  - Com `FoliageDepth 0`: 0 draws e 0 ms.
- **Suspeitos do Codex com Debug 1:**
  - Deku Tree, saguão (`entrance 0`): teia do chão, teia da parede e cipós sem magenta; contadores 0.
  - Lon Lon Ranch, curral (`entrance 157`): cerca sem magenta; contadores 0.
  - Pescaria, lago (`entrance 45f`): caniços sem magenta; contadores 0.
  - **Falso positivo na cabana da pescaria** (`fish-parede-debug1.png`): dois cartazes, a mandíbula de peixe e a
    corrente da lanterna passam no filtro. São decorações XLU recortadas, rentes à parede.
    - Quadro normal com `FoliageDepth` 1×0 idêntico (`fish-parede-d1/d0.png`).
    - Gravar a profundidade dos texels opacos delas é correto, então não pede exclusão.
- Não identificado: 1 draw de 3 triângulos por quadro durante a transição Deku Tree → Lon Lon Ranch e na chegada.
  Nada visível na tela, e a segunda chegada deu 0.

Não verificado:
- penas de cucco, chamas, marcas de impacto e bolhas (precisam de evento em jogo);
- interpolação de quadros;
- troca de resolução.

Config ao fim: `FreezeTime 0`, `PackGpuTimings 0`, `FoliageDepth 1`, `FoliageDepthDebug 0`, MSAA 4 e 1024; pack
`F2582C42`.

## 11/11/2026 21:25 — copa: casos que faltavam; nuvens M10 v2 adotadas (exe `CBF84C3D`, pack `F5A1F15A`, sem commit)

### Copa com profundidade: o que faltava (`FoliageDepthDebug 1`)

Sessão `20261111-185005-8b2f99`. Evidência em `evidence-copa-diagnostico-20261111/`.

- Hyrule Field com interpolação a 20 fps (`hf-interp20-debug1.png`) e resolução interna 0,75 e 1,5
  (`hf-res075/150-debug1.png`): a copa segue em magenta, sem deslocamento.
- Kakariko: penas de cucco (`spawn 25 0`) ficam brancas e a copa da árvore fica magenta (`kak-cucco-debug1.png`).
- Deku Tree (`entrance 0`), nada em magenta:
  - chama de tocha acesa (`spawn 94 1024`, Obj_Syokudai 0x400);
  - Shabom (`spawn 45 0`, En_Bubble);
  - faísca e rastro do golpe de espada na parede (`deku-tocha-bolha-debug1.png`, `deku-parede-golpe-debug1.png`).
- Com isso, o único falso positivo visto segue sendo o das decorações da cabana da pescaria (seção 18:20), que é
  inofensivo.

### M10 v2: nuvens sem faixas, com sombra no chão e borda no pôr do sol

**Trabalho do Codex** (`gpt-6.1-sol`, esforço alto, `scratchpad/codex-nuvens2`). Só pack, três fontes:
`lib/clouds.hlsli`, `lib/clouds_config.hlsli` e `unbound.hlsl`.
- Marcha determinística por pontos médios, sem dither:
  - passo-alvo de 200 unidades, de 12 a 48 amostras (64 em contraluz);
  - último segmento parcial;
  - powder com escala fixa.
- Sombra das nuvens também sobre a luz assada, com teto de 0,65 e só fora da sombra geométrica.
  - Cai com o sol baixo e com a chuva (fica em 10%); à noite, zero.
  - Mesma `UnboundArea` e mesmo domínio das cascatas.
- Borda iluminada ao pôr do sol pela espessura integrada, sem marcha extra.
- Manifesto, 8 passes e bindings sem mudança. 24 casos do validador e 19 compilações M10, `world` +0,72% de
  instruções.
- Entrega: `logs/gfx-unify-001/unified-nuvens2/` (pack, `PATCH.diff`, `NOTAS.md`, previews).

**Prova em jogo (Claude)**: Hyrule Field, câmera livre fixa (eye 220,75,1249; at 170,105,1600), MSAA 4×,
1920×1009, horário congelado. Sessões A `20261111-205432-444e41` (pack `F2582C42`) e B `20261111-205634-9d1e52` (v2).
Evidência em `evidence-nuvens-v2-20261111/`.

| Caso | Pack anterior | v2 |
| --- | --- | --- |
| 12h, horizonte | faixas diagonais | lisas (`ceu-12h-A-B-C24.png`) |
| Chuva (`rainstorm 1`) | moiré forte | lisas (`chuva-A-B-C24.png`) |
| 17h | sem faixas novas | idem, mais suave |
| 17h olhando o sol (oeste) | — | borda clara nos contornos (`C24-17h-oeste-borda.png`) |
| 22h | escuras | escuras, sem faixas |
| Chão às 12h | −1,5% | −31% na área ao sol (`razao-chao-B-sobre-A.png`) |

- A sombra não escurece o que já estava na sombra do relevo. Vista de cima, aparece como mancha alongada e suave
  (`C24-modo3-fator-sombra-alto.png`, `C24-modo0-sombra-alto.png`), sem corte reto visível.
- As nuvens não andaram entre as sessões com `FreezeTime 1`, o que deixou o A/B pareado. Não conferi a deriva
  com o tempo correndo.

**Custo de GPU.** Entre sessões não dá para comparar: a GPU (RTX 3060 a ~51% de uso, P3) muda de clock, e o
mesmo pack variou até 0,8 ms no `unbound`. Por isso medi na mesma sessão, ligando e desligando as nuvens pelo
seletor de depuração (`KOKIRI_CLOUDS_DEBUG 1`, `PrevTime` 32770/32771). Os packs só de medição estão em
`unified-nuvens2/timing/`, gerados por `make_multi.py` e `make_multi2.py`. Passe `unbound`, mediana:

| Variante | Nuvens ligadas | Desligadas | Custo das nuvens |
| --- | --- | --- | --- |
| anterior (12 passos + dither) | 4,21–4,24 | 2,48–2,53 | ~1,72 |
| v2, passo 200 (adotada) | 5,46–5,49 / 4,80–4,97 | 2,49–2,55 | ~2,4–3,0 |
| v2, passo 300 | 4,20–4,26 | 2,48–2,55 | ~1,72 |
| v2, passo 400 | 3,96–3,99 | 2,48–2,55 | ~1,46 |

- O teto de passos (24, 32 ou 64) não muda o custo além do ruído (±0,35 ms na mesma sessão). Quem pesa é o
  passo-alvo na faixa média do céu.
- Com passo 300 o custo volta ao do pack anterior, mas aparecem linhas horizontais finas nas nuvens baixas.
  Com 400 elas ficam mais fortes (`ceu-12h-passo-200-300-400.png`).
- Decisão: **adotada a v2 como o Codex entregou** (passo 200, teto 64). Ela custa +0,65 a +1,25 ms com o
  horizonte dominando a tela, menos com pouco céu (vista do chão: +0,29 ms sobre desligado). Para máquina fraca,
  `KOKIRI_CLOUD_STEP_LENGTH 300` empata o custo com o anterior.
- No chão, a sombra das nuvens custa ~0,29 ms (vista de cima, variante de 24 passos).

Pack vivo `logs/gfx-unify-001/unified/pack` = `unified-nuvens2/pack` (0 diferenças), validador 24/0, build
`F5A1F15A`, instalado no playable. Backup do anterior em `logs/gfx-unify-001/pack-before-m10v2-20261111/`
(pack e `KokiriUnboundFull-F2582C42.zip`).

Observado e não atribuído: logo depois de `entrance cd`, o cartão do nome da área aparece escuro e borrado no céu,
perto do horizonte, até sumir. Não testei no pack anterior no mesmo quadro.

Queda não relacionada: numa sessão (`20261111-210318-766e04`), `Rando::Context::IsSeedGenerated` recebeu `this`
nulo em `FileChoose_DrawWindowContents`, logo depois de `shiplua_open_file 0`. Esperar 20 quadros na seleção de
arquivo antes do comando evitou a queda nas 4 sessões seguintes.

Config ao fim: `FreezeTime 0`, `PackGpuTimings 0`, `FoliageDepth 1`, `FoliageDepthDebug 0`, interpolação 60,
resolução 1, MSAA 4 e 1024; pack `F5A1F15A`.

## 11/11/2026 22:30 — M05 provado em Zora's River; caixas d'água e grade de sondas no host; Zora's River como área Unbound; deriva das nuvens; A/B da calibração M02b do Codex (exe `F60E0050`, pack `18CFE58E`, sem commit)

Evidência em `logs/gfx-unify-001/evidence-m05-nevoa-20261111/` (capturas, `nevoa-metricas.txt`,
`m05-translacao-pura.txt`, scripts `cap.py`/`flow.py`/`fogab.py`, diffs do host em `host/`).

### M05 (corrente da água, trabalho do Codex em `host-water-current`; prova e ajustes meus)

Medido com log temporário (já removido) e `gDeveloperTools.WaterSolver 1`:

- Host: trecho de entrada com `speedCode=2`, `dir=62` → U=(−23,3; 117,7) u/s (120 u/s). O Link solto na água foi
  levado a 120–121 u/s (P de 1286→1545 em 2,2 s; 1545→1799 em 2,14 s) até sair da cena pela foz. Perto da saída
  `dir=51` → U=(−114,8; 34,9), a curva do rio. A corrente publicada bate com a deriva real do Link.
- Shader: pack de depuração pintando a corrente recebida (R/G = X/Z, B = caminho com corrente). Solver 0 = oliva
  (zero) em todo o rio; solver 1 = azul-claro (R 154→149, G 154→183: X levemente negativo, Z positivo); fora da
  janela de 2048 u do campo fica oliva.
- Direção do detalhe: variante com uma camada só (período 1000 s) e corrente a 10% mede, por correlação de fase
  em R−G, dy +28,5 px/s e dx 0 a −2,5 px/s; a projeção da câmera prevê +32,8 e −2,2. Desce o rio. Medir na
  velocidade real não dá: 24 u por quadro de captura (PrintWindow ~0,2 s) e o crossfade de 6 s quebram a
  correlação.
- Sem pulsação: na água real, contraste por 0,5 s com CV 0,05 e |dI| máx/mediana 1,15 em 8 s, sem quedas
  nos resets de 3/6 s.

Três problemas achados e corrigidos (o M05 era invisível em jogo):

1. **Pack:** Zora's River (0x54) não estava em `UnboundArea` (`lib/world.hlsli`). A cena caía no passthrough e
   na linha que retorna antes da água (`unbound.hlsl:261`). A água do pack nunca rodava ali. Acrescentei 0x54
   ao pack vivo, que passa a ser `18CFE58E` (validador 24/0). A cena ganha o tratamento Unbound inteiro (luz,
   sombra, atmosfera, água). Visual conferido no trecho da entrada e com o Link nadando (esteira e refração).
   Backup: `logs/gfx-unify-001/pack-before-zora-unbound-20261111/` (com `KokiriUnboundFull-F5A1F15A.zip`).
2. **Host, `WorldPass.cpp` (`CaptureScene`):** publicava as 8 primeiras caixas d'água da sala por índice.
   Zora's River tem 22, e a caixa sob a câmera ficava de fora. Agora publica as 8 mais próximas do olho
   (distância ao retângulo XZ e à superfície), empate por índice. Genérico, sem lista de cena.
3. **Host, `WaterRipple.cpp` (`NearbyWater`):** da margem, o ponto preso à borda da caixa caía no barranco
   (leito acima da superfície) e a corrente zerava. Agora usa uma grade 5×5 de sondas (±192 u, presas à
   caixa) e tira a média das correntes válidas. Da margem da entrada, 6 de 25 sondas válidas e
   U=(−23,3; 117,7).

O M05 só age com `gDeveloperTools.WaterSolver 1` (águas rasas). A config fica em 0, o valor original.

### Nuvens com o tempo correndo

`FreezeTime 0`, Hyrule Field, câmera fixa no céu, 15 s: a massa grande quase não muda (deriva lenta de um deck
distante), os fiapos mudam, |dI| 3,9–5,7 níveis de cinza, sem salto. Com `LINKSPAN_HAS_WEATHER` a deriva usa
`WeatherData[0].z` (segundos de jogo). O `/20` em `clouds.hlsli:27` é só o caminho reserva.
**Pendência:** `motes.hlsli:33` divide `SceneData[0].z` por 20, mas o host já entrega segundos
(`WorldPass.cpp:308`). O vaivém e a cintilação das partículas correm 20× mais devagar que o escrito. Corrigir é
decisão de visual.

### M02b: calibração do Codex (`scratchpad/codex-fog-calib`, cópia em `logs/gfx-unify-001/fog-calib-m02b-20261111/`)

Trabalho do Codex (gpt-6.1-sol, alto):

- Diagnóstico: o chão ganha só +3,5% de Y, mas perde 55,6% de contraste. A causa é a mistura linear somada
  à retirada da sombra do pack sobre a névoa; não há alpha contado duas vezes.
- `PATCH.diff` em `WorldPass.cpp`: CVar `gDeveloperTools.FogLayerMode`, com 6 variantes de composição
  compiladas na ativação. 0 = atual; 1 = F/2; 2/3/4 = τ×0,5/0,25/0,125; 5 = sem camada. Sem virtual nem
  mudança de layout.

Apliquei o patch (com backup em `fog-calib-m02b-20261111/antes/`), que entrou limpo com deslocamento de 21
linhas, e compilei só o `WorldPass`: exe `F60E0050`. Os modos trocam ao vivo (log `FogLayerMode=N`).

A/B em Kokiri, MSAA 4×, LOD 1, câmera eye (−60,70,960) → at (−60,30,600), média de 3 quadros. M02 = pack vivo
sem a chave; M02b = o mesmo pack com `"fog":"over"` no `world` (`35503DD9`), mesmo exe. Y/CV no chão central
(sRGB decodificado):

| | M02 | modo 0 | modo 2 | modo 3 | modo 5 (sem névoa) |
|---|---|---|---|---|---|
| 12h | 0,232 / 0,246 | 0,221 / 0,089 | 0,171 / 0,185 | 0,134 / 0,283 | 0,085 / 0,663 |
| 22h | 0,223 / 0,178 | 0,220 / 0,119 | 0,168 / 0,095 | 0,119 / 0,180 | 0,059 / 0,460 |

- O modo 3 (τ/4) devolve o contraste da M02 (+15% às 12h, +1% às 22h). O chão fica 42–47% mais escuro que na
  M02 (névoa mais fina) e é o mais parecido no olho (`nevoa-ab-m02-m0-m2-m3.png`). Os modos 0 e 2 ainda lavam.
- A M02 não é referência limpa: as janelas vermelha e azul em primeiro plano saem vivas na M02, sem névoa,
  provavelmente porque são desenhadas depois do passe legado. Na M02b recebem névoa.
- Recomendação: modo 3 como fator inicial, se a M02b for ligada. A correção definitiva, como diz o Codex, é a
  extinção no provider ou no March, antes de saturar o alpha FP16.
- O pack vivo continua sem `"fog":"over"`: a M02b segue desligada, e a CVar não muda nada sem a chave.
- Não feito: MSAA 1×, LOD 0/2, tempo de GPU do composite e a calibração da cor noturna da 0.26.0.

**Armadilha de teste:** o `PrevTime` (com FreezeTime) muda o `dayTime` na hora, mas Kokiri escolhe a luz de dia
ou noite ao carregar a cena. Para comparar 12h × 22h, mudar a hora e recarregar a cena (`entrance 211`). O
primeiro braço noturno saiu inválido por isso e foi refeito.

### Outros

- O cartão de título da área ("Zora's River", "Hyrule Field") sai fantasmado sobre a água e o céu: passa pelo
  passe `world`. É o mesmo item não atribuído da seção anterior.
- A queda da seleção de arquivo (`IsSeedGenerated` com `this` nulo) voltou uma vez com 20 quadros de espera. Com
  45 quadros, 6 sessões seguidas passaram.

Config ao fim: `FreezeTime 0` (sem `PrevTime`), `WaterSolver 0`, sem `FogLayerMode`, `PackGpuTimings 0`,
`FoliageDepth 1`, `FoliageDepthDebug 0`, interpolação 60, resolução 1, MSAA 4. Exe `F60E0050` (backup em
`exe-backups/`), pack `18CFE58E`. Nada commitado.

## 11/11/2026 22:55 — M02b ligada no pack vivo com o modo 3 como padrão (exe `9926BC40`, pack `35503DD9`, sem commit)

Decisão do usuário depois do A/B da seção 22:30: ligar a M02b com o modo 3.

- Pack vivo (`logs/gfx-unify-001/unified/pack/shaders/linkspan-v2.json`): `"fog": "over"` no passe `world`. É
  o mesmo pack do braço M02b do A/B (`35503DD9`), validador 24/0. Não muda contrato: a chave já existia.
- Host (`WorldPass.cpp`): `DefaultFogLayerMode = 3` passa a ser o padrão da `gDeveloperTools.FogLayerMode`
  (antes 0) e também o valor para CVar fora do intervalo. A CVar continua servindo para A/B ao vivo. Só vale
  para pack com `"fog":"over"`; sem a chave nada muda. Recompilado só o `WorldPass`: exe `9926BC40`.
- Prova em Kokiri, config sem `FogLayerMode`, mesma câmera e média de 3 quadros da seção 22:30: o log mostra
  `FogLayerMode=3` sem CVar. Y/CV no chão central: 12h `0,132 / 0,270` (braço modo 3: `0,134 / 0,283`); 22h
  `0,132 / 0,160` (braço: `0,119 / 0,180`). A diferença das 22h fica no ruído entre sessões (exposição
  adaptativa e motes). As janelas do primeiro plano recebem névoa nas duas horas.
- Evidência em `logs/gfx-unify-001/fog-over-modo3-20261111/`: `nevoa-m02-vs-m02b-modo3.png` (M02 antes × M02b
  modo 3, 12h e 22h, recortada à direita porque o console cobre o canto esquerdo das capturas novas),
  `fog12-live/`, `fog22-live/`, e em `antes/` o pack, o zip instalado, o `WorldPass.cpp` e a config anteriores.
- Ressalva: o modo 3 é calibração de composição no host, igual para qualquer pack com `"fog":"over"`. Um fator
  por pack exigiria campo novo no manifesto, ou seja, RFC. A correção de fundo continua sendo a extinção no
  provider ou no March, antes de saturar o alpha FP16.

Config ao fim igual à de antes do teste (conferida chave a chave contra `antes/shipofharkinian.json`). Nada
commitado.

## 12/11/2026 06:40 — matriz MSAA×LOD da M02b, motes em segundos, cartão de título fora do pack (exe `4AD5A0CA`, pack `56BD59C7`, sem commit)

Trabalho meu, sem Codex (cota semanal em 94%, veredito "apertado").

### Matriz da névoa M02b, modo 3 (`logs/gfx-unify-001/fog-matriz-msaa-lod-20261112/`)

Kokiri, mesma câmera da seção 22:30, 12h e 22h × MSAA {4×, 1×} × LOD {0, 1, 2}, 10 s de espera por estado e média
de 3 quadros. O LOD é `gDeveloperTools.FogVolumeQuality` (`z_play.c:1435`) e troca ao vivo: o log mostra
`Fast3D fog LOD mode=N`. **O MSAA não troca pelo console:** só pelo menu (`SohMenuSettings.cpp:378`) ou na abertura
do jogo. O braço de 1× foi uma segunda sessão com `MSAAValue 1` na config, confirmado pelo `msaa=1` no log de tempo.

- Imagem: o erro contra MSAA 4×/LOD 1 fica entre 0,0023 e 0,0054 de Y, na borda e no plano. A diferença entre
  duas séries da mesma configuração fica entre 0,0016 e 0,0053. Nenhuma combinação sai do ruído, e o erro não se
  concentra nas bordas: sem defeito de resolve ou upscale. O chão central varia de 0,132 a 0,148 às 12h e de 0,120
  a 0,130 às 22h. Tabela em `matriz-metricas.txt`, folhas em `matriz-12h.png` e `matriz-22h.png`.
- Custo (`PackGpuTimings 1`, lotes de 300 quadros, 1920×1009): `fog_composite` tem mediana de 0,108–0,113 ms
  e p95 ≤0,115 ms nas 12 configurações. Não depende de MSAA nem de LOD. Picos isolados vão a 0,8–1,2 ms. Total do
  pack: 8,9–9,1 ms com LOD 1 em 4×, 9,9 ms com LOD 0, 8,9 ms com LOD 2, e 7,9–9,8 ms em 1×. Logs:
  `log-msaa4.log`, `log-msaa1.log`.
- Falta da matriz: a cor noturna da FogreMaster 0.26.0.

### Motes: tempo em segundos (pack `56BD59C7`, validador 24/0)

- Causa: na R029 (10/11) o `SceneData[0].z` vinha em ticks, e `motes.hlsli` dividia por 20. O host passou a
  entregar segundos (`WorldPass.cpp:314`, ticks/20 com interpolação), então o vaivém e o piscar ficaram 20× mais
  lentos. Os vaga-lumes demoravam 75–180 s para piscar.
- Correção: `seconds = SceneData[0].z` em `motes.hlsli` e no reserva de `CloudDrift` em `clouds.hlsli`, que só vale
  sem `LINKSPAN_HAS_WEATHER`. É o comportamento que a sonda de 10/11 mostrou quando foi escrito. Backup em
  `logs/gfx-unify-001/motes-segundos-20261112/antes/`.
- Prova por sonda (`scripts/make_motes_probe_ab.py`: poeira magenta ×11, vaga-lumes forçados; uma versão com e outra
  sem `/20`), Kokiri 12h, 13 quadros em 9 s:

  | | vaga-lumes acesos por quadro | do quadro 0 ainda acesos após 4,5 s | após 9 s |
  |---|---|---|---|
  | com a correção | 45–68 | 12% | 0% |
  | com `/20` | 56–63 | 52% | 40% |

  A grade anda com o vento nas duas, 3 a 10 px por 0,75 s. Esse deslocamento vem do `WindOffset` e não depende do
  `/20`. Com o pack real a diferença fica pequena na imagem: as partículas têm 1–2 px, e a névoa animada e as
  faíscas de Kokiri dominam a variação (`motes-ab.txt`). Folha: `motes-sonda-novo-vs-antigo.png`.

### Cartão de título depois do passe do mundo (exe `4AD5A0CA`)

- Causa: `TitleCard_Draw` escreve no `OVERLAY_DISP` de dentro do `Actor_DrawAll` (`z_actor.c:3311`). Os comandos
  Prepare e Compose do pack entram depois, no mesmo buffer (`WorldPass.cpp:1750/1785`). O cartão era desenhado
  antes do passe, que o tratava como mundo: névoa, exposição e tonemap.
- Correção, só no host e genérica:
  - `ShaderPacks_WorldPassActive()` em `WorldPass.h/.cpp`;
  - o `z_play.c` decide uma vez por quadro: com pack ativo, zera o `alpha` do cartão durante o `Actor_DrawAll` e o
    desenha logo depois do `ShaderPacks_ComposeWorldPass`, com o mesmo gate `HREG(64)/HREG(75)`. Na fase de
    desenho, o `TitleCard_Draw` é o único leitor do `alpha`; os outros leitores estão no update;
  - protótipo local no `z_play.c`, para não mexer em `soh/include` e no layout id.

  Sem pack, o caminho é o de antes, mas não testei em jogo sem pack. O cartão continua antes da fronteira mundo/HUD
  e antes da cópia da pausa, como no vanilla.
- Prova: `entrance cd` a partir da casa do Link, 12h, 16 quadros em 4,5 s, com o exe anterior e com o novo. Antes,
  o texto saía cinza, com máximo de 157–176 e desvio de 35–38 no recorte. Depois, sai branco pleno, com máximo 255,
  desvio 50,5 e fade normal. Folha: `titlecard-depois-do-pack-20261112/cartao-antes-depois.png`. Capturas,
  arquivos do host e backup em `antes/`. O fantasma sobre a água em Zora's River não foi refeito.
- Diff: 27 linhas em `z_play.c` e `WorldPass.h`, mais a função em `WorldPass.cpp`.

Instalados: exe `4AD5A0CA` (backup em `exe-backups/soh-4ad5a0ca.exe`; o anterior em
`titlecard-depois-do-pack-20261112/antes/soh-9926bc40.exe`) e pack `56BD59C7`. Config restaurada a partir de
`motes-segundos-20261112/antes/shipofharkinian.json`. Nada commitado.

## 12/11/2026 08:40 — M13 provado em jogo; flare e bokeh otimizados (exe `4AD5A0CA`, pack `8C3ECD54`, sem commit)

Trabalho meu, sem Codex. Evidência em `logs/gfx-unify-001/m13-camfx-20261112/` (`m13-metricas.txt`,
`m13-folha.png`, `modo0..7/`, `otimizado/`, logs da sessão e `make_m13_teste.py`).

- **Protocolo:** pack de teste = pack vivo + `KOKIRI_CAMFX_DEBUG 1`, com um seletor de 8 modos por `dayTime mod 8`
  (`make_m13_teste.py`): 0 nenhum, 1 vinheta, 2 aberração, 3 flare, 4 bokeh, 5 todos, 6 máscara do flare, 7 máscara
  do bokeh. Cenário: Hyrule Field, `entrance cd`, ~16h com `PrevTime 43686+m` (o campo soma 2 ao `dayTime`),
  câmera eye (300,50,1400) → at (41,155,1425) com o sol no quadro, MSAA 4×, `PackGpuTimings 1`. Contei só os
  lotes de 300 quadros sem troca de modo, e o custo é sempre o acréscimo sobre o modo 0 da mesma sessão.
- **Custo** no passe `tonemap`. Os outros passes ficam iguais entre os modos.

  | efeito | 1ª versão | otimizada |
  |---|---|---|
  | vinheta | +0,00 ms | — |
  | aberração | +0,08 ms | — |
  | flare | +0,69 ms | +0,12 ms |
  | bokeh | +0,99 ms | +0,31 ms |
  | todos | +1,31 ms | +0,50 ms |

- **Otimização** (`lib/camfx.hlsli`, pack vivo `8C3ECD54`, validador 24/0):
  - o flare calcula primeiro a forma (fantasmas e halo) e só lê os 4 texels de visibilidade do `contact` onde a
    forma não é nula;
  - o bokeh só lê distância e atlas nos tiles cujo disco cobre o pixel (`d < 1`), em vez de 18 leituras por pixel.

  Fora dessas regiões a saída já era zero. A máscara do flare saiu idêntica: 32 829 pixels acesos nas duas
  versões, diferença 0,00. A do bokeh não foi exercitada (vazia nas duas). No pack vivo os efeitos continuam
  desligados (`KOKIRI_CAMFX_ACTIVE` 0), então a imagem não muda. Backup em `m13-camfx-20261112/antes/`.
- **Imagem:**
  - vinheta: no canto inferior esquerdo, no chão parado, 0,946 do modo 0, igual à fórmula;
  - aberração: ≤0,65 px só nas bordas;
  - flare: halo e três fantasmas na linha do sol, discretos na força 0,08;
  - bokeh: nesta vista não há fonte clara a 800–1800 u fora do céu, então a máscara sai vazia. Falta um caso com
    luzes distantes, como Kakariko ou o rancho à noite.

  Razões medidas no céu não valem: nuvens e névoa andam nos minutos entre os modos.
- **HUD:** nos modos de máscara a tela inteira vira falso-cor, mas botões, rúpias e mapa saem com as cores normais
  por cima. Os efeitos só atingem o mundo.
- **Falta a decisão de adoção (visual, do mantenedor).** Vinheta e aberração quase não custam; flare e bokeh ficaram
  em +0,12 e +0,31 ms.

Config restaurada (`scratchpad/m13/shipofharkinian-antes.json`). Nada commitado.

## 12/11/2026 10:30 — M03 (AA/bloom/meter-log), TAA M11, sombra da lua e água M12 (vivo restaurado: exe `4AD5A0CA`, pack `872E3A91`, sem commit)

Autoria: os patches de TAA, sombra da lua e água são do Codex gpt-6.1-sol, entregues em `logs/gfx-unify-001/m11-taa-20261112/`,
`lua-sombra-20261112/` e `m12-agua-20261112/` (`PATCH-*.diff` e `NOTAS.md`). A integração, a prova em jogo e os
ajustes listados como "meu" são de Claude. A cota semanal do Codex acabou (98%, volta em 17/11 08:22).

### M03: custo de AA e bloom, gargalo do `meter-log` (`logs/gfx-unify-001/m03-custo-aa-bloom-20261112/`)

- Pack de teste `KokiriM03Teste.zip` (`D9F1C4BB`), com seletor `m03Mode` no `tonemap` e `[branch]` nos dois filtros. Kokiri
  16h, MSAA 4×.
  - O AA custa 0,21 ms.
  - A composição do bloom custa 0,23 ms.
  - O `meter-log` (entrada do bloom e da exposição) custa 0,71 ms à parte.
- `meter-log`: o gargalo é estrutural. O caminho crítico é a medição mais os tiles largos (~1860 px seriais por thread).
  Com o teto de 8 passes, a redução em dois níveis já está perto do ótimo. Testes (`tabela.txt` em cada pasta):
  - desenrolar 4/8 (`meterlog-teste/`): sem ganho;
  - pular grupos (`meterlog-grupos/`): 0,23 ms, mas muda o resultado;
  - intercalar linhas (`meterlog-linhas/`): 0,65 ms.

  Candidato registrado, não aplicado.
- Armadilha: `SceneData` só existe nos passes que declaram o cbuffer b1. O `meter-log` não declara, e um seletor
  ali deu X3004 em jogo (o pack caiu para vanilla).
- **Validador corrigido** (`unified/validate_pack.py`, backup `.bak-20261112`). Ele ignorava o argumento e validava sempre
  `unified/pack`, então um zip de teste "passava" com o pack vivo. Agora valida o zip ou a pasta dada, e um pack
  quebrado de propósito falha. Os validadores do Codex tinham o mesmo erro e ele corrigiu as cópias dele.

### M11: TAA piloto (RFC-M11 em rascunho no `NOTAS.md` do Codex)

- Contrato: b9 `LinkSpanTemporal`, t5/t6/t7 (cor, profundidade e profundidade atual), `LINKSPAN_HAS_TEMPORAL`.
  Dois quadros sem realimentação, peso máximo 0,5 e sem jitter.
- **Ajuste meu no host** (`TemporalCameraCut`, `WorldPass.cpp`): o peso saía 0 porque a flag `info[3]` (matriz
  substituída) alterna 0/3 entre quadro real e interpolado (jogo a 20 Hz, tela a 60 Hz). O corte agora depende só do
  deslocamento. Depois disso a máscara fica 0 fora dos cortes legítimos.
- Resultado:
  - peso 0,5 na grama;
  - rejeição nos motes e nas bordas do Link;
  - custo de +0,22 a +0,26 ms no `tonemap` mais as cópias. A variante `KokiriTAACusto.zip` usa `[branch]` para medir:
    a do Codex calculava o TAA também no modo desligado.
- Não provado: a redução real de cintilação. Capturas a 50 ms foram inconclusivas (`cintilacao/resultado.txt`).
  Um TAA de verdade pede histórico realimentado e jitter, o que exige RFC.
- **Fica como piloto opt-in.**

### Sombra da lua (`lua-sombra-20261112/`)

- O host vira a luz da sombra para `-sunPos` quando o sol está abaixo do horizonte.
- `gDeveloperTools.MoonShadowDebug` (por `dayTime mod 4`): 0 lua, 1 legado, 2 fator em falsa cor, 3 meia força.
- Medido em Kokiri à noite (`caps/resultado.txt`): na faixa de sombra, a luma escurece 4,3% na força cheia e 2,7% na
  meia em relação ao legado. A área iluminada também escurece (1,7% e 1,3%), então o contraste sombra/luz sobe 2,6% e
  1,4%. É sutil sob a névoa do FogreMaster.
- Candidato: exe `964F7D12` com `KokiriLuaPadrao.zip`.
- **Não usar o exe da lua com pack sem a lua: à noite some a sombra.**
- A identidade bit a bit de dia só tem a prova DXBC do Codex.

### M12: água com malha deslocada (`m12-agua-20261112/RESULTADO.md`)

- Host do Codex aplicado sobre TAA e lua (backup em `antes/`). Ele classifica triângulos XLU de sala coplanares a uma
  caixa d'água e os tessela numa grade de 8 u perto da câmera. O pack recebe o mesmo campo de onda.
- **Ajuste meu:** sem pack ou com a CVar desligada, nenhum comando novo entra na display list (o original emitia END
  sempre).
- **Ajuste meu:** diagnóstico `WaterDisplaceStats 2` (cores e `recusados_perto`).
- Exes: `6D471F74` (água) e `971B3BD8` (com o diagnóstico), salvos em `exe-backups/`.
- **Lake Hylia não serve:** a água do lago é desenhada pelo ator `Bg_Spot06_Objects` (params 2), fora do escopo de sala,
  e as fontes saem 0. Incluir atores no escopo é decisão de projeto. A prova foi em **Zora's River** (cena 84).
- **Prova A/B rasante:** em A a linha água/parede é reta; em B ela ondula. O deslocamento é real
  (`caps/rasante-AB.png`).
  - O diagnóstico de máscara mostra a grade de 32 u ondulada sobre a superfície e nenhuma junção de caixas
    (`caps/mascara-diag.png`).
  - Nenhum triângulo foi recusado perto do plano (`recusados_perto=0`).
- **Custo** (`custo-rio*.txt`). O pack do Codex custava +10,5 ms no `world`. Minhas podas no pack (v2 a v5):
  - laje ±2,82;
  - caixa;
  - janela de 256 u;
  - recorte XZ antes do Newton no `FindWaterPath`: era o grosso, porque cada caixa de plano acima do olho (o rio desce
    em degraus) pagava o Newton por pixel.

  Na **v5** o `world` custa +0,43 ms (3,50 contra 3,07) e o total +0,40 ms. CPU entre +0,2 e +2,7 ms por quadro:
  ruidoso, gate de 1 ms inconclusivo.
- **v5: primeiro hit.** Marcha de 8 passos na laje, regula falsi e 2 passos exatos. O diagnóstico de raiz
  (`caps/raiz-diag.png`) não achou troca de raiz no interior, e as bordas onde o Newton antigo falhava agora acertam.
- **Também meu:** com o piloto ligado, a normal base virava a da onda em todo lugar, e a água fora da janela ficava
  lisa. Agora mistura pela máscara.
- Pack candidato `KokiriAguaTeste5.zip` (`9F54E124`); o diff contra o vivo está em `PATCH-pack-v5.diff`.
- Host integrado em `PATCH-host-integrado.diff`.
- **Corrupção de heap uma vez:** saída 0xC0000374, ~150 ms depois de um `set` pelo Sail, com fontes=0. O
  `ConsoleWindow::Dispatch` roda na thread de rede: histórico, log do console e gravação da config sem trava. É uma
  corrida que já existia e não se repetiu. Para testes, prefira deixar as CVars na config antes do boot.
- Abertos:
  - a linha que o usuário marcou na água na captura B4 está resolvida na seção 12/11 13:55 (reflexo de tela,
    anterior à M12);
  - margem real, oclusão, reflexo, submersão, horizonte, MSAA 1×, liga/desliga 10× e custo em movimento.

## 12/11/2026 13:55 — M10 em interiores; listras do reflexo da água (vivo restaurado: exe `4AD5A0CA`, pack `872E3A91`, sem commit)

Trabalho meu (Claude), só no pack. O Codex estava sem cota até 17/11. Nada foi aplicado no pack vivo: os candidatos ficam
para o mantenedor decidir.

### M10: oclusão em interiores (`logs/gfx-unify-001/m10-interiores-20261112/RESULTADO.md`)

- **Interiores** (casa do Link, cena 0x34): nenhuma nuvem nem sombra de nuvem. A área é o número da cena.
- **Túnel da saída de Kokiri** (-783, 120, 1300): o vivo vaza sombra de nuvem para dentro. São duas causas:
  1. a sombra do sol satura em `0.88 * SunDaylight()`, então o gate `1 - saturate(shadow)` deixava 12% de
     escurecimento em sombra total;
  2. `SurfaceNormal` (`lib/world.hlsli`) caía na reserva (0, 1, 0) com a superfície a menos de ~30 u da câmera.
     O teste era absoluto (`|ddx × ddy|² < 1e-6`) e o produto vetorial cai com d⁴, então o teto perto da câmera
     virava chão ao sol.
- **Candidato 2** (`KokiriNuvensM10Candidato.zip` `8AFB0C34`; A/B `KokiriNuvensM10AB.zip` `3C37514A`):
  - teste relativo no `SurfaceNormal` (seno² entre as derivadas < 1e-6);
  - gate = visibilidade normalizada × `smoothstep(-0.7, -0.45, N·L)`.
  - O candidato 1 (`smoothstep(0, 0.2, N·L)`) apagava a sombra de nuvem na grama de dupla face no campo e foi
    descartado.
- **Prova em jogo do candidato 2:**
  - campo: chão 137 contra 136 do vivo, grama clara 0,5%;
  - túnel (fator, 198 = sem escurecimento): chão 192 → 198. A parede ao sol e o Link, onde ele recebe sol na boca do
    túnel, seguem escurecendo, o que é legítimo;
  - teto perto da câmera: 144 → 198 com a mesma correção de normal. Ele fica fora do gate pela construção
    (N·L ≈ -0,9).
- Falta decidir a adoção. O custo é ALU trivial e não foi medido.

### Listras na água do Zora's River: a linha da captura B4 (`logs/gfx-unify-001/m12-listras-20261112/RESULTADO.md`)

- **É erro do reflexo de tela** (`WaterReflection`, `lib/water.hlsli`), anterior à M12 (aparece também na captura A).
  Não é costura de malha.
- **Causa:** a marcha de 14 passos só aceitava acerto dentro de uma janela de espessura. Com o raio rasante, o passo
  pula a janela, e vizinhos alternavam entre parede e céu em feixes de faixas curvas.
- Diagnóstico por modos (`KokiriListrasDiag.zip`): sem SSR as listras somem; sem refração ficam. Duas curvas suaves que
  restam no fundo vêm da textura original da água.
- **Correção** (`KokiriSsrCorrigido.zip` `F79F7F7F`):
  - aceita o cruzamento (anterior na frente, atual atrás);
  - refina com 5 bissecções;
  - rejeita a silhueta quando o vão refinado não fecha na espessura.
- **A/B na mesma sessão** (`caps/ssr-AB-zoom.png`): a marcha antiga tem listras; a corrigida dá reflexo contínuo da
  parede, sem buraco.
- **Custo** (vista rasante, água em meia tela, 1920×1009, MSAA 4×), passe `unbound`:
  - sem SSR 2,37 ms, antigo 2,69 ms, corrigido 2,81–2,82 ms;
  - +0,13 ms nesta sessão e +0,24 ms na anterior;
  - 3 ou 5 bissecções custam o mesmo.
- A mesma troca de laço vale para a base da M12 (água v5 em `m12-agua-20261112/pack-raiz`, mesmo `WaterReflection`).
  Ainda não foi aplicada lá.

### 14:55: os dois candidatos adotados no pack vivo (pack `784CD2AC`, exe `4AD5A0CA`, sem commit)

- O usuário autorizou. Apliquei as duas correções em `logs/gfx-unify-001/unified/pack`.
  - A fonte reproduzia o `872E3A91` byte a byte antes.
  - Backups: `unified/pack-before-m10-ssr-20261112/` e `m10-interiores-20261112/antes/KokiriUnboundFull-872E3A91.zip`.
  - Diff em `m12-listras-20261112/PATCH-vivo-m10-ssr.diff`. Ele muda só `lib/world.hlsli`, `unbound.hlsl` e `lib/water.hlsli`, e
    mantém o CRLF original.
- `build_pack.py` gerou o `784CD2AC` (37 arquivos), com 24 PASS no `validate_pack.py`. Ele está instalado em `C:\GfxUnify\playable`.
- **Prova em jogo** (sessão `logs/playtest/20261112-145332-6c43d7`, FogreMaster ligado, capturas em
  `m12-listras-20261112/caps-vivo-784CD2AC/`):
  - log: "Shader pack DX11 aplicado: KokiriUnboundFull.zip (8 passes)";
  - Zora's River rasante, duas capturas com 6 s de intervalo: sem listras, reflexo da parede contínuo;
  - túnel de Kokiri: render normal.
- A base da M12 (água v5) ainda tem o laço antigo do reflexo. Quem regerar a M12 sobre o vivo novo herda a correção.
- Config original restaurada.

### Armadilhas novas

- No Zora's River, o seletor de modo por `PrevTime` entra com +2, como no Hyrule Field (32768 é o modo 2).
- O fator da nuvem só é comparável no mesmo instante: a nuvem sai do túnel em segundos e o fator vira 198 uniforme.
  Compare vivo e candidato capturados com 1 a 2 s de intervalo.
- `gDeveloperTools.PackGpuTimings` volta a 0 com a config original. Ligue pelo console antes de medir.

## 13/11/2026 04:45 — playtest do mantenedor de 12/11: sombra e correnteza no Zora's River, LOD do Link, grama 0.9.12, luz da Navi e névoa 0.28.0 em camada rasa (exe `D5583C93`, pack `799EA7FF`, sem commit)

Trabalho meu (Claude), de 12/11 15:30 a 13/11 04:45. O Codex estava sem cota até 17/11 08:22. São dele e entram
aqui o patch da sombra da lua (`logs/gfx-unify-001/lua-sombra-20261112/`), a base da grama (GRASS-004-008) e o
solver de águas rasas com a corrente (M05).

O mantenedor jogou o pack `784CD2AC` em 12/11 (vídeos de 15:15 e 15:21) e apontou sete problemas. O resumo para
ele está em `logs/gfx-unify-001/playtest-usuario-20261112/RESULTADO.md`.

| Item do playtest | Onde foi corrigido | Estado |
| --- | --- | --- |
| Link sem sombra no Zora's River | host (`WorldPass.cpp`) e pack (lua do Codex, caminho só de sombra) | provado em jogo, de dia e à noite |
| Rios parados | host (`WaterRipple.cpp`), pack (`lib/water.hlsli`) e config | provado em jogo perto do Link |
| Grama mudando ao andar | grama 0.9.11 (LOD sem degrau) | só teste unitário; falta conferir em movimento |
| Grama em muro e em estrada | grama 0.9.11 (muro) e 0.9.12 (estrada) | provado em jogo |
| Luz da Navi sempre branca | mod novo Fairy-Light-Color 0.1.0 | provado em jogo |
| Névoa alta, sem fluxo e sem vórtice no golpe | FogreMaster 0.28.0 | provado em jogo com medição; a malha da vila limita o desenho do vórtice |
| Link "muda de resolução" | config (`gEnhancements.DisableLOD`) | provado em jogo |

### Sombra no Zora's River e sombra da lua

- **Causa:** `UsesSolarGeometry` (`WorldPass.cpp`) listava quatro cenas e o Zora's River ficava fora. O vídeo 1 é
  à noite, e o pack vivo ainda não tinha a sombra da lua.
- **Host:** o critério virou genérico (`skyboxId == SKYBOX_NORMAL_SKY && !skyboxDisabled`) nas quatro chamadas:
  o snapshot, as duas de `ShaderPacks_CaptureWorldGeometry` e `ShaderPacks_ReplacesVanillaShadows`. O
  `UseMoonShadow` do Codex já estava na árvore.
- **Pack:**
  - patch da lua do Codex adotado: `lib/moonshadow.hlsli` e `lib/moonshadow_config.hlsli`, com
    `KOKIRI_MOON_SHADOW_MAX` em 0.5 (o patch trazia 0.28, pouco visível no rio);
  - ajuste meu: caminho só de sombra para cenas fora da `UnboundArea` (`mapShadow` em `unbound.hlsl`,
    `ApplyMapShadowOnly` em `lib/moonshadow.hlsli`). Com o critério genérico, toda cena de céu aberto ganha mapa
    solar e o host suprime a sombra do jogo nela. Sem esse caminho, essas cenas ficariam sem sombra nenhuma.
- **Prova:** sessão `logs/playtest/20261112-161119-c4f369`, capturas `zora-dia-sombra` e `zora-noite-sombra`.
- **Falta:** conferir o caminho só de sombra numa cena fora da `UnboundArea` (Kakariko, por exemplo) e medir o
  custo de GPU das cascatas em 4096.

### Mapa de sombra em 4096 desligava o pack

- **Achado no log do mantenedor:** ele trocou `gSettings.ShadowMapResolution` durante o playtest (15:17:26 de
  1024 para 4096, 15:18:18 para 512, 15:19:20 para 4096). Às 15:19:20, em 1793×1009, o host registrou "Shader
  pack DX11 sem alvos intermediários" e desligou o pack. Parte do vídeo 2 rodou sem o pack.
- **Causa:** `PrepareTargets` somava as cascatas (3 × 4096² × 4 bytes = 201 MB) no orçamento de 256 MB dos alvos.
- **Correção:** as cascatas têm alocação e recusa próprias (`ResizeSolar` mantém o tamanho anterior quando falta
  memória) e saíram da soma. O mapa simples (`SunShadowMap`) continua contando.
- **Prova:** com 4096 na config, o log mostra "Shader pack DX11 aplicado ... 8 passes, mapa 12288x4096" (exe
  `D116FA0A` em diante).

### Correnteza

- **Causa:** `gDeveloperTools.WaterSolver` valia 0 por padrão, e estava gravado como 0 na config do mantenedor.
  Além disso, a sondagem do leito em `NearbyWater` só rodava com `sceneNum == SCENE_ZORAS_RIVER`.
- **Host** (`WaterRipple.cpp`): a sondagem vale em qualquer cena (sem leito de correnteza as sondas não acertam
  e a base fica zero) e o padrão da CVar passou a 1.
- **Pack** (`lib/water.hlsli`, `InteractiveFlow`): fora da janela de 2.048 u, no mesmo plano, o uv fica preso na
  borda e a corrente decai com `1 - smoothstep(0, 0.5, distância em uv)`. Antes ela zerava.
- **Config do mantenedor:** `WaterSolver` 1.
- **Prova:** mesma sessão, `rio-a` e `rio-b` (o padrão da água anda entre as duas capturas perto do Link).
- O limite do M05 continua: a corrente vem do leito com correnteza. Água de ator, como a do Lake Hylia, não tem.

### "Link muda de resolução"

- É o LOD original do jogo: `z_player.c` (perto da linha 12582) troca para o modelo de poucos polígonos com
  `projectedPos.z >= 160`, fora de cutscene. Não vem do pack nem do host gráfico.
- **Correção:** `gEnhancements.DisableLOD` 1 na config do mantenedor (opção do próprio SoH).
- **Prova:** `lod-150`, `lod-175`, `lod-175-semlod` e `lod-comparacao.png` na mesma sessão.

### Luz da Navi: mod Fairy-Light-Color 0.1.0

- **Causa:** a luz da fada (`EnElf`) é sempre branca (255, 255, 255, raio 100). A cor só existe no sprite.
- **Tentativa descartada:** `EmitterTint` no pack, lendo a cor do sprite na tela. O miolo do sprite é branco e a
  leitura não era confiável. Saiu do pack: `lib/lighting.hlsli` voltou ao hash do backup (`9EA098BC2FA1`).
- **Correção:** mod nativo novo em `logs/gfx-unify-001/unified/mods/fairy-light-color/` (DLL, ABI 1.2, id
  `linkspan.fairy_light_color`), no hook `oot.light.fairy`, que o host já tinha.
  - cor = aura × 0,7 + branco × 0,3, normalizada com o maior canal em 255; ignora aura com pico abaixo de 8;
  - vale para a luz com e sem `glow` de todas as fadas;
  - a tecla J liga e desliga; o status sai a cada 300 quadros (`fairy-light: ...`).
- **Pacote:** `package/Fairy-Light-Color-0.1.0-layout-875d1455.shipmod`, SHA-256 `94B2F4B5869E1352…`.
- **Prova:** sessão `logs/playtest/20261112-190124-c28c1d`, captura `navi-amarela`. O status marcou azul
  (77, 77, 255) com ela parada e amarelo (255, 218, 90) perto de inimigo.
- O mod não tem worktree nem claim próprios. Ele vive só nessa pasta de logs.

### Grama 0.9.11 e 0.9.12

O detalhe está no handoff da [GRASS-004-008](../../../LINK-GRASS-003/coordination/handoffs/GRASS-004-008.md),
seção de 13/11.

- **0.9.11:** LOD pelo ponto mais próximo do chunk, sem histerese, com esmaecimento por lâmina que zera no ponto
  da troca. Plantas extras crescem pela distância ao jogador. Filtro pelo material do piso, lido da colisão
  estática: muro de pedra e madeira são recusados. 663.027 testes. A transição em movimento não foi conferida a
  olho.
- **0.9.12:** máscara de estrada do Hyrule Field, tirada de 26 capturas de cima (`logs/gfx-unify-001/grass-paths/`).
  Estrada e grama têm o mesmo tipo de superfície, e a colisão não separa as duas. 663.031 testes. Em jogo: o
  Link na estrada marca `road2`, a estrada fica sem grama e a borda afila.

### FogreMaster: 0.27.0 rejeitada, 0.28.0 em camada rasa

**0.27.0** (SHA-256 `34D90FA3B3ED8F94…`, guardada em `C:\GfxUnify\backup-mods-fogre-0270`):

- camada de 32 u (era 54) e extinção 0,042;
- redemoinho escrito à mão no golpe (`bladeVortex`: vórtice de Rankine, saída radial e sustentação);
- mapa de fluxo no shader do volume, no host. Em `fog_volume_shader.h`, `FogFlowPhases` e `FlowDetail` fazem o
  detalhe viajar com a velocidade local mais o vento, em duas fases com crossfade. Em `gfx_direct3d11.cpp`, o
  relógio em ciclos de 36 ticks vai em `visual[2]` e `visual[3]`. Daí os exes `4419533A` e `D5583C93`.
- O mantenedor rejeitou: "esse vortice não é isso, é a força do slash da espada que tem a fisica do vendo e abre
  a nevoa e cria um vortice por simulaçao do vento com a nevoa, e a nevoa esta muito alta precisa ser mais
  rasteira".

**0.28.0** (SHA-256 `83C7268B2A656B99…`, instalada). O host não mudou: o mapa de fluxo da 0.27.0 ficou.

- **Fonte:** `logs/gfx-unify-001/fog-fluid/oot-native/fogremaster/`. É uma cópia de trabalho: a worktree
  `FOGREMASTER-001/oot-native/fogremaster` do Codex não foi tocada. Build em `logs/gfx-unify-001/fog-wind-build`
  (`FOGREMASTER_FLUID` OFF). As fontes de antes da 0.27.0 estão em `fog-flow-20261112/before/`.
- **Modelo** (`Transport::Shallow`, em `fog_field.cpp`): a névoa é uma camada rasa e pesada.
  - transporte compressível antigo mais pressão hidrostática `g'∇h` (onda a 90 u/s), em esquema avanço-recuo
    com pressão compacta nas faces;
  - amortecimento só da divergência (0,15 por tick), viscosidade compacta (0,03) contra o xadrez de célula e
    confinamento de vorticidade (3,0);
  - amortecimento de 0,45/s e recuperação de 0,30/s.
- **Golpe:** a lâmina arrasta o ar no sentido do próprio movimento (ganho 1,8, parcela radial 1,2, alcance
  mínimo de 2,2 células, teto de 60 u/s por tick). O vão abre pela divergência, o par de vórtices sai da
  simulação e o vão fecha por corrente de gravidade mais recuperação. Não sobrou giro escrito à mão no golpe.
- **Giratório:** com a camada rasa, o provider não chama mais `Field::spin`. A lâmina arrasta o ar tick a tick
  por `blade()`. O transporte antigo mantém o `spin()`.
- **Provider** (`provider.cpp`):
  - a camada rasa entra quando o campo da CPU está ativo (`cpuFieldActive`, `applyTransport`). O log mostra
    "Fast3D fog using CPU field snapshots 25x25" e o status mostra `compute_pref=0 ... solver=2`. O campo antigo
    na GPU virou opção de comparação (controle `gpu_field` no `main.lua`);
  - camada desenhada com 14 u de altura, queda 8 e extinção 0,10 (`RenderLayerHeight`, `RenderFalloff`,
    `RenderExtinction` em `fog_field.h`);
  - `RenderDecks = false`: o andar de cima (ponte de corda, plataformas) não é mais desenhado. Com células de
    80 u ele virava uma folha de névoa flutuando entre as casas. A amostragem empilhada continua, porque é ela
    que acha o chão debaixo da ponte.
- **Testes:** `fog_field_tests.exe` com 48 PASS e saída 0; `ctest -C Release` 2/2.
  - malha de 32 u: vão 0,181; circulação 46,6 em 0,4 s e 14,1 em 2,2 s; razão divergência/rotação de 0,98
    para 0,69;
  - malha de 80 u: vão 0,224; circulação 22,4 e 10,3; razão de 1,59 para 0,68;
  - o buraco fecha pela pressão: centro em 0,600 aos 3 s, contra 0,050 sem pressão, com a massa conservada;
  - golpe vertical não gira; 600 passos com golpes seguidos ficam finitos e limitados.
- **Custo na CPU** (banco do teste, 25×25, mediana de 5×1000 passos, três rodadas): o passo raso leva de 36,5 a
  37,7 µs. O transporte antigo leva de 30,1 a 31,8 µs (o raso custa de 16% a 24% a mais) e o semi-lagrangiano
  de prova, de 858 a 870 µs. A coluna `shallow_us` do banco é nova (cópia de antes do teste em
  `fog-flow-20261112/before-bench/`).

**Medição em jogo.** O provider mede cada golpe por 5 s e publica no status (`trace=`, `swirl=`, `gap=`); o
`main.lua` grava a linha quando `trace` sobe, até 8 por sessão. O giro é a velocidade tangencial média no anel
de 0,9 a 4,1 células em volta do golpe, em u/s. O vão é a menor densidade a até 1,6 célula (repouso 0,600).

| Kokiri, células de 80 u | Giro antes | Pico | 2 s depois | Vão antes | Mínimo | 5 s depois |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Golpe simples 1 | 0,0 | −15,3 | −10,5 | 0,527 | 0,250 | 0,546 |
| Golpe simples 2 | −0,2 | −15,3 | −10,5 | 0,530 | 0,252 | 0,546 |
| Golpe simples 3 | 0,0 | −15,6 | −11,5 | 0,527 | 0,249 | 0,544 |
| Giratório 1 | −0,1 | +27,4 | +18,6 | 0,596 | 0,090 | 0,487 |
| Giratório 2 | −7,4 | +24,7 | +17,4 | 0,452 | 0,079 | 0,483 |

- O sinal segue o golpe: o corte simples gira para um lado e o giratório para o outro.
- O vórtice se dissipa e não acumula: 8,7 s depois do golpe 1 o resto era −0,2.
- O "antes" do giratório 2 (−7,4 e 0,452) é o resto do golpe que inicia a carga.
- O vão antes do golpe simples é 0,527 e não 0,600 porque o corpo do Link já afasta a névoa em volta dele.
- Sessão anterior, sem a leitura de antes: em Kokiri, golpe −19,0 no pico e −11,5 aos 2 s; giratórios +23,2 e
  +22,1 no pico, +15,5 e +14,3 aos 2 s, com vão mínimo de 0,104. Em Lost Woods (32 u), golpes com pico de −29,8
  e −24,9 e resto de −7,7 e −7,1, porque o par de vórtices anda para longe do ponto do golpe. Lá o corpo do Link
  já abre a névoa até 0,05, então o vão não mede o golpe.
- As linhas estão copiadas em `fog-flow-20261112/medicao-0280.txt` (script `extrai_medicao.py`), porque o log do
  jogo gira a cada 10 MB.

**Evidência visual** (`logs/gfx-unify-001/fog-flow-20261112/`; os tempos saem do carimbo das capturas, script
`make_evidence.py`):

- `giro-0280-cima.gif` e `giro-0280-cima-quadros.png`: Kokiri de cima, giratório de −2,5 s a +6,2 s. A clareira
  abre em cerca de 1 s, segue larga em +2,4 s e fecha entre +4 e +5 s.
- `golpe-0280-cima-t0.gif` e `-quadros.png`: golpe simples de +0,3 s a +4,7 s. O efeito é sutil.
- `golpe-0280-lostwoods.gif` e `-quadros.png`: Lost Woods com a câmera normal, antes e de 2,5 a 6,7 s depois.
- Altura: a névoa fica do tornozelo à canela em Kokiri e em Lost Woods (`rasteira-0280-parado` na sessão
  `logs/playtest/20261112-195533-093c5b`, `lostwoods-0280-parado` na `…-233851-c4cd9b`).
- Sessões das medições: `logs/playtest/20261112-233851-c4cd9b` e `logs/playtest/20261112-234758-8a1294`.

**Limite da malha na vila.** O menor vórtice que a malha carrega tem cerca de 3 células. Na vila são 240 u
(células de 80 u, 25×25 cobrindo 2.000 u). Nas outras cenas são 96 u (células de 32 u seguindo o jogador). Na
vila o vórtice existe e está medido, mas é largo e lento (cerca de 0,1 rad/s). Na tela ele aparece como a névoa
abrindo e fechando, não como uma espiral. O lado máximo da grade no host é 32. Malha mais fina na vila pede uma
de duas coisas, e a escolha é do mantenedor:

1. cobertura menor, com a grade seguindo o Link (muda só o mod);
2. grade maior no contrato do host, por RFC.

**Custo de GPU** (sessão `…-234758-8a1294`, câmera baixa com névoa na tela toda, 1920×1009): a névoa marcou p50
de 4,8 a 5,1 ms, com 1,1 a 1,2 ms de raymarch e 3,6 a 3,8 ms de upscale. O envio do campo levou 0,037 ms e as
partículas, 0,10 ms. O upscale domina e é do host. Não há A/B justo contra a 0.26.0: os enquadramentos são
diferentes e `FogReportLimit` só registra os primeiros 4 relatórios por sessão.

**Pacote:** `logs/gfx-unify-001/fog-0280-pkg/FogreMaster-0.28.0-layout-875d1455.shipmod`. Para instalar, com o
jogo fechado: `python C:\GfxUnify\pack_fog_0280.py install` (guarda a 0.27.0, instala e apaga `.shiplua-cache`);
`restore` desfaz.

### Estado do jogável (`C:\GfxUnify\playable`)

| Artefato | SHA-256 | Observação |
| --- | --- | --- |
| `soh.exe` | `D5583C93CB8CA51B…` | cadeia `4AD5A0CA` → `36ECD222` → `D116FA0A` → `4419533A` → `D5583C93`; os anteriores estão em `logs/gfx-unify-001/exe-backups/` |
| `shaderpacks/KokiriUnboundFull.zip` | `799EA7FF85672BC9…` | igual a `playtest-usuario-20261112/KokiriPlaytest2.zip`; 39 arquivos, 24 PASS no `validate_pack.py` |
| FogreMaster 0.28.0 | `83C7268B2A656B99…` | 0.27.0 e 0.26.0 em `C:\GfxUnify\backup-mods-fogre-*` |
| Fairy-Light-Color 0.1.0 | `94B2F4B5869E1352…` | novo |
| Hyrule-Field-Dynamic-Vegetation 0.9.12 | `FDDD86E249B0943E…` | 0.9.11 (`8916921A58B35F5A…`) em `C:\GfxUnify\captura-sem-grama`; 0.9.10 em `backup-mods-grass-0910` |
| Policroma 0.5.0 | `E39DF4259065203E…` | sem mudança |

- **Pack:** cadeia `784CD2AC` → `A861273C` (`KokiriPlaytest1.zip`: lua, caminho só de sombra, corrente fora da
  janela e `EmitterTint`) → `799EA7FF` (sem `EmitterTint`). Fonte em `logs/gfx-unify-001/unified/pack`; a de
  antes está em `playtest-usuario-20261112/antes/pack/`, com o zip `KokiriUnboundFull-784CD2AC.zip` ao lado.
- **Host alterado nesta rodada, sem commit:**
  - `WorldPass.cpp` e `WaterRipple.cpp` (cópias de antes em `playtest-usuario-20261112/antes/host/`), com
    `C:\GfxUnify\rebuild7.ps1 -Lus @() -Soh @("WorldPass","WaterRipple")`;
  - `libultraship/src/fast/backends/fog_volume_shader.h` e `gfx_direct3d11.cpp` (cópias de antes em
    `fog-flow-20261112/before/`), com `C:\GfxUnify\rebuild7.ps1 -Lus @('gfx_direct3d11') -Soh @()`.
- **Config do mantenedor** (`shipofharkinian.json`):
  - restaurado: `gOpenWindows.Menu` 1, `gDeveloperTools.PackGpuTimings` 0 e `gCheats.FreezeTime` 0;
  - mudado de propósito e mantido: `gDeveloperTools.WaterSolver` 1 e `gEnhancements.DisableLOD` 1;
  - desligadas `gDeveloperTools.HatPhysicsLog` e `PersistentDebrisLog`. Eu as tinha ligado pelo console em 11/11
    (sessão `20261111-113112-36b175`), elas vazaram para a config e gravavam no log a cada tick;
  - do mantenedor, sem mexer: `gDeveloperTools.DebugEnabled` 1 e `gSettings.ShadowMapResolution` 4096;
  - backups em `C:\GfxUnify\backup-config-20261112\` e em `playtest-usuario-20261112/antes/shipofharkinian.json`.

### Armadilhas novas

- **Captura desde o instante do golpe.** As entradas enfileiradas continuam rodando com a câmera livre. Use
  `input(wait=false, passos)`, depois `camera_set free`, depois `input(wait=true, [{frames:1}])`, que só volta
  quando a fila acaba, e então uma rajada de `screenshot` na mesma mensagem. `wait_for "frame >= N"` serve de
  espera. O jogo roda a 20 quadros por segundo.
- **O B funciona com a câmera livre** (apertar e soltar, inclusive a carga do giratório). A nota anterior de que
  a câmera livre bloqueia o B não se confirmou. O primeiro B só saca a espada.
- **Legenda de captura:** tire o tempo do carimbo em nanossegundos no nome do arquivo e do `commands.jsonl` da
  sessão. A primeira versão do GIF tinha legendas estimadas e errava por segundos.
- **Fadas de Kokiri:** os riscos brancos orbitando o Link na vila são as fadas ambientes do jogo. Não servem de
  evidência de vórtice.
- **CVar de diagnóstico pelo console vaza para a config.** `HatPhysicsLog` e `PersistentDebrisLog` ficaram
  ligadas desde 11/11 e encheram dez arquivos de log de 10 MB. Desligue ao terminar.
- **Jogo encerrado fora do `game_close`** (pausa por limite de uso, por exemplo): o MCP não restaura nada.
  Confira `gRemote.Sail.*` e restaure a config à mão. O `session.json` da sessão tem um campo `token`: não
  imprima o arquivo.
- **Menu no boot:** `gOpenWindows.Menu` 1 abre o menu do SoH por cima da tela e o console não fecha. Ponha 0 na
  config antes do boot. O SoH apaga a chave quando ela vale 0.
- **Abertura do save:** o arquivo 0 abre na Scene Selection. `DUP` precisa de 3 quadros apertado e 7 de folga
  por passo; `R` alterna dia e noite; `A` entra. Espere 90 quadros entre `shiplua_goto_file_select` e
  `shiplua_open_file 0`: sem isso a thread do Sail pode derrubar o jogo em `Rando::Context::IsSeedGenerated`.
- **Janela minúscula:** o jogo pode abrir com 136×39. Maximize com `ShowWindow(handle, 3)` (1920×1009).
- **Queda no boot** logo depois de "Policroma: 16 candidatos em shaderpacks/." (saída `0xCFFFFFFF`): é
  intermitente, basta abrir de novo.
- **Teleporte:** exige y a até 200 u do chão.
- **Estrada e grama do Hyrule Field** têm o mesmo tipo de superfície (5, material 8). A colisão não separa as
  duas.
- **Capturas de cima do campo:** a 3.000 u de altura (acima disso a névoa lava a imagem), de dia, com
  `gCheats.FreezeTime` 1 na config antes do boot, e por `PrintWindow`.
- **Atalho da grama pelo console:** `shiplua_fire_hotkey` recusa (thread errada). Para capturar sem grama, tire
  o `.shipmod` da pasta antes do boot.
- **Literal de shader no MSVC:** cada pedaço precisa ficar abaixo de ~16 KB. O shader do volume está em pedaços
  de 11.519, 9.978 e 9.530 bytes.
- **Testes do campo:** três `fog::Field` na pilha estouram (`0xC00000FD`). Use `std::make_unique`.
- **Vão em malha de 32 u:** o corpo do Link já abre a névoa até 0,05. Meça o golpe pelo giro.

## 13/11/2026 14:40 — FogreMaster 0.28.1 e 0.29.0: névoa densa em bancos (pacote `B8C861FA`, sem commit)

O mantenedor rejeitou a 0.28.0 em Kokiri ("não é assim que névoa funciona né": folhas brancas chapadas por terraço
e listras) e depois mandou referências de um vídeo: névoa de chão densa e branca, em tufos, com vãos limpos, e o
golpe abrindo um buraco de borda enrolada. Estado: em andamento. O visual parado está próximo da referência; o
buraco limpo do golpe ainda não.

**0.28.1 (não entregue, substituída):**
- Causa das folhas: grade da vila com 80 u (1920 u de lado) cai no caminho largo do shader do host (> 1024 u), que
  parte a camada por célula quando ela é fina.
- Grade da vila com 40 u (960 u, caminho compacto, o mesmo de Lost Woods), seguindo o Link com o centro 5 células à
  frente da câmera (`domainTarget`), passo de 2 células.
- Beirada de barranco sem névoa (`CliffSlope` 0,7; contador `rims`), para a névoa não subir a parede.

**0.29.0 (instalada):**
- Camada 40 u, queda 6 u, extinção 0,22 (antes 14 / 8 / 0,10). Queda curta com topo longe dá borda macia vista de
  lado; com 24 / 12 a mesma névoa virava uma placa com linha reta no horizonte.
- Bancos: repouso por célula (`Field::banks`, ruído de valor em 2 oitavas, 160 u, de 0,08 a 1,5 × `RestDensity`),
  que deriva com 35% do vento. A pressão da camada rasa age sobre o desvio do repouso, então os bancos ficam em
  equilíbrio e o golpe continua movendo névoa real.
- Cor: `fogcolor::Whiten` puxa 70% para o tom neutro (a cor da cena deixava a névoa ocre).
- Sem névoa sobre a água da vila (enchia o canal do riacho e virava placa de borda reta).
- CVars de ajuste ao vivo: `gDeveloperTools.Fogre{LayerHeight,Falloff,Extinction,White,BankLow,BankHigh,BankSize}`.

**Validação:** `fog_field_tests.exe` 60 PASS, 0 FAIL (6 testes novos de bancos). Em jogo, Kokiri, câmera normal e
de cima a ~50°: `logs/gfx-unify-001/fog-0290-evidencia/`. Não conferido: Lost Woods, Graveyard e Shadow Temple
(as constantes de desenho são globais), andar com a grade em movimento, custo de GPU.

**Pendências:**
- O golpe mexe a névoa, mas não abre o buraco limpo com borda enrolada das referências.
- O mantenedor mexeu nos controles durante a sessão 100509: densidade 160%, força dos ataques 170%, elevação 180%
  (antes 100%). As capturas da 0.29.0 final usam esses valores. Decidir se viram o padrão.
- A deriva dos bancos não foi conferida a olho na velocidade final.

**Jogável:** exe `D5583C93`, pack `799EA7FF`, FogreMaster 0.29.0; 0.28.1 em `C:\GfxUnify\backup-mods-fogre-0281`,
0.28.0 em `backup-mods-fogre-0280`. Fontes anteriores em `logs/gfx-unify-001/fog-flow-20261112/before-0281` e
`before-0290`. Empacotar: `python C:\GfxUnify\pack_fog_0290.py install` (jogo fechado).

**Armadilhas:** `shiplua_open_file` logo depois do `goto_file_select` derruba o jogo; esperar 140 quadros. O
mantenedor pode assumir a janela do jogo no meio do playtest: conferir `density_pct` no status antes de comparar
capturas.

## 13/11/2026 15:20 — FogreMaster 0.29.1: regressões apontadas pelo mantenedor (pacote `FE802E3D`, sem commit)

O mantenedor testou a 0.29.0 e apontou três defeitos, dois deles regressões da 0.28.1 que eu não vi porque só
validei com o Link parado e a câmera fixa:

- **Névoa andava ao girar a câmera:** o centro da grade ia 5 células à frente da câmera (`domainTarget`). Agora o
  centro é sempre o Link; nada na grade depende da câmera.
- **Névoa surgia de repente à frente ao andar:** a grade saltava 2 células e a borda era a da grade. Agora anda de
  célula em célula e a densidade entregue ao host esmaece num raio contínuo em volta do Link (250 a 420 u); as
  células novas já entram com a densidade de repouso.
- **Névoa pendurada/caindo em lâmina no barranco:** a regra da beirada só olhava 4 vizinhas; com barranco na
  diagonal a névoa do terraço ficava no ar. Agora olha as 8.

Validação: 60 PASS. Em jogo (sessão `logs/playtest/20261113-151203-ff3f4b`): câmera a 90° e de volta com o Link
parado, mesmo padrão de névoa (`cam-A1`/`cam-A2`); corrida em curva com capturas a cada 0,5 s (`anda-1..6`) sem
salto visível. **Não provado:** suavidade em vídeo contínuo, o barranco da captura do mantenedor (não fui até lá) e
os riscos curvos finos no canto inferior esquerdo da captura dele (causa não identificada; suspeita: partículas).
Limite que ficou: a névoa só existe até ~420 u do Link (grade de 25 x 40 u; acima de 1024 u o shader do host muda
de caminho). Cobrir a vila inteira pede mudança no host.

Regra para as próximas rodadas de névoa: toda prova inclui girar a câmera parado, andar em linha reta e passar
por um barranco, com a câmera normal.

## 13/11/2026 15:30 — ondulações da névoa ao girar a câmera: perfil médio no caminho compacto (exe `8D44F825`, sem commit)

O mantenedor ainda via ondulações na névoa ao mover só a câmera (free look pelo mouse) com a 0.29.1.

- **Causa:** o caminho compacto do `fog_volume_shader.h` amostrava o perfil vertical num ponto por passo (14 a
  32 u). O caminho largo já tirava a média do perfil na altura que o passo atravessa (`GroundFogAverage`); a vila
  usava o largo até a 0.28.0 e passou ao compacto na 0.28.1, então a correção antiga deixou de valer. Com a camada
  densa e de queda 6 u da 0.29, a amostra por ponto vira faixas presas ao raio, que deslizam com a câmera.
- **Correção (host):** em `March`, ramo `!wide`, média de 6 amostras do `CompactFogProfile` ao longo de
  `ray.y * width`. Só `libultraship/src/fast/backends/fog_volume_shader.h`; sem mudança de contrato nem de vtable.
- **Build:** `C:\GfxUnify
ebuild7.ps1 -Lus gfx_direct3d11 -Soh @()`; exe `8D44F825…` instalado no jogável; o
  anterior (`D5583C93`) em `C:\GfxUnifyackup-exe-d5583c93` e em `logs/gfx-unify-001/exe-backups`.
- **Prova:** sessão `logs/playtest/20261113-152240-512a22`, câmera livre a -35°, -42° e -65° com o Link parado
  (`ond-p35`, `ond-p42`, `ond-p65`): sem faixas. Custo da névoa na GPU 3,6 ms p50 (march 1,0 ms), igual a antes.
- **Não provado:** eu não reproduzi as ondulações antes da correção (não abri o vídeo: sem ffmpeg), então a
  confirmação é do mantenedor. Lost Woods, Graveyard e Shadow Temple usam o mesmo caminho e não foram abertas.

### 13/11/2026 20:15 — FogreMaster 0.29.3 + exe FE996690: listras do raymarch e alcance da névoa

Estado: em validação pelo usuário. Nada commitado.

- **Listras ("ondas") ao mover a câmera — causa encontrada por diagnóstico, não por palpite.** No caminho compacto
  do `fog_volume_shader.h` cada passo lia o chão uma vez (no meio). Em chão inclinado (real ou da interpolação da
  grade), passos seguidos deixavam buracos/sobreposições em altura sobre o chão: listras no período do passo
  (14–32 u), presas à câmera. Prova: chave temporária de diagnóstico (já removida) — sem ruído e com marcha em
  resolução cheia as listras continuavam; com passo 4x menor sumiam; lendo o chão nas duas pontas do passo
  (`FogFloorAt`) sumiam igual (métrica 1,49 → 0,72; referência de passo fino 0,79).
- Hipóteses descartadas antes (simulação em `fog-0293-evidencia/march_sim*.py`): integral vertical (erro 0,3%),
  ruído por passo, sol e histórico temporal (inativos: LOD mode=1).
- **Névoa só num disco de ~700 u em volta do Link.** Grade de desenho passou de 58 u para 80 u (32×32 = 2480 u),
  esmaecimento 1040→1220 u. O limite do caminho largo do shader subiu de 2048 para 2560 (com 2480 a grade caía no
  caminho largo e ficava opaca).
- Custo GPU: marcha 1,1 ms + upscale 3,1 ms (antes 5,2 ms no total).
- Prova em jogo (`logs/gfx-unify-001/fog-0293-evidencia`): três alturas de câmera sem listras no ponto do vídeo do
  usuário, vista de cima com a vila toda coberta (antes/depois), caminhada em linha reta.
- **Não provado:** varredura contínua de câmera em vídeo (só quadros parados), buraco do golpe na grade de 80 u,
  Lost Woods/Graveyard/Shadow Temple (o shader mudou para todos), borda reta onde uma rampa sai da névoa
  (`v0293-anda-0.png`), névoa fina sobre a água na vista de cima.
- Runtime: `C:\GfxUnify\playable` exe `FE996690`, FogreMaster 0.29.3 (`27C88863`), 0.29.2 em
  `C:\GfxUnify\backup-mods-fogre-0292`; fontes anteriores em `fog-flow-20261112/before-0293` e `before-diag`.

### 13/11/2026 20:30 — polimento do shader (exe 8B9C4FA2, FogreMaster 0.29.3 sem mudança)

- Encontro da névoa com a geometria suavizado (últimas 10 u antes da superfície da cena).
- Bancos mais altos que os vãos (espessura e escala de altura seguem a densidade, 0,5x a 1,4x): na câmera normal a
  névoa deixava de parecer um lençol branco com horizonte reto (`antes-lencol.png` contra `polido-normal-b.png`).
- Golpe abre a névoa na grade de 80 u (`polido-golpe.png`). Os riscos curvos perto do Link são as fadas da vila, não
  a névoa.
- Bordas retas restantes conferidas de outro ângulo: são silhuetas do terreno (morro, barranco), não corte da grade.
- Lost Woods: sem listras, bancos presentes, névoa bem branca e opaca (não ajustada). Graveyard: entrada (sala 1) sem
  névoa, como previsto; sala 0 e Shadow Temple não abertos.
- Não provado: vídeo contínuo de câmera, borda enrolada do buraco do golpe, custo de GPU depois do polimento.

## 14/11/2026 01:10 — FogreMaster 0.29.4 (bancos sem faixas retas), exe 8B9C4FA2 inalterado

- Causa achada de cima (câmera a 420–900 u): os bancos saíam como faixas retas leste-oeste/norte-sul com
  centenas de unidades. Duas causas somadas: (1) o padrão de 160 u (segunda oitava ~76 u) era amostrado num ponto
  só na grade de desenho de 80 u; (2) o ruído de valor tem cristas alinhadas à própria malha.
- Correção, só no mod: `bankScale` (Kokiri: comprimento de onda 320 u = 4 células de desenho); `restAt` gira as
  oitavas e entorta o domínio; `submitVillage` usa a média 3x3 do repouso na célula e soma o desvio simulado
  (densidade − repouso) lido no ponto, para o vão do golpe não ser borrado.
- Diagnóstico: `stats` ganhou `env=ambiente/direcional/névoa` e o `main.lua` registra as 16 primeiras trocas.
  Medido: Kokiri 80/255/200,200,150; Lost Woods 60,60,70/200,255,255/140,140,100; Graveyard dia 140/135/130.
- Tentado e desfeito: baixar a exposição pela cor de névoa da cena. A luz do jogo não distingue o túnel do Lost
  Woods da vila (exposição 1 nos dois); escurecia a noite em dobro e quebrava 2 testes de cor. A névoa segue
  clara demais no Lost Woods; a saída é o host modular pela luminância da cena (não feito).
- Validação: build Release, `ctest` 2/2; em jogo (quadros parados) topo a 900 e 1300 u sem faixas, câmera normal
  com banco denso, golpe abre a névoa em volta do Link, rampa (-31,-80,820) sem listras. Custo de GPU com o exe
  8B9C4FA2: march p50 0,4–1,8 ms, upscale 0,6–2,9 ms (varia com a vista).
- Não provado: movimento contínuo em vídeo; borda enrolada do golpe (a grade de desenho de 80 u não resolve um
  anel de ~90 u; pede grade fina aninhada no contrato → RFC); Graveyard por dentro e Shadow Temple.
- Evidência: `logs/gfx-unify-001/fog-0294-evidencia`; backup em `fog-flow-20261112/before-0294` e
  `C:\GfxUnify\backup-mods-fogre-0293`; empacotador `C:\GfxUnify\pack_fog_0294.py`. Nada commitado.

## 14/11/2026 01:40 — RFC 0034 (rascunho) e protótipo da grade fina: exe `2CDD7A2F`, FogreMaster 0.30.0 (`4D8EFE32`), sem commit

- RFC `rfcs/0034-grade-fina-da-nevoa.md` escrita como **rascunho**: grade aninhada opcional (densidade e
  velocidade; o chão segue da grade larga), flag `LINKSPAN_OOT_FOG_FLOW_DETAIL_GRID 1024u`, ponteiro
  `ShipOotFogDetailV1` no fim de `ShipOotFogFlowV2`. Falta a aprovação do mantenedor; o protótipo é só local.
- Host (só no jogável, exe anterior em `logs/gfx-unify-001/exe-backups/soh-8b9c4fa2.exe`): `oot_fog.h`,
  `fog_volume.h` (campos novos no fim do `FastFogVolume`), `OotNativeViewGame.cpp` (validação e cópia),
  `gfx_direct3d11.cpp` (estado em estático de arquivo, textura em t11, interpolação entre ticks com o domínio
  andando) e `fog_volume_shader.h`. Sem virtual nova e sem membro novo de classe; layout id inalterado.
- Mod 0.30.0: envia a própria grade da simulação (25×25 a 40 u) como grade fina; espelha o contrato enquanto o
  SDK publicado não o traz; `gDeveloperTools.FogreDetailGrid 0` desliga para A/B. Física da camada rasa
  ajustável ao vivo (`FogreWave`, `FogreDamping`, `FogreRecovery`, `FogreBladeGain`, `FogreBladeCells`,
  `FogreBladeRadial`, `FogreAttackCap`, `FogreConfinement`, `FogreDivDamp`, `FogreViscosity`).
- `ShallowWaveSpeed` 90 → 45 u/s: a 90 o buraco do golpe fechava em 1,25–2 s; a 45 fica aberto ~3 s. Quatro
  testes do `fog_field` mediam o fechamento no ritmo antigo e tiveram as janelas dobradas (3→6 s, 6→12 s,
  8→16 s); `ctest` 2/2.
- Armadilha de teste: com a câmera livre do MCP o golpe **não** registra no mod (`cuts=0`). Golpear em
  `camera_set mode=normal` e só depois subir a câmera. As observações antigas de "golpe fraco" vistas de cima
  eram isso. Para o Link não cair num vão entre bancos: `set gDeveloperTools.FogreBankLow 110` (névoa uniforme).
- A/B em névoa uniforme, golpe em (250,0,420): com a grade fina, buraco redondo e limpo de ~130–150 u de raio;
  sem ela, mesmo tamanho porém borrado e raso. Na câmera normal o Link fica num vão limpo com parede de névoa.
- Não provado: borda enrolada/vórtice visível (o `swirl` existe na simulação, não aparece no quadro parado);
  movimento contínuo em vídeo; emenda da grade fina andando; custo de GPU com a grade fina; regressão na rampa
  (-31,-80,820). A linha reta de névoa à direita do ponto de teste parece ser a borda do terreno, não conferido.
- Config do jogável limpa (`FogreBankLow`, `FogreWave`, `FogreDetailGrid` removidas) e `cfg.py restore` feito.
- Evidência: `logs/gfx-unify-001/fog-0294-evidencia/v0300-*.png` e os `patch_*.py`; backups em
  `fog-flow-20261112/before-rfc0034`; empacotador `C:\GfxUnify\pack_fog_0300.py`.

### 14/11/2026 09:20 — custo e emenda da grade fina; correção do serrilhado (FogreMaster 0.30.0 `11CE1DF2`, exe inalterado)

- Custo de GPU, mesma vista (250,0,420, câmera normal, `FogreBankLow 110`), três relatórios de 120 quadros cada:
  grade fina ligada march 2,18/2,25/2,28 ms e upscale 4,39/4,15/4,23 ms; desligada march 2,18/2,22/2,26 ms e
  upscale 4,43/4,15/4,30 ms. Diferença dentro do ruído. Ressalva: foram duas sessões seguidas (o host para de
  registrar depois de `FogReportLimit` relatórios, então não deu para alternar na mesma sessão).
- Emenda: de cima (olho a 1000 u), sem quadrado visível na borda da grade fina (±480 u do Link, faixa de 80 u).
  Só quadros parados; andando não foi conferido.
- Defeito achado e corrigido no mod: célula fechada na simulação zerava a densidade da grade fina e abria
  buracos de borda serrilhada (40 u) junto da casa. Agora a célula fechada fica com o repouso, igual à grade
  larga; quem fecha é a máscara `open` da grade de desenho. Mesma versão 0.30.0, pacote novo `11CE1DF2`.
- Rampa (-31,-80,820): sem listras.
- Anterior às duas grades e ainda aberto: borda reta norte-sul da máscara `open` ao lado da casa (x≈330,
  z≈520–620 visto de cima), e `FogreBankLow 110` não deixa a névoa uniforme de verdade (sobram vãos).
- Evidência: `fog-0294-evidencia/v0300-cima-fina-antes-serrilhado.png`, `v0300-cima-fina-depois.png`,
  `v0300-rampa.png`. Config limpa e restaurada.

### 14/11/2026 09:40 — a "borda reta" ao lado da casa é o barranco, não a névoa (pacote `91F1CBBE`, mesma fonte)

- Despejo temporário da grade de chão, da densidade enviada e do campo da simulação (removido depois; o pacote
  `91F1CBBE` é a mesma fonte do `11CE1DF2`, reempacotada). Na vista de cima a imagem tem +X à esquerda e +Z
  para cima.
- A linha fica em x≈160–240, z≈560–880: é a beirada do barranco entre o chão da vila (0) e a parte baixa da
  rampa (−19 a −80). A coluna x=240 da grade de desenho fica fechada pela regra do desnível (`CliffSlope`), que
  existe para a névoa não escorrer pela borda. Resultado: névoa na parte baixa, faixa limpa de ~80–150 u em
  cima, névoa de novo. Conferido de lado (`v0300-barranco-de-lado.png`).
- Sem mudança de código. Estreitar a faixa limpa pediria chão na grade fina (a RFC 0034 manda o chão só na
  grade larga) ou grade de desenho mais fina que 80 u.
- `FogreBankLow 110` é limitado pelo teto dos bancos: o repouso fica entre 0,60 e 0,90, não uniforme.
- Amostras isoladas de chão alto na grade de desenho (20–42 u acima do vizinho: pedras, cercas, placas), por
  exemplo (80,160), (1120,480), (720,720): levantam a névoa num ponto. Tratado na seção seguinte.

### 14/11/2026 09:50 — picos isolados de chão na grade de desenho (pacote `29ABEEC6`, ainda 0.30.0)

- `sampleVillage`: amostra de chão mais de `SpikeRise` (15 u) acima de 6 ou mais das 8 vizinhas abertas passa a
  valer a mediana dessas vizinhas, antes da regra do desnível. Só no mod; a grade da simulação não mudou.
- Validação: build Release, `ctest` 2/2. Em jogo, de cima (olho a 1000 u) sem furos novos; apareceu névoa de
  chão na base da casa em (510,690), onde antes a célula fechava; de lado está rente ao chão
  (`v0300-picos-casa-lado.png`).
- Não provado: comparação antes/depois nos pontos exatos dos picos (o despejo já tinha sido removido); um cume
  real de uma célula só também seria achatado.
- Preferência do mantenedor registrada em 14/11: não fechar turno com pergunta; decidir, executar e relatar.

### 14/11/2026 10:20 — borda densa do golpe medida, teto de densidade na grade larga, emenda andando (pacote `EF4ADC5D`)

- Métrica nova no `fog_field_tests.cpp` (só imprime): depois do golpe, a célula mais densa chega a 0,99 (32 u),
  0,94 (40 u) e 0,75 (80 u) contra repouso 0,60; a 40 u ainda está em 0,86 em 1 s e 0,75 em 2 s. O anel existe na
  simulação e aparece na câmera normal como parede mais clara em volta do buraco (`v0300-final-golpe.png`).
- Limite conhecido: a simulação e o contrato do host cortam a densidade em 1,0. Num banco cheio (repouso 0,90)
  sobra 0,10 para a borda, então lá o buraco quase não ganha anel. Subir o teto mexe no contrato (RFC).
- Corrigido no mod: `submitVillage` somava o desvio simulado ao repouso médio sem teto; acima de 1,0 o host
  recusa a grade inteira e o mod cai no caminho antigo naquele quadro. Agora corta em 1,0. Não cheguei a ver
  esse quadro acontecer em jogo; é correção por leitura do código.
- Emenda andando: duas caminhadas (~170 u e ~275 u, a segunda cruza o deslocamento do domínio), câmera normal,
  sem emenda nem salto visível nos quadros parados (`v0300-final-andando-1/2.png`). Vídeo contínuo não foi feito.
- Observação: só de andar o Link abre uma clareira de ~150 u à volta dele. Não mexi.
- Build Release, `ctest` 2/2, config limpa e restaurada, nada commitado.

### 14/11/2026 10:35 — RFC 0034 com o resultado do protótipo; compatibilidade cruzada

- RFC 0034 ganhou a seção "Resultado do protótipo local": situação por critério e quatro pontos para a revisão
  do contrato (célula fechada, teto de densidade, chão só na grade principal, limite de relatórios de GPU).
- Compatibilidade, na rampa (-31,-80,820), câmera normal: mod 0.29.4 no exe `2CDD7A2F` e mod 0.30.0 no exe
  `8B9C4FA2` carregam, submetem (`flows` = `draw`) e desenham a névoa com a mesma aparência
  (`v0300-compat-*.png`). Comparação por pixel não feita (os quadros não são do mesmo tick).
- Jogável devolvido ao estado de antes: exe `2CDD7A2F`, FogreMaster 0.30.0 `EF4ADC5D`, config restaurada.

### 14/11/2026 10:50 — critérios 2 e 3 da RFC 0034 (quadros parados)

- Caminhada de 600 u em linha reta, (100,330) → (680,330), captura a cada 200 u: sem emenda nem salto da grade
  fina (`v0300-walk600-*.png`).
- Câmera livre a 12°, 35° e 4° (rasante), 120–380 u: sem listras (`v0300-cam-*.png`). A vista a 35° parece
  ter degraus na névoa perto da câmera, mas é artefato da redução da captura; o recorte ampliado
  (`v0300-cam-yaw200-p35-zoom.png`) é liso.
- Pela RFC, só o critério 1 segue parcial (anel ok, giro não visto em imagem). Falta vídeo contínuo em todos.
- Config restaurada; jogável inalterado.

### 14/11/2026 11:00 — sequência do golpe vista de cima (critério 1)

- Golpe em (130,0,330), câmera normal, `FogreBankLow 110`; depois câmera a 420 u de altura. Quadros de jogo a
  20 Hz contados do golpe: 0,3 / 1,5 / 3,3 / 5,5 s (`v0300-golpe-sequencia.png`).
- O vão abre à frente do Link, no arco da espada (não centrado nele), chega a ~300 u de largura em 1,5 s,
  está pela metade em 3,3 s e fechado em 5,5 s.
- Giro: não se vê rotação na sequência, e o `stats` deste golpe ficou `swirl=0,0,0` (o golpe de 14/11 01:40 em
  (250,420) deu `0,-220,-65`). Então nem todo golpe com B parado gera giro; não investiguei qual parte do
  arco decide isso. Critério 1 segue parcial.

### 14/11/2026 11:10 — névoa "acelerada": deriva fixa do shader trocada pelo vento da cena (exe `A99F1FE9`, mod `8C5DF4B9`)

- Queixa do mantenedor: a névoa parece acelerada. Causa no código: o shader somava uma deriva fixa
  `FogFlowWind = (16,5)·2,2` (~37 u/s, sempre na mesma direção) à velocidade das células. As células da
  simulação não levam o vento (ele entra à parte no transporte), e o vento da cena em Kokiri é 6,7 u/s de
  base, 7,8–12 com rajada (`stats` `windbase=67`, `wind=78..121`, em décimos). O detalhe andava 3–5× mais
  rápido que o vento real.
- Correção (protótipo da RFC 0034): com o bit da grade fina, a velocidade enviada passa a ser a da superfície,
  com o vento da cena somado pelo mod, e o shader deixa de somar a deriva fixa (`AmbientFlowWind()` devolve 0
  quando `detailGrid.w > 0`). Sem o bit, o shader faz como antes, então o mod 0.29.4 não muda.
- Arquivos: `fog_volume_shader.h` (host) e `provider.cpp` (mod: `sendDetail`, `ambientX/Z`, teto ±180).
  Backups em `fog-flow-20261112/before-wind-real` e `exe-backups/soh-2cdd7a2f.exe`;
  patch `fog-0294-evidencia/patch_wind_real.py`.
- Validação: build do mod e `ctest` 2/2; host religado (`rebuild7.ps1 -Lus gfx_direct3d11`); jogo abre e
  desenha. A redução da velocidade é pela conta do código, **não medida**: a diferença entre quadros de cima
  ficou abaixo de 1 nível de cinza nas duas versões e, na câmera normal, a câmera se recentra entre os quadros.
  Falta conferir a olho em movimento.
- Pendência na RFC: escrever que, com o bit, a velocidade da célula é a velocidade total da superfície.

### 14/11/2026 15:40 — teto de densidade 1,5 com a grade fina (exe `00A0F4DE`, pacote `F7A7D8B4`, sem commit)

- Problema: a simulação e o host cortavam a densidade em 1,0. A borda do golpe num banco cheio (repouso até
  0,9) não tinha folga, e a névoa empurrada além de 1,0 sumia.
- Mod:
  - `fog::MaxDensity` 1,5 (`fog_field.cpp` linhas 410 e 710; teste de limites em `fog_field_tests.cpp`).
  - `provider.cpp` envia até 1,5 só com `sendDetail` (grade larga e fina da vila). Os outros envios
    (`draw`, faixas elevadas, fallback de volume) cortam em `fog::WireDensity` 1,0.
- Host (`OotNativeViewGame.cpp`):
  - `SubmitFogGrid` virou `SubmitFogGridLimited(play, grid, max)`.
  - `submit` segue em [0, 1]. `submit_flow` aceita até 1,5 quando traz o detalhe, e o detalhe também.
  - As faixas elevadas (`upper`) seguem em [0, 1].
  - O shader já limitava em 1,5, então não mudou.
- Varredura `fog_sweep` com o golpe gravado, bancos deslocados 0–280 u (`fog_sweep/sweep.cpp` ganhou pico, borda
  e massa; `OFFX` desloca os bancos):
  - pico em 2 s: 1,04–1,20, contra 0,998 travado antes;
  - borda acima do repouso: até +0,38, contra +0,34;
  - massa conservada exatamente (253,06 → 253,06; antes 253,03);
  - giro, vão e bancos iguais aos de antes. Os "--" em `OFFX` 0/40 já existiam no código anterior.
- `ctest` 2/2.
- Em jogo, em (130,0,330) com `FogreBankLow 110`:
  - 1391 envios, todos aceitos (`flows` = `draw`);
  - dois golpes com `swirl=-504,-206` e `-501,-216` (pico 50 u/s, 21 u/s aos 2 s) e `gap=77..79`;
  - capturas `v0300j-teto15-*.png`. A imagem quase não muda em relação à `v0300i`, porque acima de ~0,9 o
    banco já é quase opaco.
  - O ganho é físico (massa) e prepara a borda para quando o perfil por densidade passar de 1. Não é visual.
- Backups em `fog-flow-20261112/before-density-ceiling` (exe anterior `C894CBA7` em `exe-backups`). RFC 0034
  atualizada (teto e deslocamento por ciclo de 120 u, que estava escrito 48 u).
- Config restaurada; o jogável fica com o exe `00A0F4DE` e o mod `F7A7D8B4`.

### 14/11/2026 15:45 — névoa empilhada fica mais alta (exe `F00C3EC1`, sem commit)

- `fog_volume_shader.h`, caminho compacto: a altura do banco ganha `+ 1.2 * smoothstep(1.0, 1.3, density)`
  além da curva antiga (0,5 → 1,4 até 1,25). Só a névoa acima de 1 sobe, e isso só existe com a grade fina e
  depois de um golpe. Backup em `fog-flow-20261112/before-density-ceiling/fog_volume_shader.h`.
- Diagnóstico antes de escolher o valor: build temporário com `+6 * smoothstep(1.0, 1.08)` (exe descartado).
  - Depois do golpe, levanta uma parede só do lado para onde a lâmina empurra, longe do Link; não é um anel
    inteiro.
  - Assentado (20 s sem golpe), nada sobe.
  - Ou seja, densidade acima de 1 chega ao shader só como névoa empilhada (`v0300k-DIAG-*.png`).
- Primeiro valor, `0.9 * smoothstep(1.0, 1.45)` (exe `EC38B835`): sem diferença mensurável contra o
  `00A0F4DE` na mesma vista lateral. A diferença por pixel fica no ruído entre sessões, porque o padrão dos
  bancos anda com o tempo.
- Valor final:
  - Vista lateral baixa (olho (-60,70,330) → (130,5,340)), ~0,5 s após o golpe: o monte do lado empurrado sobe
    visivelmente acima do banco (`golpe-pilha-lado-comparacao.png`, `v0300k-final-lado-golpe.png`).
  - O banco assentado não muda (`v0300k-altura-lado-assentado.png`).
  - A comparação é entre sessões, não por pixel no mesmo tick.
- O jogável fica com o exe `F00C3EC1`, o mod `F7A7D8B4` e a config restaurada.

### 14/11/2026 15:55 — Lost Woods: névoa iluminada pela imagem (experimento desfeito)

- Hipótese: a névoa clara demais no Lost Woods sai se o host iluminar a névoa pelo brilho da cena em volta, já
  que a luz do jogo não separa o túnel da vila.
- Protótipo (exe `A9B6B9E0`):
  - bit `2048` (`LINKSPAN_OOT_FOG_FLOW_SCENE_LIGHT`) passado até o backend;
  - cópia da cena com mips (global no `.cpp`, como `gFogDetail`; resolve do MSAA 4x);
  - `FogColor` multiplica a cor por `max(piso, L/ref)` lido a ~1/32 da largura;
  - CVars `FogSceneStrength`, `FogSceneReference` e `FogSceneFloor` para calibrar ao vivo.
- Resultado:
  - Funciona mecanicamente. Com `ref` 1,0 e piso 0, a névoa do Lost Woods fica cinza escura e convincente
    (`v0300l-luz-lostwoods-ref1-piso0.png`).
  - Não separa as cenas: o mesmo ajuste deixa Kokiri cinza também (`v0300l-luz-kokiri-ref1-piso0.png`).
  - Com o ajuste brando (`ref` 0,30, piso 0,35), Lost Woods não muda e a névoa perto em Kokiri perde 8%.
  - Brilho médio da tela (gamma, com névoa): Kokiri 0,28, Lost Woods 0,23. O chão atrás da névoa no Lost Woods
    é tão claro quanto a grama da vila, e o escuro está nas paredes e no teto.
- Decisão: desfeito no host e no mod, para não deixar bit de contrato sem ganho.
  - Arquivos completos do experimento em `fog-flow-20261112/scene-light-experiment` (os `.diff` podem ter sido
    condensados pelo rtk).
  - Backup de antes em `fog-flow-20261112/before-scene-light`.
  - O exe `E46B0990` foi recompilado das fontes restauradas: boot, 250 envios aceitos e golpe registrado.
  - Mod reinstalado como `74E54CB2` (o `provider.cpp` restaurado precisou ter a data atualizada, senão o MSBuild
    não recompilava).
  - CVars `FogScene*` removidas da config (`clean_fogre.py` agora apaga também essas).
- Para a RFC do Lost Woods: o sinal precisa ser da cena, não do pixel. Candidatos:
  - luminância das paredes acima da névoa (amostrar a imagem acima do topo da camada, não atrás dela);
  - cor de ambiente do jogo por sala, se ela variar dentro do Lost Woods;
  - perfil por cena enviado pelo mod.

### 14/11/2026 16:00 — Lost Woods: brilho próprio no mod (pacote `5457BEA6`, exe `E46B0990`, sem commit)

- Sem sinal genérico (seção 15:55), a cena ganhou ajuste de direção de arte no próprio mod. Não há mudança de
  contrato.
  - `provider.cpp` `draw()`: em `SCENE_LOST_WOODS`, a cor da névoa é multiplicada por
    `FogreLostWoods`/100.
  - Padrão 60 (`LostWoodsBrightness`), ajustável ao vivo (`set gDeveloperTools.FogreLostWoods 60`).
  - Kokiri e as outras cenas não passam por esse caminho.
- Prova na mesma sessão, entrada `11e`, câmera normal: com 100 a névoa brilha branca no túnel escuro; com 60
  fica névoa cinza-azulada que pertence à cena (`lostwoods-brilho-comparacao.png`, `v0300m-*`).
- `ctest` 2/2.
- Config limpa (`FogreLostWoods` removida).
- Falta a confirmação do mantenedor sobre o valor (60 é escolha minha, a partir das capturas).

### 14/11/2026 16:15 — Graveyard e Shadow Temple: mesmo ajuste de brilho (pacote `C383C2AD`, exe `E46B0990`, sem commit)

- Conferência das outras cenas escuras com o build atual. Em ambas a névoa a 100% brilhava branco-azulada
  contra a rocha quase preta:
  - Graveyard sala 0, o corredor de rocha que leva ao Shadow Temple;
  - Shadow Temple sala 2.
- `provider.cpp` `draw()`: o ajuste do Lost Woods virou um `switch` por cena. Cada cena tem uma CVar e um padrão:

  | Cena | CVar | Padrão |
  |---|---|---|
  | Lost Woods | `FogreLostWoods` | 60 |
  | Graveyard | `FogreGraveyard` | 45 |
  | Shadow Temple | `FogreShadow` | 45 |

  - Kokiri continua sem multiplicador.
  - Backup em `fog-flow-20261112/before-scene-brightness`.
- Prova na mesma sessão, câmera normal, `FogreBankLow 110`. Com 45 a névoa fica cinza e assenta nos corredores;
  com 100 volta o brilho:
  - Shadow Temple: entrada `37`, Link em (−254,−63,731);
  - Graveyard: entrada `e4`, `walk_to` até a sala 0 (1733,142,85).
  - Capturas: `cenas-escuras-brilho-comparacao.png`, `v0300o-*`.
- `ctest` 2/2.
- Config limpa (`FogreBankLow`, `FogreGraveyard`, `FogreShadow` removidas).
- Os padrões 45/60 são escolha minha a partir das capturas e aguardam o mantenedor.

### 14/11/2026 16:35 — barranco: a grade fina fecha só onde a névoa ficaria pendurada (pacote `F3D25A4F`, exe `E46B0990`, sem commit)

- Pendência da RFC 0034 ("Chão só na grade principal"): faixa sem névoa de 80–150 u no topo do barranco ao lado
  da casa (x≈160–240, z≈560–880). Causa:
  - a célula de beirada (`CliffSlope`) fecha na grade de desenho de 80 u;
  - a grade fina herdava essa máscara pela interpolação bilinear (`smooth(open)`).
- Regra nova no `provider.cpp`, sem mudança de contrato nem de host:
  - O host desenha o piso como média bilinear de `floor·densidade / densidade` da grade de desenho. O mod repete
    essa conta em cada célula fina e compara com o chão da própria célula (`cell.floor` da simulação, 40 u).
  - A célula fina fecha só onde esse piso fica acima do chão real: de 4 u acima (`FloatAllowed`) a 16 u
    (`FloatClosed`) ela vai fechando. Se o piso fica abaixo, a névoa só se enterra, e o terreno a esconde.
  - A célula de beirada conta como aberta para a grade fina. Água, parede e falta de chão continuam fechando
    pela máscara de 80 u, porque `VillageCell.cliff` só marca o fechamento pelo degrau.
  - Vale num raio contínuo de 250–360 u em volta do Link (`CliffFitInner/Outer`), dentro da área em que o host usa
    só a grade fina. A grade anda em passos de 40 u; se a regra mudasse junto da borda dela, a névoa do barranco
    saltaria a cada passo.
  - CVar `gDeveloperTools.FogreCliffFit` (padrão 1; 0 volta à 0.30.0) para A/B ao vivo.
- Descartado: pôr a célula de beirada no piso desenhado dentro da grade fina (modo 2, testado em jogo). Muitas
  dessas células caem em telhado ou toco, puxam o piso para cima e a névoa some em áreas grandes
  (`v0301c-cima-fit2*.png`).
- Prova em jogo, `FogreBankLow 110`, mesma sessão para cada par:
  - De cima a 700 u (`v0301h-cima-fit0/1`): a faixa limpa larga e esfumada vira só o triângulo do terraço. Ali
    o piso desenhado vem da célula de baixo, e a névoa fica enterrada. A borda passa a ser a silhueta do
    paredão, nítida.
  - Rasante (`v0301d-rasante-fit0/1`): névoa até o pé do paredão e atrás do Link, sem lâmina pendurada.
  - Reta de 580 u, (100,330)→(680,330), com câmera fixa de cima (`v0301f-reta-0..4`): sem salto de grade.
  - Lost Woods: imagem igual nos dois modos (chão plano).
  - Comparação: `barranco-cliff-fit-comparacao.png`.
- `ctest` 2/2.
- Config limpa.
- Backup em `fog-flow-20261112/before-cliff-fit`.
- Limite que fica: o topo junto da beirada (até uma célula de 80 u) segue sem névoa, porque o piso desenhado ali
  é o de baixo. Resolver isso pede chão na grade fina, que a RFC 0034 deixou de fora.
- Regressão do golpe com o pacote final, em (130,0,330), câmera normal, bancos cheios (`v0301i-golpe-*`): vão
  limpo aos 0,6 s, névoa voltando em fiapos aos 2 s, como na 0.30.0.

### 14/11/2026 16:40 — noite: brilho pela altura do sol (pacote `BCDAEBFF`, exe `E46B0990`, sem commit)

- Kokiri à noite, com bancos cheios: a névoa saía azul-clara e brilhante, mais clara que tudo na cena. A cor vem
  de `fogcolor::Target`, cuja exposição satura em pico 100. A energia noturna de Kokiri dá ~105 (stats
  `env=60,80,110/50,50,90/40,50,80`), então a noite não escurecia nada.
- `provider.cpp` `draw()`: em cena com céu (`envCtx.skyboxDisabled == 0`), a cor é multiplicada por um fator
  que vai de `FogreNight`/100 (padrão 55) com o sol abaixo do horizonte até 1 com o sol acima. O sinal é
  `envCtx.sunPos.y`, que o jogo recalcula do relógio a cada quadro.
  - A passagem acontece com o sol entre −15% e +15% do raio (`NightTwilight`), contínua no anoitecer.
  - O fator multiplica o brilho por cena (Lost Woods etc.).
  - Interiores não mudam.
- Este é o sinal da cena que a nota do Lost Woods pedia, só que para o relógio. Cenas escuras de dia
  (Graveyard sala 0, Shadow Temple) têm ambiente alto e continuam no ajuste por cena.
- Prova, Scene Selection com `R`, (130,0,330), `FogreBankLow 110`:
  - noite, `FogreNight` 100 (antes) contra 55 (padrão) na mesma sessão: a névoa deixa de brilhar e fica cinza,
    na luz da cena;
  - dia: imagem igual com 55 e 100.
  - Capturas: `noite-brilho-comparacao.png`, `v0301k-*`.
- `ctest` 2/2.
- Config limpa.
- Valor 55 escolhido por mim a partir das capturas; aguarda o mantenedor.
- 16:55, pacote `B5AC1632`: os dois ajustes deixaram de se multiplicar e passou a valer o mais forte
  (`min`).
  - Motivo: no Graveyard sala 0 à noite, 45% × 55% ≈ 25%, e a névoa virava uma sombra escura sem leitura
    (`v0301l-cemiterio-noite.png`). Só com 45% ela volta a se ler como névoa
    (`v0301l-cemiterio-noite-so45.png`, mesma sessão, `FogreNight 100`).
  - Lost Woods à noite com o produto (33%) já se lia (`v0301l-lostwoods-noite.png`); com o `min` fica em 55%.
    Lost Woods à noite com o pacote `B5AC1632` conferido às 17:17: névoa cinza a 55%, sem brilho contra o túnel
    (`v0301m-lostwoods-noite-min.png`). Shadow Temple sala 2 à noite (18:59): igual ao dia a 45%; interior, o
    ajuste da noite não entra (`v0301n-sombras-noite.png`). O Graveyard sala 0 à noite com o pacote `B5AC1632` no
    padrão foi conferido: névoa a 45%, legível (`v0301m-cemiterio-noite-min.png`).
  - `ctest` 2/2.
  - Config limpa.

### 14/11/2026 20:20 — pouso: a batida do Link abre a névoa (FogreMaster 0.31.0, pacote `4F7D8973`, exe `E46B0990`, sem commit)

- **Antes:** o corpo do Link e dos atores afastava a névoa só pelo deslocamento horizontal. Cair de um platô
  na camada não mexia em nada.
- **`fog::Field::land`:** novo, em `fog_field.cpp/.h`. Ele empurra a névoa só para fora, pelo
  `disturbMotion` com `radialBase` 0. O empurrão é `LandOutward` (1,0) × a velocidade da batida, até 4× o
  teto por tick do golpe, num disco de 2 a 4 células, espalhado nos ticks do ataque.
  - O vão, o anel e o fechamento saem da onda da camada rasa; nada escreve o anel.
  - Abaixo de `LandMinSpeed` (90 u/s) a batida não conta, porque é passo ou degrau.
- **Provider:** no quadro em que o Link volta ao chão depois de pelo menos 3 quadros no ar, a queda do
  último quadro no ar (`prevPos.y - world.pos.y`, em u/s) vira a batida.
  - O contador zera na troca de cena e de sala.
  - O diagnóstico ganhou `lands=` e `landpeak=`, e o buffer passou para 1024.
- **Primeira tentativa, descartada:** `LandOutward` 0,35 com o teto de 60 u/s. A batida só levava o centro de
  0,60 a 0,50, sem anel.
- **Teste novo** (`fog_field_tests` §6, grade 40 u, batida de 220 u/s):

  | Medida | Resultado |
  | --- | --- |
  | Centro | 0,33 |
  | Anel | 0,657 a 113 u (repouso 0,60) |
  | Giro | 0 |
  | Vão aos 13,5 s | 0,593 |
  | Erro de massa | 0 |
  | Passo leve e batida acima da camada | não mexem na névoa |

  `ctest` 2/2.
- **Em jogo (Kokiri, de dia, 20:22):** o Link correu para fora do platô em (-330, 120, 700) e caiu uns 180 u
  no vale.
  - Fiz duas quedas. O diagnóstico só mostra a primeira (`lands=1`, `landpeak=495`), porque o `main.lua` grava
    a linha só quando outra medida muda. Corrigido depois da prova: o `main.lua` grava as 8 primeiras mudanças
    de `lands=` (pacote `4F3BAA66` → `4F7D8973`, só Lua, sintaxe conferida com `texlua`). Conferido em jogo às 20:29:
    nova queda do platô, linha gravada com `lands=1 landpeak=435`. O ataque com pulo (Z+A sem alvo) não saiu
    pelo input do MCP (`cuts=0`, `lands=0`), então golpe e pouso juntos continuam sem prova.
  - A primeira abertura desta sessão caiu na seleção de arquivo em `Rando::Context::SetSpoilerLoaded`, logo
    depois do `shiplua_open_file 0`. É a falha intermitente da thread do Sail; o mod não aparece na pilha, e a
    segunda abertura passou.
  - A batida abre uma clareira de umas 4 células em volta dele (`v0310e-5.png`), e a névoa fecha de novo em
    ~7 s (`v0310e-6.png`). Comparação em `pouso-anel-comparacao.png`.
  - A captura `v0310e-5` saiu com as cores em faixas: foi a captura, não o jogo.
  - O teleporte do MCP não serve para provar a queda, porque assenta o Link direto no chão. Use a corrida
    para fora do platô.
- **Pacote:** script em `C:/GfxUnify/pack_fog_0310.py`. A 0.30.0 (`B5AC1632`) ficou em
  `C:/GfxUnify/backup-mods-fogre-0300`, e o fonte de antes em `fog-flow-20261112/before-landing`.
- **Em aberto:**
  - O anel mais denso aparece no teste, mas é discreto no jogo; a clareira é o que se lê.
  - O tamanho (até 4 células numa queda de 180 u) é escolha minha e aguarda o mantenedor.
- Config limpa.

### 14/11/2026 20:45 — a névoa sobe (FogreMaster 0.32.0, pacote `13446A24`, exe `7A1C58F1`, sem commit)

- **Pedido do mantenedor:** "a simulação de fluido não sobe, tipo é névoa".
- **Causa no mod:** a camada rasa já levantava parte da coluna no golpe, no pouso e nas explosões
  (`raisedDensity`/`verticalSpeed`). Mas o `submitVillage` (Kokiri) mandava `raised_fraction = nullptr` e não
  ligava `LINKSPAN_OOT_FOG_FLOW_LIFT`. Por isso o diagnóstico dava `loft=0` e a névoa só escorria no chão.
- **Correção no mod (`provider.cpp`):**
  - A fração levantada é lida da simulação perto do Link, como o desvio de densidade, e vai na grade de
    desenho. Fica limitada a `LINKSPAN_OOT_FOG_MAX_RAISED_FRACTION` e é zero em célula fechada, que o host
    recusaria.
  - O `loft` volta a medir.
- **Teste novo** (`fog_field_tests` §7): a fração levantada chega a 0,58 no golpe e a 0,36 no pouso no
  primeiro segundo, e cai a 0 em 9 s. `ctest` 2/2.
- **Desenho antigo no host:** a faixa levantada era uma cópia do perfil do chão subida em
  `support.y = 0,65 × camada`, uns 17 u na Kokiri. Em jogo, com `loft=697`, isso aparecia como uma laje
  flutuando na borda do vão (`v0320b-3.png`), não como névoa subindo.
- **Correção no host, só no desenho, sem mudar o contrato:**
  - O `oot_fog.h` só define a fração "carried in the raised band", sem altura nem forma.
  - Em `GFX-UNIFY-001-host/libultraship`, o `fog_volume_shader.h` ganhou `RaisedFogProfile`: a faixa levantada
    sai do chão por `support.y` e se espalha numa coluna `RaisedStretch` (2,5) vezes mais alta e mais rala, com
    a mesma massa.
  - No `gfx_direct3d11.cpp`, o teto da caixa do volume sobe `liftOffset + 1,5 × camada` (`kFogRaisedStretch`),
    para o raymarch não cortar a coluna.
  - Só o caminho compacto mudou. O largo (`WideFogProfile`) continua com o deslocamento.
  - Backup em `fog-flow-20261112/before-lift-stretch`.
- **Build:** `rebuild7.ps1 -Lus @('gfx_direct3d11') -Soh @()`, chamado na sessão e não por
  `powershell -File`, porque o array vazio não passa. Saiu o exe `7A1C58F1`, instalado em
  `C:/GfxUnify/playable` com o pdb. O `E46B0990` ficou em `exe-backups`.
- **Em jogo** (Kokiri, de dia, 20:42, câmera normal atrás do Link, dois golpes com B):
  - A névoa em volta sobe como uma coluna alta e difusa, até a altura do barranco (`v0320c-2/3/4.png`).
  - Aos 6 s e aos 12 s ela já assentou com a cara de antes (`v0320c-6s.png`, `v0320c-12s.png`).
  - Comparação em `nevoa-sobe-comparacao.png`. Sem recusa do host no log.
- **Pouso (provado em jogo às 20:48, sessão `logs/playtest/20261114-204431-f23f1c`):**
  - O Link correu para fora do platô (-330,120,700) com a câmera livre. O stick é relativo à câmera:
    olhando para +Z, `[-127,0]` leva a +X; com a câmera em (200,10,520) olhando (-30,-40,700), `[-78,-100]`.
  - O log deu `lands=1 landpeak=376`. O `loft=66` dessa linha é do quadro do pouso, antes da subida.
  - No pouso seguinte, a linha trouxe `loft=577`: a fração levantada desenhada chegou a 0,58, perto do teto
    0,70.
  - Captura de lado, baixa: `v0320h-4.png` (antes), `v0320h-7.png` (~1 s, coluna alta atrás do Link) e
    `v0320h-9.png` (~20 s, de volta rasteira). Comparação em `pouso-sobe-comparacao.png`.
  - Em `v0320h-8.png` a câmera a y=10 ficou dentro de um banco que passava. Não é a coluna do pouso.
  - O §7 do teste agora conta só células com densidade > 0,5 × repouso (o centro esvaziado inflava a
    métrica). Os valores não mudaram (0,582 e 0,358). `ctest` 2/2.
- **Em aberto:**
  - `RaisedStretch` 2,5 é escolha minha.
  - O caminho largo (grade acima de 1024 u e de 2560 u) não ganhou a coluna.
  - O custo de GPU da caixa mais alta não foi medido.
- Config limpa.

### 14/11/2026 21:15 — coluna no caminho largo e nos decks; custo medido (exe `CD8B9F44`, sem commit)

- **Shader (`fog_volume_shader.h`):**
  - O `WideFogProfile` usava a cópia do perfil subida por `support.y`, a mesma laje que o compacto tinha.
    Agora a faixa levantada vira `GroundFogAverage(h − offset, rise, espessura × RaisedStretch) / RaisedStretch`.
    É a mesma coluna esticada do compacto, com a mesma massa.
  - `RaisedStretch` subiu para antes do `WideFogProfile` e vale para os dois caminhos.
  - Sob um andar de cima (`limitLift`), o esticamento é limitado ao vão: `(available + espessura − offset) / espessura`,
    entre 1 e 2,5. Assim a coluna não atravessa o piso de cima.
  - O teste de alcance do caminho largo (`supportRanges`) usa `grid.z + RaisedReach()` em vez de
    `grid.z + support.y`, para não pular a parte alta da coluna.
  - O que isso muda hoje:
    - O FogreMaster não usa o caminho largo: a Kokiri tem 2480 u e as outras cenas 768 u.
    - Mas o `UpperFogDensity` (névoa dos andares de cima) chama o `WideFogProfile` também no caminho compacto.
      A névoa levantada dos decks passa a ser coluna. Não foi provado em jogo: `decks=0` na varanda da casa do Link.
  - O fxc 10.0.26100 compila `PSMain` com e sem MSAA e o `PSLayer`. O log do jogo não mostrou falha de shader.
  - Backup em `fog-flow-20261112/before-wide-stretch` (shader `8696F65C`, d3d11 `C1501C12`).
- **Diagnóstico de custo (`gfx_direct3d11.cpp`, só host, sem mudar contrato nem layout de classe):**
  - Com `gDeveloperTools.PackGpuTimings` 1, os relatórios `Fast3D fog GPU` não param mais em 4.
  - Cada relatório traz `lift_frames`: quantos dos 120 quadros tinham a coluna levantada (caixa mais alta).
  - As marcas ficam em estado estático do .cpp, para não mudar o layout de `GfxRenderingAPIDX11`.
- **A caixa só cresce enquanto há névoa levantada.** O `UpdateFogLift` só liga `mFogLiftCurrent` com
  `maxRaisedFraction > 0,002`. Em repouso, o custo não muda.
- **Custo medido na mesma sessão** (21:13, Kokiri, vale, câmera normal parada atrás do Link, 1920×1009, MSAA do vivo):
  - em repouso, p50 de 7,3 a 7,4 ms;
  - com golpes seguidos e `lift_frames` 115–120/120, p50 de 7,9 ms;
  - logo, uns +0,5 ms (~7%), só enquanto a névoa está no ar.
  - Linhas em `fog-0294-evidencia/v0330-custo-gpu.log`.
- **Sem regressão no chão:** os golpes abrem o vão, que fecha em seguida (`v0330-chao-0..3.png`). O log deu `cuts=4 loft=692`.
- **Exes:** `7A032D7C` (só o shader) e depois `CD8B9F44` (shader + diagnóstico), instalado em `C:/GfxUnify/playable`.
  O `7A1C58F1` está em `exe-backups`.
- **Em aberto:**
  - A coluna dos decks não foi vista em jogo.
  - O custo-base da névoa (~7,4 ms de raymarch em 1920×1009) é alto, mas vem de antes.
  - `RaisedStretch` 2,5 continua sendo escolha minha.
- Config limpa (`PackGpuTimings` 0).

## Próxima ação recomendada

- Liberar cerca de 10 GB em C: ou D: e configurar um build limpo por CMake a
  partir de `GFX-UNIFY-001-host` (E: é pendrive USB 2.0 e não serve). Repetir a
  prova e rodar o CTest.
- Integrados em 10/11 e provados em jogo: cascatas, águas rasas, chuva, GI, dynres com fronteira mundo/HUD, HDR com histórico e decals de impacto (bomba e espada). Tudo junto no pack `KokiriUnboundFull.zip`.
- R029 (poeira e vaga-lumes) entrou no mesmo pack (`348A463E`), provado com sonda e com o pack real.
- R054 (vento), R049/R050 (folhas do arbusto), R057/R058 (cacos de pote) e R059/R060 (gorro) estão provados em jogo (seção 19:25). Folha de árvore e cacos com bomba provados em 11/11 (seção 05:40). Pendentes: cacos na água, gorro adulto e nadando.
- R028 (feixes de sol) entrou no pack em 11/11, dentro do passe `contact` (seção 05:40), e foi refeito na seção 06:35 (fonte estreita e fator de ar). R014 (emissivos) e R002/R005 (GGX e céu como IBL) entraram no mesmo pack `C96D68C5`. O pack segue com 8 passes, o teto do host: qualquer efeito novo precisa caber num passe existente ou o limite do `PackManifest.h` tem de subir.
- Próximos do checklist que cabem em passes existentes: R028 entre copas sem neblina (Kokiri de manhã testado em
  11/11: a neblina vence); medir o custo de GPU do AA e do bloom. GGX na chuva e R070/R071 provados em 11/11
  (seção 07:05); R015 (bloom) provado na seção 07:40; R003 v2 integrado e desligado (seção 07:50). Pack vivo
  `2EDB3817`.
- M02 aplicado (seção 11:30). Situação da M02b, a camada de névoa composta depois do `world`:
  - calibração do Codex aplicada e com A/B em 12h/22h (seção 22:30, exe `F60E0050`);
  - ligada no pack vivo com o modo 3 (τ/4) como padrão do host (seção 22:55, exe `9926BC40`, pack `35503DD9`);
  - matriz MSAA 1×/4× × LOD 0/1/2 dentro do ruído e composite a ~0,11 ms (seção 12/11 06:40);
  - falta a cor noturna da 0.26.0.

  O M05 está provado (seção 22:30) e precisa de `WaterSolver 1` para agir. O M10 v2 está adotado, e a deriva
  com o tempo correndo foi conferida. Falta o custo numa máquina mais fraca. O vazamento de nuvem no túnel e as
  listras do reflexo da água estão corrigidos no pack vivo `784CD2AC` (seção 12/11 13:55, subseção 14:55). A base
  da M12 ainda tem o laço antigo do reflexo. O `/20` dos motes e o cartão de
  título fantasmado foram corrigidos na seção 12/11 06:40. M13 provado em jogo e otimizado (seção 12/11 08:40):
  falta a decisão de adoção e um caso de bokeh com luzes distantes.
- A neblina já consome o vento da cena (seção 19:45, variante na cópia de prova). A grama fica com o dono da GRASS-004-008 no `LINK-GRASS-003`, com a receita da mesma seção.
- Próximo do checklist: o corte da vegetação dinâmica do provider (R047/R049, desenho nas NOTAS do Codex), também com a GRASS-004-008.
- Commits locais até `df332e67b` (host: vento, folhas, destroços, gorro) e `e587e4e1` (libultraship), sem push. Fora de commit:
  - o provider Policroma com a ponte V2, que não tem worktree própria, só a cópia em `logs/gfx-unify-001/policroma-v2`;
  - os packs, em `logs/gfx-unify-001/*/pack`;
  - este handoff e o claim.
- Playtest do mantenedor de 12/11 tratado (seção 13/11 04:45). O jogável está em exe `D5583C93`, pack `799EA7FF`,
  FogreMaster 0.28.0, grama 0.9.12 e Fairy-Light-Color 0.1.0. O que ficou em aberto dessa rodada:
  - decisão do mantenedor sobre a malha da névoa na vila: cobertura menor com a grade seguindo o Link (só o mod)
    ou grade maior no contrato do host (RFC);
  - conferir a olho, andando no Hyrule Field, a troca de LOD da grama 0.9.11/0.9.12;
  - conferir o caminho só de sombra numa cena fora da `UnboundArea` (Kakariko) e o custo das cascatas em 4096;
  - o upscale da névoa custa de 3,6 a 3,8 ms com a névoa na tela toda: investigar no host;
  - A/B justo de GPU da névoa 0.28.0 contra a 0.26.0, no mesmo enquadramento;
  - dar casa ao Fairy-Light-Color e à fonte da névoa 0.28.0, que vivem só em `logs/gfx-unify-001/`.
- Marcos ainda abertos: M02 (cor noturna da 0.26.0), M03 (A/B da grama e custo em movimento), M05 (transporte e
  flutuação de objeto, repetir após recarga), M06 (A/B de custo e oclusão da luz local), M10 (custo em máquina
  mais fraca), M11 (prova de cintilação; histórico realimentado pede RFC), M12 (margem, oclusão, reflexo,
  submersão, MSAA 1× e ciclo de vida; a base v5 tem o laço antigo do reflexo) e M13 (bokeh com luzes distantes; a
  adoção é do mantenedor).
- Sem commit nesta rodada. No host, além do que já estava solto: `WorldPass.cpp`, `WaterRipple.cpp`,
  `fog_volume_shader.h` e `gfx_direct3d11.cpp`.

### 14/11/2026 15:00 — ciclo do mapa de fluxo mais longo com a grade fina (exe `9C89496A`)

- Depois da deriva fixa, a mudança mais rápida que sobrava era a troca de fase do mapa de fluxo: o padrão se
  refazia a cada 36 ticks (1,8 s). Com a grade fina, o host passa a usar 72 ticks (3,6 s). Para um golpe
  (100+ u/s) não esticar o ruído pelo buraco, o deslocamento por ciclo é limitado a 48 u. O vento de ~8 u/s
  dá 29 u por ciclo, abaixo do teto. Sem a grade fina, tudo segue como antes (36 ticks, sem teto).
- Arquivos: `gfx_direct3d11.cpp` (`cycleTicks` 36/72) e `fog_volume_shader.h` (teto em `FlowDetail`). Backup
  em `fog-flow-20261112/before-flow-cycle` e `exe-backups/soh-a99f1fe9.exe`.
- Medição com câmera livre parada em (130,140,80) → (130,0,380), quadros a 1 s de jogo, filtro de mediana 5,
  faixa da névoa sem o Link: no estado novo a imagem muda em média 3,6–6,7 níveis de cinza por segundo; com a
  grade fina desligada ao vivo (`FogreDetailGrid 0`, deriva de 37 u/s e ciclo de 1,8 s) muda 8,7–14,2. A
  névoa ficou 2 a 4 vezes mais calma. Evidência em `fog-0294-evidencia/v0300c72-*`.
- Golpe com a câmera normal: o buraco não fica borrado. Config restaurada (Menu 1), `FogreDetailGrid`
  retirado.

### 14/11/2026 15:10 — giro do golpe: teto do fluxo 120 u e nova calibração da camada (exe `C894CBA7`, mod `47EBFACD`)

- Teto de deslocamento do mapa de fluxo (seção anterior) subiu de 48 para 120 u por ciclo de 3,6 s. Com 48 u o
  detalhe andava no máximo a ~13 u/s e apagava o giro do golpe (15–40 u/s). Com 120 u (~33 u/s) o giro arrasta o
  detalhe e o sopro do golpe (100+ u/s) continua cortado. Golpe com a câmera normal: buraco limpo e fiapos
  entrando no vão de 1 a 3 s (`fog-0294-evidencia/v0300g-giro-*`).
- O jogo registrava pouco giro: `swirl` com pico 19,5–19,7 u/s e 4,6–5,5 u/s aos 2 s, enquanto o teste a 40 u
  dava 39 e 15. Ajuste ao vivo pelas CVars: confinamento 6, amortecimento 0,25 e sopro 2,8 levaram o giro
  aos 2 s a 10–12 u/s, mas o `fog_field_tests` reprovou. O vórtice se sustenta sozinho e os bancos não voltam
  ao padrão (desvio de 0,383 aos 16 s). De cima, a névoa fica toda manchada.
- Varredura offline (`fog-0294-evidencia/fog_sweep/`, mesmas medidas dos testes): confinamento acima de 3 deixa o
  campo caótico (passa/falha alternado entre vizinhos). Região estável: amortecimento 0,22–0,25, confinamento 3,
  divergente 0,20–0,25. Fixado em `fog_field.h`: `ShallowDamping` 0,45→0,25, `ShallowBladeGain` 1,8→2,8,
  `ShallowDivergenceDamping` 0,15→0,25, confinamento mantido em 3,0. Teste a 40 u: giro aos 2,2 s 15→24,4 u/s;
  bancos aos 16 s 0,025 (limite 0,053); vão a 80 u aos 12 s 0,546 (limite 0,540, margem pequena).
  `ctest` 2/2. Backup em `fog-flow-20261112/before-swirl-tune`.
- Em jogo, sem CVars: `swirl=-1,-261,-66`, `gap=79,79,535`. O pico subiu de ~19,5 para 26,1 u/s e o giro aos
  2 s de ~5 para 6,6 u/s. Aos 14 s a névoa assentou, sem as manchas da versão com confinamento 6
  (`v0300h-final-*`). O ganho tardio é modesto: o jogo segue bem abaixo do teste (6,6 contra 24). Hipóteses
  não verificadas: o `swirl` mede em volta do ponto do corte e não do centro do vórtice; o golpe real tem
  geometria diferente da do teste; o repouso varia com os bancos.
- A emenda reta vista de cima perto de (130, 0, 600) é a parede de um platô do cenário, não defeito da névoa
  (`v0300h-emenda-cima.png`).
- Pendente no critério 1: espiral nítida aos 2 s. O próximo passo é medir a circulação em volta do centro real
  do vórtice (máximo do rotacional) antes de mexer de novo na física.

### 14/11/2026 15:20 — giro do golpe: trajetória real da espada e `ShallowBladeCells` 3,4 (mod `01B158B0`)

- Diagnóstico temporário (`patch_blade_trace.py`, já desfeito; provider idêntico ao backup) gravou a lâmina num
  golpe B parado em (130,0,330): lâmina Kokiri de ~30 u, base a ~15 u do Link, só 2 ticks registrados, ~130°
  de uma vez (`blade0=-10,24,12/-28,26,-11 blade1=7,22,13/2,17,42`). O teste usava um arco ideal de 64 u em 4
  ticks, e era por isso que o jogo ficava muito abaixo do teste.
- A varredura (`fog_sweep`, modo `game`) com esse golpe reproduz o jogo (giro aos 2 s: −7,8 na calibração
  original, −11 com a da seção anterior; no jogo −5 e −8,7). O teto `AttackCap` não muda nada. O que conta é
  quanto ar a lâmina alcança: `ShallowBladeCells` 2,2→3,4 (radial mantido em 1,2) leva o golpe real a −18,8 aos
  2 s. De 3,2 a 3,6 e radial de 1,0 a 1,4, os testes de vão (40 e 80 u) e de bancos passam.
- `fog_field_tests` (golpe ideal, 40 u): giro aos 2,2 s 24→42 u/s; borda até 0,994, 0,85 aos 2 s; vão fecha;
  bancos aos 16 s 0,084 (limite 0,120). `ctest` 2/2.
- Em jogo (exe `C894CBA7`): `swirl=-1,-503,-214`, `gap=79,79,445`. O pico vai de 19,5 para 50,3 u/s e o giro
  aos 2 s de ~5 para 21,4 u/s (~4×). Na câmera normal o golpe abre um vão limpo aos 0,6 s, a névoa volta em
  fiapos curvos aos 2 s e quase fecha aos 4 s (`v0300i-c34-*`).
- Critério 1 da RFC 0034: giro agora medido em jogo (21 u/s aos 2 s ≈ 12°/s a 100 u) e visível como fiapos
  curvos. Uma espiral nítida em quadro parado ainda não aparece; falta conferir em vídeo contínuo.

### 14/11/2026 22:05 — cache de shaders dos packs no host (exe `CF065B62`)

- `WorldPass.cpp`: `ActivateWorldPass` compila os passes do pack em paralelo e por um cache em disco
  (`<app>/cache/shaderpacks`, chave de 128 bits sobre fonte, includes, macros, alvo e flags, teto de 256 arquivos).
  KokiriUnboundFull: 42 s frios (o `world` sozinho) → 2 ms quentes. Era isso que travava o boot e fez a proteção
  desligar o Policroma em 12/11. Detalhes e Policroma 0.6.0 (grafo Iris reduzido) no handoff SHADERPACK-001.
  Backup do fonte em `logs/gfx-unify-001/shader-cache-20261114/WorldPass.cpp.antes`; exe anterior `CD8B9F44` em exe-backups.

### 14/11/2026 22:30 — cache de D3DCompile no backend DX11 (exe `E04293A5`)

- `gfx_direct3d11.cpp`: na carga do compilador, `mD3dCompile` vira `CachedD3DCompile` (`<app>/cache/fast3d`, teto
  2048 arquivos). Cobre o `FogVolumeShader` (OPT LEVEL3, ~2,4 s em todo boot com pack, via `PrepareWorldFogLayer`),
  fluxo, partículas, folhagem e os combiners do Fast3D. `WorldPass.cpp` cacheia também os shaders fixos.
  Ativação do KokiriUnboundFull: 2.460 ms → 8 ms quente. Imagem em Kokiri sem diferença visível e log sem erros.
  Backup em `logs/gfx-unify-001/shader-cache-20261114/gfx_direct3d11.cpp.antes`.

### 15/11/2026 07:45 — ponte Policroma V3 (RFC 0035) no host (exe `8FA6E8F1`)

- RFC nova `FOGREMASTER-001-core/rfcs/0035-ponte-policroma-v3-iris.md` (autorizada pelo usuário: "vai mudar o contrato").
  Export `LinkSpan_GetPolicromaBridgeV3`: 16 passes, 16 entradas, 8 saídas (MRT), `shaderModel` 4/5, `LinkSpanIris`
  em b10 (quadro anterior, névoa, ajuste de aspecto), entradas `scene.noise`, `zero`, `one`, `nome#k`,
  `history:nome#k` e `"vertex"` por passe (vertex shader do pack, ligação VS→PS checada por reflexão).
- Arquivos: `PolicromaBridge.h/.cpp`, `PassSource.h`, `PackManifest.h`, `PackGpuTimingsDX11.h`, `WorldPass.cpp`.
  Backups em `logs/gfx-unify-001/policroma-v3-20261115/*.antes`.
- Correções achadas na prova em jogo: a regra `t5..t7` recusava qualquer textura nesses slots que não fosse
  `LinkSpanTemporal*` (agora só pelo nome); o teto de 256 MB dos alvos virou `gDeveloperTools.PackTargetBudget`
  (MB, padrão 512) e o aviso diz quanto foi pedido.
- Prova: KokiriUnboundFull (v2) igual; Complementary Unbound r5.9.3 aplicado em 1920×1009 (capturas em
  `logs/playtest/20261115-074013-f49f7c`). Jogável `C:\GfxUnify\playable` com soh.exe 8FA6E8F1, Policroma 0.7.0 e o
  Complementary selecionado em `shiplua-storage.bin`; backups (exe E04293A5, storage, config, Policroma 0.6.2) em
  `logs/gfx-unify-001/policroma-v3-20261115/playable-antes`. Nada commitado.

### 15/11/2026 11:00 — relógio de render, texturas do pack e sampler s1 (exe `B2F5F766`)

- `LinkSpanIris` cresce para `float4[11]`: vetor 10 = quadros desenhados (mod 720720) e segundos de render
  (mod 3600), que andam também com o jogo pausado; `CheckIrisBuffer` espera 5 variáveis.
- Feature nova da V3 `PolicromaFeaturePackTextures` (RFC 0035): manifesto v3 com `"textures": [{name, file,
  flip?}]` (até 6, arquivo entre os includes), entradas `texture:nome` = códigos -10..-15; o host decodifica o PNG
  com stb_image (RGBA8 imutável, até 2048×2048, `flip` grava de baixo para cima) e liga um sampler `s1` linear com
  repetição em PS e VS, salvo e restaurado como o `s0`. `CheckPassInterface`/`CheckVertexInterface` aceitam
  sampler em `s0..s1`.
- Arquivos: `PolicromaBridge.h/.cpp`, `PassSource.h`, `PackManifest.h`, `WorldPass.cpp`. Backups em
  `logs/gfx-unify-001/policroma-v3-20261115/antes-texturas`. Build: `rebuild_soh.ps1 -Names WorldPass,PolicromaBridge`
  (passar o array por `-Command`, não `-File`). Exes intermediários: D469CBB3 (sem `flip`), B2F5F766 (atual).
- Jogável: soh.exe B2F5F766 + Policroma 0.7.1; exe 8FA6E8F1 e Policroma 0.7.0 em
  `logs/gfx-unify-001/policroma-v3-20261115/playable-antes-071`. Prova em jogo no handoff SHADERPACK-001. Nada commitado.

### 15/11/2026 12:00 — parâmetros do provider ao vivo (exe `4E4481FB`)

- Feature nova da V3 `PolicromaFeatureProviderParameters` (8, RFC 0035): `setParameters(const float*, uint32_t)`
  acrescentado no fim de `PolicromaBridgeV3`; o host guarda até 4 valores em atômicos (não finito vira 0) e os copia
  a cada quadro para o vetor 11 do `LinkSpanIris`, que passa a `float4[12]`. `CheckIrisBuffer` aceita 10, 11 ou 12
  vetores (prefixo), então packs compilados para o B2F5F766 seguem válidos. Os valores sobrevivem a `off` e à troca
  de pack.
- Uso: altura das nuvens do Complementary (`cloudHeight`) pelo menu do Policroma 0.7.2, sem reativar o pack.
- Arquivos: `PolicromaBridge.h/.cpp`, `WorldPass.h`, `WorldPass.cpp`. Backups em
  `logs/gfx-unify-001/policroma-v3-20261115/antes-parametros`.
- Jogável: soh.exe 4E4481FB + Policroma 0.7.2; B2F5F766 e Policroma 0.7.1 em
  `logs/gfx-unify-001/policroma-v3-20261115/playable-antes-072`. Config com `gOpenWindows.Menu` 1 restaurada.
  Prova em jogo no handoff SHADERPACK-001. Nada commitado.
### 20/11/2026 20:30 — feixe da GFX-PBR-001 integrado na árvore do host (exe `E32811B4`)

- O overlay `logs/gfx-pbr-001/fast3d-kokiri-beam-shaft-src` foi copiado para `GFX-UNIFY-001-host`. São 12 arquivos trocados, 4 novos (`FlyCameraInput.h`, `fog_air_profile.h`, `labpbr_kokiri.h` e `FlyCamera.h`) e 4 que já eram idênticos. Não houve merge de 3 vias: nenhum arquivo do host mudou depois de 15/11 11h17, e os overlays são de 16/11 em diante.
- O backup dos arquivos substituídos e os hashes de antes estão em `logs/gfx-pbr-001/integracao-host/` (`backup-host-pre-shaft`, `host-antes.txt`), junto com o script `integrar-beam-shaft.ps1`.
- O build foi feito pelo `build2` com 9 unidades. Entrou a receita nova `rsp/soh_Mouse.rsp`, e o `link.rsp` agora liga `soh/Mouse.obj` no lugar de `base/MOUSE.OBJ`.
- A lib foi refeita a partir do próprio `build2/libultraship.lib`, trocando 4 membros, porque a base `C:\ShaderPackTest\relink` não existe mais. O `soh.symbols` foi gerado pelo `linkspan_symdump` (6.885 símbolos).
- O backup do `build2` de antes da integração está em `integracao-host/backup-build2-pre-shaft` (exe AB556B4E, lib, rsp e objs).
- O jogável de teste é `C:\LinkSpanPlaytest\GfxUnify\playable-feixe`. Ele usa o exe E32811B4, o `soh.o2r` 05A43BD9 do candidato, Policroma 0.7.3-pbr.5, FogreMaster 0.32.0-canopy.3 e o pack `Kokiri-Bruma-e-Sol.zip`. As CVars do feixe são ShaftStrength 300, BeamGain 260, Canopy 175, LabPbr 1, PrevTime 09h11 e FreezeTime.
- O jogável principal `playable` continua com o exe AB556B4E.
- Playtest na sessão `logs/playtest/20261120-202024-d826c0`, em DX11 e MSAA 4×, com 8 passes e câmera (650,104,487) → (1100,172,303).
  - A/B/A de ShaftStrength 300/0/300 no recorte (1050,450)–(1180,540): +9,70 de luminância, com A/A de 0,08.
  - Recortes vizinhos: ±0,4.
  - Saída com código 0.
- Pendências:
  - Regressão com as CVars no padrão contra o exe AB556B4E. O `gfx_dxgi.cpp` mudou o mouse bruto sem CVar, e `FogreKokiriAirPhase` vem com padrão 1.
  - As mudanças dos providers (Policroma pbr.5, FogreMaster canopy.3) ainda não estão nas fontes canônicas.
  - O `soh.o2r` do candidato não foi regenerado a partir da árvore.
  - Nada foi commitado.

### 21/11/2026 12:00 — M02 fechado (A/B 12h×22h na M02b)

- A cor noturna da 0.26.0 foi resolvida pela 0.30.1 (`FogreNight` 55). A/B em `logs/gfx-unify-001/m02-cor-noturna/RESULTADO.md`: 22h com 55 dá Y 0,058 contra 0,107 com 100 (névoa lavada) e 0,039 sem névoa; 12h igual entre 55 e 100 dentro da deriva da névoa. Nenhum código mudou. As menções de "M02 (cor noturna da 0.26.0)" como aberto ficam superadas por esta seção.

## 21/11/2026 16:00 — Upscale da névoa: tolerância 2 padrão na camada linear

- O jogável compõe a névoa pela camada linear (`PSLayerUpscale`, sem MSAA); as CVars do job-50 só valiam no MSAA.
- Variante `PSLayerUpscaleTuned` (macro `FOG_LAYER_TUNED`) compilada à parte; bytecode padrão sem mudança (fxc).
- Heatmap da camada: o custo é o fallback March exato na faixa rasante da água (heatmap, que pula o March, = 0,19 ms).
- A/B no mesmo quadro (`FogUpscaleHeatmap 2`): diferença só na faixa rasante, 0,6% da tela > 8/255, sem artefato no zoom.
- Padrão novo: `gDeveloperTools.FogLayerUpscaleTolerance` = 2 (0 volta ao caminho antigo).
  Kokiri rasante: upscale 1,77 → 1,03 ms; névoa total 3,77 → 3,28 ms (−13%).
- Exe E658F1A3 em `logs\fogremaster-001\upscale-custo\exe-E658F1A3\`, soak de 15 min plano (0,40 MiB/rodada, 30 rodadas), pronto para promover;
  `playable-feixe` segue no EBE324E4. Detalhes em `logs\fogremaster-001\upscale-custo\ANALISE.md`.

## 22/11/2026 01:10 — Exe F42B78C3 promovido no `playable-feixe` (correções do console e do randomizer)

- **Instalado:** `playable-feixe` com soh.exe **F42B78C3** e Policroma **0.7.6**. Storage com `iris.cloud_height` 3000; o `fog_divisor` ausente vale o padrão novo, 32.
  - Backups: `logs\fogremaster-001\upscale-custo\exe-EBE324E4` (o exe anterior) e `logs\policroma-001\instalacao-076-bak` (0.7.3 e o storage antigo).
- **O que o exe traz, além do E658F1A3 (tolerância 2 na camada linear da névoa):**
  - `OTRGlobals.cpp`: os wrappers `Randomizer_*` toleram o contexto nulo, como rede de segurança.
  - Causa raiz do crash de 21/11 (`SetSpoilerLoaded` com `this` nulo): `shiplua_open_file` e `shiplua_goto_file_select` rodavam na thread de rede do Sail.
    - Agora os dois só gravam um pedido atômico.
    - `RunPendingFileRequest` (`ShipLuaBootstrap.cpp:~606`) executa o pedido na thread do jogo e só abre o arquivo se `GameState::main == FileChoose_Main`.
  - `SaveManager.cpp` (`Save_LoadFile`): o Context novo é criado numa local e só depois troca o `gRandoContext`, então não há mais janela nula.
  - `SeedContext.cpp`: `CreateInstance` sempre cria uma instância nova.
  - Backups em `logs\gfx-pbr-001\integracao-host\backup-pre-rando-null` e `backup-pre-console-thread`. O `link.rsp` agora aponta para `soh/ShipLuaBootstrap.obj` e `soh/SeedContext.obj` (backup em `link.rsp.bak-console-thread`).
- **Validação:**
  - Soak de 15 min do **9EBBA169** (névoa + guarda de nulo): 29 rodadas, 0,47 MiB por rodada, plano.
  - O F42B78C3 não passou por soak. Teve só um boot com `open_file` fora de hora seguido de `goto` e `open_file` a 3 quadros de distância: entrou em Kokiri sem crash e com o Policroma 0.7.6 carregado.
- **Policroma:**
  - 0.7.6 = padrão divisor 32. A diferença no composite1 do harness era só `--ground-y` 600 contra 0, não regressão (`logs\policroma-001\harness-composite1`).
  - Medição offline do ponto de 50% (`nevoa-complementary\ponto-50`): o divisor 32 acerta Hyrule Field e Kakariko (+0,5%); o Kokiri pede ~21.
  - Plano do k automático em `nevoa-complementary\k-auto\PLANO.md`. A fase 1 (0.7.7, `fog_divisor=0`) estava em implementação por um worker no fim desta rodada.
- **Disco:** C: liberou 5 GB (staging do Codex, apagado com o OK do usuário).

## 22/11/2026 05:40 — Soak do F42B78C3 e rampa da névoa no host (DD297FC1)

- **Soak do F42B78C3** (exe instalado no `playable-feixe`): 15 min com todos os mods, 30 rodadas, 0,20 MiB por rodada (1.158 → 1.169 MiB). Passou. Saída em `logs\fogremaster-001\soak-m35\run-F42B78C3.out`.
- **Exe DD297FC1** (não instalado; arquivado em `logs\fogremaster-001\upscale-custo\exe-DD297FC1`): é o F42B78C3 mais a fase 2 do k automático do Policroma.
  - O host escreve em `PolicromaIrisClock.zw` (b10) a rampa da névoa nativa em u (0..1000), suavizada com constante de 0,5 s, e anuncia com o bit `PolicromaFeatureFogRamp = 16`.
  - Arquivos: `WorldPass.cpp:113-157`, `:387`, `:428`, `:599`, `:1035` e `:1375`; `PolicromaBridge.h:91` e `.cpp:176`.
  - Contrato: `{0,0}` = sem rampa; `{0, 0,0001}` = névoa total (`fogNear < 0`, correção minha depois da revisão); `{1000,1000}` = sem névoa.
  - Backup em `logs\gfx-pbr-001\integracao-host\backup-pre-fogramp`. A revisão (job-68) liberou o link.
  - Limitação conhecida: o compose sem câmera salta a suavização.
- **Leitores do contexto do randomizer:** menus e trackers rodam na thread do jogo, então não correm com a troca do `Save_LoadFile`. Sobra uma corrida rara no `randoThread` (`randomizer.cpp:965`), se o save for carregado durante a geração da semente. Não corrigi porque é código do SoH original.
- **Decisões pendentes do usuário:** `logs\gfx-unify-001\DECISOES-PENDENTES.md`.
- **22/11 06:40, soak do DD297FC1 com o Policroma 0.7.8 em modo automático:** 29 rodadas, 1,05 MiB por rodada (1.260 → 1.268 MiB).
  - A inclinação ficou acima dos 0,2–0,47 do F42B78C3 e do 9EBBA169, mas muito abaixo dos ~6 MiB do build que vazava (978FAA3F).
  - Repetir antes de promover o exe.
  - O `playable-feixe` foi restaurado para F42B78C3 + Policroma 0.7.6 + storage original.
- **Fadas de Kokiri sem luz colorida (pedido do usuário):** a causa é que só a Navi chama `EnElf_UpdateLights`. As outras fadas ficam com raio 0 e a luz parada no ponto de spawn (`z_en_elf.c:334-340` e `:679-696`; `z_lights.c:134`).
  - Correção proposta: no host, `LinkSpan_FairyLights` (`OotNativeHooksGame.cpp:243`) grava a posição do ator nas duas luzes antes do dispatch.
  - No mod Fairy-Light, dar raio às fadas que não são a Navi.
  - Ainda não aplicado.
- **22/11 11:00, luz colorida em todas as fadas (pedido do usuário):** aplicado.
  - Host: `LinkSpan_FairyLights` (`OotNativeHooksGame.cpp`) grava `actor->world.pos` nas duas luzes das fadas que não são a Navi antes do dispatch. Backup em `logs\gfx-pbr-001\integracao-host\backup-pre-fadas`.
  - Mod Fairy Light Color 0.2.0: raio 100 no `glow` das fadas que não são a Navi, raio 0 quando a aura apaga, raio 0 e branco quando o mod está desligado. Pacote FFBBA601…; backup da 0.1.0 em `logs\gfx-unify-001\backup-fairy-light-010`.
  - O exe 7824240E tem a rampa da névoa, a luz do céu e as fadas. Soak 30 rodadas, 0,46 MiB/rodada: limpo.
  - Prova em jogo em Kokiri à noite (`lit=2640`). Capturas em `logs\gfx-unify-001\fadas-kokiri`.
  - Revisão (job-77) sem bloqueio. Ressalvas:
    - com o WW-Style carregado, cada fada fica com duas luzes e o resultado depende da ordem dos hooks;
    - as fadas disputam as 8 vagas de luz do pack (`WorldPass.cpp:274`);
    - as fadas passam a contar na névoa rápida.
  - Falta provar o modo desligado: `shiplua_call ... toggle off` descarregou o mod em vez de alternar.
- **22/11 12:00, decisões e medidas.** As decisões foram delegadas pelo usuário; estão em `logs\gfx-unify-001\DECISOES-PENDENTES.md`.
  - LabPBR: teto passa a 1024 MiB (`gfx_direct3d11.cpp:140`).
  - Fairy Light Color 0.2.1: não acende a luz extra quando o WW-Style (Other Fairy Light Casting) já acende a fada. Provado em jogo.
  - Luz do céu:
    - Os exteriores davam −3% por causa da barra de título nas capturas; a cena é idêntica.
    - Os interiores escurecem só −3 a −5%.
    - O Market estava errado e foi corrigido no host (B222FD85: skyboxes 4/9/10 abertos).
    - O host tem log `Policroma céu:` na mudança de cena.
  - Vazamento do modo automático:
    - Com o exe 78C506B4, Policroma 0.7.9 e o Complementary, a névoa auto + céu auto deu 1,18 MiB/rodada.
    - O controle com divisor 32 e céu 240 deu 0,24, plano.
    - O código não mostra a causa (job-81: sem recompilação, cache ou alocação por quadro); suspeita de driver.
    - Por isso o Policroma 0.8.0 (k auto como padrão, `logs\policroma-001\Policroma-0.8.0.shipmod` 63dbfac9…) fica pronto, mas não instalado, até isolar o vazamento.
    - Próximo passo: soak com divisor fixo variando por cena, ou contadores de `Create*` mais VMMap.
  - O `playable-feixe` está com o exe B222FD85, o Policroma 0.7.6 e o Fairy Light Color 0.2.1.
- **22/11 12:35, isolamento do vazamento.**
  - Soak com B222FD85, Policroma 0.7.9 e Complementary, divisor fixo em 8 e céu 240: -0,007 MiB/rodada, plano.
  - Com divisor 32 também ficou plano. Um k alto e constante não vaza; o crescimento (~1,1 MiB/rodada, em degraus) aparece só com `fog_divisor=0` (auto), em que o k muda por cena e a rampa do host desliza.
  - Próximo passo: contadores de `Create*` e private bytes por rodada no host, VMMap ou UMDH no degrau, e o mesmo soak auto no WARP para provar se é o driver.
  - O `playable-feixe` foi restaurado (Policroma 0.7.6, storage original, exe B222FD85).
- **22/11 13:00, commits e PRs autorizados pelo usuário ("autorizo").** Nada foi mergeado.
  - libultraship#3: `agent/GFX-UNIFY-001` → `agent/OOT-UPSTREAM-001-linkspan-extensions`, 4 commits, topo 1c4a267e.
  - Shipwright#41: `agent/GFX-UNIFY-001-host` → `agent/OOT-UPSTREAM-001-78dc6d970-integration`, 9 commits, topo 822dd4ec8.
    - 5 commits novos por assunto: console/randomizer, fadas, mouse, água, Policroma/LabPBR/sombras/timings.
  - link-span-examples#7: `agent/SHADERPACK-001-policroma` → `main`, com Policroma 0.7.9 (042cb80) e Fairy Light Color 0.2.1 (66669c2).
    - A fonte do Fairy Light Color foi copiada de `logs\gfx-unify-001\unified\mods`.
  - A fonte do Policroma 0.8.0 (k auto como padrão) fica fora do commit, na árvore e em `logs\policroma-001\fonte-080`, até o vazamento do modo auto ser resolvido.
  - Formatação: o CI do fork está suspenso e o clang-format 14 não rodou; o local é o 19.
- **22/11 14:30, LeakProbe** (exe 5973CBB4, CVar `gDeveloperTools.LeakProbe`, uma linha `LeakProbe:` por troca de cena; não commitado).
  - Névoa auto + céu 240: 0,34 MiB/rodada, plano.
  - Névoa auto + céu auto (a config que dava 1,18): 0,59 MiB/rodada.
    - Plano em 1330–1340 até as 2 últimas rodadas, depois um salto para 1373.
    - O salto coincide com o heap do processo subindo de 599 para 626 MiB (`HeapSummary`).
    - Os contadores D3D seguem a mesma cadência das rodadas planas: tex +~94/troca, states +~1300/troca e ps/vs/rtv constantes.
  - Conclusão:
    - Não há vazamento contínuo ligado ao modo auto.
    - Há degraus esporádicos do heap do processo (CRT/new), não do driver. Apareceram em 3 de 4 soaks auto e em 0 de 3 com k fixo.
    - Amostra pequena: a ligação com o auto não está provada nem descartada.
  - Próximo passo: UMDH (gflags +ust) com snapshots antes e depois de um degrau, para ver a pilha da alocação.
  - O Policroma 0.8.0 continua segurado.
  - Linhas em `logs\fogremaster-001\soak-m35\leakprobe-lines.txt` e `leakprobe2-lines.txt`.
- **22/11 14:50, `shiplua_fire_hotkey` na thread do jogo** (commit 0892a263d no PR Shipwright#41; exe F97F2703).
  - O pedido entra em fila e é drenado em `LinkSpan_ApplyPendingSettings`.
  - Prova: `shiplua_fire_hotkey linkspan.fairy_light_color fairy_light_color_toggle` → log "callback executado na thread do jogo" e `enabled=0`; as fadas voltam ao vanilla. Capturas `fadas-kokiri\fadas-021-toggle-*.png`.
  - O LeakProbe segue não commitado na árvore (`WorldPass.cpp`, libultraship `gfx_direct3d11.cpp` e `gfx_leak_probe.h`). Backup pré-probe em `backup-pre-leakprobe`.
  - O `playable-feixe` voltou ao exe B222FD85.
- **22/11 17:00, pilha das alocações grandes** (exe FF843A2E em `logs/fogremaster-001/upscale-custo/exe-FF843A2E`; nada commitado).
  - Base do build2 refeita: o `C:\ShaderPackTest\relink` sumiu, e o libultraship inteiro foi recompilado no D: (`logs/fogremaster-001/soak-m35/build-lus-d.cmd`, saída em `GFX-UNIFY-001-host/x64/Release`). O `build2/lib.rsp` aponta para ela (backup em `lib.rsp.bak-shaderpacktest`).
  - Sonda `gfx_heap_stack_probe.h`:
    - `LUS_LEAKPROBE_STACKS=1` (opcional `_MIN_KB`, `_INTERVAL_SEC`) grava `leakprobe-stacks.csv` ao lado do exe. A pilha se traduz com `resolve_stacks.py --pdb`.
    - O 1º build (FBBB60A9) caía no boot: um `thread_local` no hook do heap era lido antes de a TLS da thread nova existir. Trocado por um slot de `TlsAlloc`.
  - Soak 15 min, névoa e céu automáticos: 0,52 MiB/rodada, de 1304 a 1332 MiB, **sem o degrau** desta vez.
    - As alocações ≥256 KiB vivas ficaram planas, em ~132 MiB. A maior subida foi de 0,48 MiB, no compilador de shader da NVIDIA (nvgpucomp64).
    - 2,17 M operações não entraram por disputa de lock (`live_complete=0`).
  - Limite de fadas aplicado no `WorldPass.cpp` + `FairyLightCap.h` (CVar `gShaderPack.FairyLightCap`, 0 = desligado). Revisado e com o bug da reserva de sombra corrigido. Ainda não foi testado em jogo.
- **22/11 18:00, interiores e fadas** (exe F273DDC0 em `logs/fogremaster-001/upscale-custo/exe-F273DDC0`; nada commitado).
  - Soaks com a sonda (FF843A2E), névoa e céu automáticos: dois limpos, com 0,52 e 0,61 MiB/rodada e sem degrau. As
    alocações ≥256 KiB vivas ficaram planas; o resíduo é do driver da NVIDIA.
    - Hipótese: o degrau vinha do build incremental inconsistente, porque o libultraship agora foi recompilado inteiro.
      Ainda não está provado.
  - Interior com céu automático:
    - `gShaderPack.IndoorSceneScale` (padrão 0,75) multiplica a saída final do pack em cena fechada, suavizado pela
      abertura do b10.
    - Medido em `matriz-ambiente.json`: −24% na casa do Link, na Deku Tree e na gruta; Kokiri idêntico.
    - `gShaderPack.IndoorAmbientScale` (padrão 1) escala só a luz ambiente nativa (`z_lights.c`) e afeta só atores.
  - A matriz das fadas não serviu: a câmera da lagoa não enquadra as fadas dos Kokiri.
  - Próximo: a névoa por Stable Fluids + stir (`logs/gfx-unify-001/fog-stable-fluids/PLANO.md`).

## 22/11 18:20 — Névoa Stable Fluids + stir (FogreMaster 0.33.0), primeira versão
- Host (sem commit): grade fina até 128x128 (emenda RFC 0034). `LINKSPAN_OOT_FOG_DETAIL_MAX_SIDE 128` em oot_fog.h;
  células num canal novo `libultraship/include/fast/fog_detail.h` (`gFastFogDetailCells`), sem mudar o layout de
  FastFogVolume; backend D3D11 com textura de detalhe 128 e shader `/128.0`. Exe 6EC9DB24 em
  logs/gfx-unify-001/fog-0330-pkg/exe-6EC9DB24. Backups em logs/fogremaster-001/backup-leakprobe-stacks/*.pre-detail128.
- Mod: `fog_stable.{h,cpp}` (worker job-89: MAC, SOR com warm start, MacCormack limitado, confinamento de vorticidade,
  curl-noise; stir só por força), testes verdes. Custo por step: 4,3 ms (N=128) e 2,4 ms (N=96), acima da meta de 2 ms;
  a integração usa N=96 com 10 u por célula (janela de 960 u em volta do Link). Struct renomeada para
  StableProjectionStats (colidia com fog_field.h).
- provider.cpp: stir do corpo (displaceBody) e da lâmina (attackQuad, 4 subsegmentos); recenter e step por tick;
  a grade fina enviada passa a ser o fluido (máscara de abertura da grade de 25). CVars gDeveloperTools.FogreStable
  (0 desliga), FogreStableVorticity/Recovery/Damping/Stir/Curl. Backup em logs/gfx-unify-001/fog-stable-fluids/backup.
- Pacote 0.33.0: 90552CD4 em logs/gfx-unify-001/fog-0330-pkg. Em jogo: o host aceitou "fog detail grid 96x96"
  e a névoa aparece, sem crash. O stir NÃO foi provado: o B com a câmera livre do MCP não gerou quads (quads=0).
  O jogável playable-feixe foi restaurado (B222FD85 + 0.32.1).
- Próximo: provar o golpe com a câmera normal (ou o roteiro de golpe usado na 0.29) e capturar 0/1/3 s;
  baixar o custo (multigrid ou menos iterações); contador do fluido no log do main.lua.

## 22/11 18:55 — FogreMaster 0.33.2: stir provado em jogo
- 0.33.1: a espada do Link (caminho meleeWeaponInfo, não o colAT) e o pouso (stirRadial) agora empurram o fluido;
  estatística nova `fluid=stirs,us,us_pico,vmax,vort x10` no log.
- 0.33.2 (D1031854): repouso com fiapos fixos no mundo (fbm de valor, CVars FogreStableWisps 110 / FogreStableWispScale 140)
  — densidade uniforme transportada não aparece; repouso e paredes relidos do campo largo a cada 0,5 s; densidade
  semeada no reset; recovery padrão 0,08/s.
- Prova (sessão logs/playtest/20261122-184722-1924b8, capturas fog0332-fiapos-*): golpes em (30,0,480) abrem um
  bolsão com borda em redemoinho em 1 s, a névoa volta em ~4 s. Log: cuts=2, fluid vmax ~150-160 u/s, vort ~20 1/s.
- Custo em jogo: step 2,5-3,2 ms, pico ~7 ms (N=96). Próximo: multigrid/menos iterações, e calibrar contraste.
- Armadilha do MCP: golpe só sai com a câmera normal; enfileirar o B (wait=false) e depois pôr a câmera livre.
- Jogável restaurado (B222FD85 + 0.32.1). Pacotes e exe 6EC9DB24 em logs/gfx-unify-001/fog-0330-pkg.

## 22/11 20:30 — FogreMaster 0.33.3/0.33.4: custo e fiapos
- Solver otimizado (worker job-90; backup em logs/gfx-unify-001/fog-stable-fluids/backup/pre-opt): máscaras de face
  pré-calculadas, SOR sem lambdas, advecção com caminho rápido. Bench N=96: 2,43 → ~1,04 ms (p99 ~1,3);
  N=128: 4,28 → ~1,85 ms. Divergência e testes idênticos. Em jogo (0.33.3): step 1,48 ms, pico 2,2 ms.
- 0.33.4 (520FC53D): fiapos com 2 oitavas largas e escala padrão 180 u (a oitava de 28 u gerava linhas).
  Ainda há linhas finas "amassadas" na névoa densa — suspeita: textura de detalhe/flow map do shader do host
  (fog_volume_shader.h), não o ruído do mod. Investigar A/B com FogreStable 0.
- Armadilha: nas sessões 0.33.3/0.33.4 os golpes pelo MCP não registraram (cuts=0) mesmo com a ordem certa; na
  0.33.2 registraram. Prova do stir continua sendo a da 0.33.2.
- Armadilha: Set-Content -Encoding UTF8 (PS 5.1) põe BOM no manifest.toml.in; usar Python/sed.
- Próximo: A/B das linhas, N=128 a 7,5 u (cabe em ~1,9 ms), calibrar contraste; nada commitado.
- Jogável restaurado (B222FD85 + 0.32.1).

## 22/11 20:45 — linhas da névoa, grade escolhível, docs
- A/B (sessões 20261122-202750 / -202838): FogreStable 0 = sem linhas; FogreStable 1 + FogreStableCurl 0 = sem linhas.
  Causa: curl-noise + flow map do host. 0.33.5 com curl padrão 0.
- Codex job-91: o flow map do shader desloca até 120 u (12 células finas) — fog_volume_shader.h:338. Patch genérico
  (limita o warp a 1/4 de célula por ciclo) em logs/gfx-unify-001/fog-stable-fluids/flowmap-proposta.{patch,md},
  NÃO aplicado; precisa de rebuild do DX11 + lib + link e A/B.
- Codex job-94: provider.cpp com CVars FogreStableSide (64/96/128, padrão 96) e FogreStableCell (décimos de u,
  padrão 100), reset ao mudar; compilado limpo. Pacote 0.33.5 refeito (inclui isso).
- Claude job-92 (logs/.../golpes-mcp.md): B de 3 quadros só saca; receita [{B,20},{40},{B,2},{24}]x3, câmera livre só
  com a fila vazia (não testada).
- Claude job-93 (logs/.../fog-stable-fluids/docs): rascunho da emenda RFC 0034 (en) + tabela de CVars (en/pt-BR).
  Lacuna: host antigo recusa submit_flow inteiro com detalhe >32 e o mod não cai para 32 — precisa de bit de capacidade.
- Comentário velho em provider.cpp:85 (recovery 15, o código usa 8) — corrigir.

## 22/11 20:55 — host 93921E8B + FogreMaster 0.33.6 (303F360C): flow map limitado, bit WIDE, receita de golpe
- Host (sem commit): oot_fog.h `LINKSPAN_OOT_FOG_FLOW_DETAIL_WIDE 2048u` anunciado em features (OotNativeViewGame.cpp);
  fog_volume_shader.h limita o warp do flow map da grade fina a 1/4 de célula por ciclo (Codex job-95; backup
  .pre-flowmap ao lado). lib anterior em fog-0330-pkg/libultraship.lib.bak-detail128; exe em fog-0330-pkg/exe-93921E8B.
- Mod 0.33.6: FogreStableSide/FogreStableCell; sem o bit WIDE o fluido não roda e o detalhe fica no de 25 (stats `wide=`).
- Prova (sessão 20261122-205207-8866bd): com FogreStableCurl 12 a névoa NÃO craquela mais; wide=1; shader compilou.
- Receita de golpe pelo MCP (job-92) CONFIRMADA: câmera normal, input wait=true
  [{40},{B,20},{40},{B,2},{24},{B,2},{24},{B,2},{6}] → cuts=14, spins=1; câmera livre só depois.
- RFC 0034: Emenda 1 escrita em FOGREMASTER-001-core/rfcs/0034-grade-fina-da-nevoa.md (sem commit; backup em
  logs/.../fog-stable-fluids/docs/backup). CVars documentadas em logs/.../fog-stable-fluids/docs.
- Obs.: log mostra "fog grid shift (0,-1)/(0,1)" alternando com o Link parado perto de (30,480) — verificar histerese.
- Jogável restaurado (B222FD85 + 0.32.1).

## 22/11 21:20 — parada do Claude em ~89% (pedido "até 90%")
- job-99 (Codex): jitter da grade larga em Kokiri = lround sem histerese em followVillage (provider.cpp:681);
  histerese de 1/8 de célula além do meio passo, teste isolado follow_hysteresis_test.cpp (999→0 deslocamentos com
  deriva ±4 u). Mod compila limpo (build-0337); falta empacotar (0.33.7) e conferir no log que o "grid shift" parou.
- job-101 (Codex): FOGREMASTER-001-core/rfcs/0034-grade-fina-da-nevoa.en.md criado (com a Emenda 1).
- AINDA RODANDO ao parar: job-100 (Codex, otimização N=128 em fog_stable.*, meta 1,3 ms) e job-102 (Codex, matriz
  A/B da névoa em logs/policroma-001/matriz: matriz-nevoa.json / run_nevoa_ab.py / README-nevoa.md). Coletar com
  alethe_check; recompilar e rodar fog_stable_tests depois do job-100 antes de empacotar.

## 22/11 21:25 — matriz A/B da névoa (0.33.7 CB004360 + host 93921E8B)
- job-100 (Codex): solver SSE2 + red-black contíguo; bench N=96 0,49 ms, N=128 ~0,87 ms (p99 instável até 4,3).
- job-102 (Codex): logs/policroma-001/matriz/run_nevoa_ab.py + matriz-nevoa.json (agora apontando 0.33.7) + README-nevoa.md.
- Rodada out-nevoa-20261122-211741-2f2e8c: 4 linhas restauradas, cuts=14 em todas, wide=1.
  a stable0 | b curl0: 1,92 ms (pico 2,9) | c curl12: 1,78 (3,5) | d side128 cell 7,5 u: 2,12 (4,4). Em jogo o step é
  ~4x o bench (contenção da thread do jogo). Visual de d: liso, sem craquelado.
- Rodando ao parar: job-103 revisão host, job-104 revisão mod, job-105 plano de commits (relatórios em
  logs/gfx-unify-001/fog-stable-fluids/), job-106 picos de p99 (fog_stable.*; apagar _codex_build depois).

## 22/11 21:45 — rodada de revisão fechada (todos os workers liberados)
- Relatórios em logs/gfx-unify-001/fog-stable-fluids/: revisao-host.md (1 regressão no snapshot/replay + 2 pré-existentes),
  revisao-mod.md (6 médios + 1 baixo), plano-commits.md (4 commits, exclui backups/LeakProbe), custo-em-jogo.md.
- job-106: fog_stable.* com curl fatiado, zero alocação, recenter por linha, FTZ/DAZ no step; testes ok; p99 N=128
  ≤1,6 ms só em 2/5 execuções. AINDA NÃO compilado no mod (0.33.7 é anterior a isso). _codex_build ficou na pasta.
- job-107: causa provável do custo em jogo ~4x: sólidos (allFluid_=false) desligam os caminhos SSE; setParams todo tick
  invalida o curl; setSolid a cada 0,5 s suja a topologia dentro do cronômetro. Correções propostas, não aplicadas.
- job-108: métrica de craquelado (analise/ na pasta da matriz) — b/c/d sem craquelado antes do golpe (alta confiança).

## 23/11 02:40 — rodada agendada: host 4DF700A2, FogreMaster 0.33.8, Policroma 0.7.10, pacotão (sem NEI)
- Host 4DF700A2: libultraship (interpreter + gfx_direct3d11) + OotNativeViewGame recompilados com as correções do job-111
  (snapshot do detalhe no ticket, histórico só com translação inteira, detalhe sem principal = INVALID_ARGUMENT).
  lib anterior: build2/libultraship.lib.bak-review. Exe e pdb arquivados em fog-0330-pkg/exe-4DF700A2. MinHook para cl:
  D:\lst33\rc11\20261031-rc11-ea5defb1-i\host-build\_deps\linkspan_minhook-src\include. HLSL: 10 variantes ok com fxc (job-109).
- FogreMaster 0.33.8 (7CB1E2E2): SSE com sólidos, setParams/setSolid sem invalidação à toa (job-109), 7 achados da
  revisão (job-110), stats `solids=` e `curl=`. Bench do cenário de jogo: N=96 0,65 ms, N=128 1,18 ms (meta 1,1 não atingida).
- Matriz out-nevoa-20261123-015904-6b1c40, passo médio (pico):
  - curl0/96: 890 us (2669);
  - curl12: 1471 us (4531);
  - side128: 1199 us (5603).
  Antes: curl0/96 1924 us.
  Padrões mantidos: Side 96, Curl 0, porque só essa combinação cumpre a meta de 1200 us com folga e o curl 12 não traz ganho visual medido.
- Policroma 0.7.10 (logs/policroma-001/pkg-0710, F99C8EA2):
  - 0.7.9 + `policroma_toggle` só no Lua (job-113/117);
  - prova visual pendente;
  - o "toggle off descarrega" do handoff era da seção do Fairy Light Color; sem causa achada.
- UMDH (job-112): roteiro e scripts em logs/policroma-001/umdh. gflags e umdh NÃO instalados (Debugging Tools do Windows SDK).
  Hipóteses: WorldPass.cpp:1499, :917; provider.cpp:179 / PolicromaBridge.cpp:55.
- Soak do fluido: script pronto (logs/gfx-unify-001/fog-stable-fluids/soak, dry-run ok, job-114), ainda NÃO rodado.
- Fonte canônica (job-115): patch em fog-stable-fluids/canonica (FOGREMASTER-001, agent/FOGREMASTER-001 372662f1;
  os arquivos canônicos estão untracked). apply --check ok. Patch gerado da 0.33.7, sem as mudanças da 0.33.8.
- NEI BLOQUEADO (job-116, logs/gfx-unify-001/nei-pacotao/RELATORIO.md):
  - o build2 linka a base sem informação privada de debug: symdump dá 7.183 entradas contra 60.252 do doador;
  - 1.248 de 1.704 imports do NEI não resolvem.
  - Caminho: refazer a base do build2 com /Z7 (no D:, porque o C: tem 4,3 GB livres), pelo menos para os
    hookable sources, relinkar, rodar o symdump e compilar o NEI (25 erros de extração a resolver).
- Pacotão: C:\LinkSpanPlaytest\Pacotao-Fog-Policroma-NEI (LEIA-ME.md).
  - Boot ok às 02:35: 4 mods carregados, wide=1, sem erro no log.
  - Config entregue com Menu 1.
- Estimativas: FogreMaster ~88%, Policroma ~87%.
- Nada commitado.

## 23/11 06:50 — soak de memória (30 rodadas, exe 4DF700A2, FogreMaster 0.33.8, Policroma 0.7.6 com divisor fixo)
- Fluido ligado (out-20261123-060736-fb491a): +2,98 MiB/rodada, degraus de até 42,5 MiB (r10).
- Fluido desligado (out-20261123-062818-5ca508): +1,06 MiB/rodada, degraus de 23–30 MiB (r12, r14, r22).
- Conclusão: os degraus do heap existem sem fluido e sem o Policroma automático; a causa é comum ao processo ou à troca de cena.
  O fluido acrescenta ~1,9 MiB/rodada (ruidoso; investigar alocação por recenter/reset do fluido na troca de cena).
- Script do soak: rodada sem linha 'active' nova deixou de ser erro; acrescentada a opção --stable 0|1.
- job-119: patch canônico da 0.33.8 em fog-stable-fluids/canonica (apply --check ok).
- Rodando: job-118 (NEI /Z7), job-120 (solver N=128), job-122 (heap, reorientado para o host), job-123 (prova do toggle). Na fila: job-121.

## 23/11 tarde e 26/11 — consolidação local
- **Policroma 0.8.1** (`0F0D1098`, ABI 1.4 = 0.8.0 névoa automática padrão + 0.7.10 `policroma_toggle`; 12/12 testes Lua):
  - Toggle provado visualmente em jogo (`logs/gfx-unify-001/features-codex/toggle-playtest/out-20261123-121136-826aa7`, exe `4DF700A2`): A→B→C com `mad_AB=33,02`, `mad_AC=0,24`, `AC/AB=0,0073`, `sem_unload=true` (`carregamentos=1, ativacoes=2, desligamentos=1`).
  - Névoa automática Iris provada em jogo (`features-codex/policroma/iris-smoke/out-1e4f17b858`, exe `E13EDEF0`, Complementary r5.9.3, Kokiri): chave ausente → `fogScale=0`; manual 32 → `fogScale=0,03125` (`ramp 994..1000`).
- **NEI 0.3.26** (build diagnóstico local `0F03C533`): recompilando `z_player_lib.c`, `z_lights.c` e `z_en_wood02.c` com `/Z7 /Ob0` sobre 1.161 objetos do RC11 obteve 62.022 símbolos PDB e 1.704/1.704 imports resolvidos; 7/7 CTests + 1.912 assets OoT. Convivência provada em jogo (`features-codex/nei/nei-playtest/out-20261123-234815` e `jogavel-nei-temporario`) com os 5 mods (`FogreMaster 0.33.8`, `NEI 0.3.26`, `Policroma 0.8.1`, `Fairy Light Color 0.2.1`, `Vegetation 0.9.12`), `host: 315/315 desvios`, `kaleido: ativo (3 desvios)`, 27 itens concedidos (`ocupados fora da vanilla=23`). **Em aberto**: 3 símbolos do gate público (`gBuildVersion`, `gGitBranch`, `gGitCommitHash` ausentes em `soh.symbols` pelo `/Z7` em `build.c`), build canônico CMake `/Z7` e teste de uso dos itens + save/reload.
- **Soak instrumentado de 75 rodadas** (`logs/gfx-unify-001/heap-soak-codex/RESULTADO.md`, `logs/policroma-001/heap-fix/RELATORIO.md`, exes `C5D7B19F`/`E13EDEF0`, `PolicromaHeapProbe=1`): `ResourceManager`, vetores de sombra, `WorldPass` e contadores nominais D3D de névoa permaneceram planos após warmup; na Run C r13 private bytes saltaram `+63,70 MiB` enquanto heaps do Windows alocaram `+0,86 MiB` e committed `-1,20 MiB`. Heaps do processo Windows, `ResourceManager` e `WorldPass` descartados como origem; crescimento é externo/virtual/driver D3D11 (com delta adicional ~`+0,49 MiB/rodada` com fluido ligado). Investigação segue aberta.
- **M06 oclusão de luz local na névoa** (`features-codex/fog-local-light/`, `fog-playtest-v2/`): protótipo DX11 isolado (`927CE0C6` / diagnóstico `95559869`), teste WARP + 12 variantes FXC aprovados; prova em jogo no pedestal do Graveyard (`pedestal-slot-1-20261123-232241`) registrou `bake hits=787/864` e `draw enabled=0 -> enabled=1 probe=true msaa=4`. Prova visual A/B por pixel e integração ao host canônico seguem abertas.
- **Commits locais consolidados em 26/11 (apenas git local, sem push; todos verificados sem LeakProbe/`.serena/`/backups/binários)**:
  - `GFX-UNIFY-001-host\libultraship` (`agent/GFX-UNIFY-001`): `192a039b934192340da657273105c7060671e738` — `fix(nevoa): suporta detalhe 128, snapshot por ticket e limite do flow map`.
  - `GFX-UNIFY-001-host` (`agent/GFX-UNIFY-001-host`): `64b4c4cb91eab5efeaeae82b05a99e46b7065931` (`feat(nevoa): integra grade fina 128, valida grade principal e atualiza libultraship`, gitlink `192a039b`), `bee36d6a7fa678b05f3c5338e162886d07b17cb2` (`fix(policroma): ajusta luz ambiente e ganho de interiores`), `2bedcd30821f3184ae234dac8703a676f41ebcb2` (`feat(policroma): limita luzes de fadas preservando a Navi`).
  - `POLICROMA-001-examples` (`agent/SHADERPACK-001-policroma`): `30d10d4d3d9fe0a51ed83621865b7de4a20e1954` (Policroma 0.8.0), `cb95e867de0409fb2422440e703466081bef5947` (docs Fairy Light Color 0.2.1), `ae06e6ae60187615eb266db10e3b928d4d48f064` (Policroma 0.8.1).
  - `FOGREMASTER-001` (`agent/FOGREMASTER-001`): `d3264a5554a6e3bd788c47a8be4a209a5b4772ba` (FogreMaster 0.33.8, 15/15 arquivos conferidos contra `canonica/`, 4/4 CTest funcionais).
  - `GFX-PBR-001-examples` (`agent/GFX-PBR-001-labpbr`): `98ffa4dacffdb780d99d0d6a81af309dd4605aea` (`labpbr-pilot`), `b9183eaeb40398bdc5cfa6b36a2d6263b187ad16` (`kokiri-distance-haze`), `f4612a2db7ebe8ba58bc3b29ceff420529caaa15` (`kokiri-volume-sun`).

## 26/11 noite–27/11 madrugada — fechamento M02 (Pacotão Clean M02 + port local)

- **Commits locais consolidados (GIT LOCAL APENAS, sem `push`/`fetch`/`pull`/`gh`; todos verificados sem `LeakProbe`/`.serena/`/backups e com `LeakProbe` preservado unstaged nas worktrees do host):**
  - `GFX-UNIFY-001-host\libultraship` (`agent/GFX-UNIFY-001`): `5ea629fdf78710c2d969dc1adf9926f91cf71aee` — `fix(dx11): pré-aquece shaders de névoa MSAA em background e protege cache de disco`.
  - `GFX-UNIFY-001-host\extern\ship-lua` (`agent/GFX-UNIFY-001-ship-lua`): `581652d3278accc374192e0276f763e33d08d047` — `fix(validator): garante dependencia package_examples e diagnostico path does not exist`.
  - `FOGREMASTER-001-core` (`agent/FOGREMASTER-001-plan`): `15bc5be250b90c173c9bd940dbe43d7df4ea52f4` — `fix(validator): garante dependencia package_examples e diagnostico path does not exist`.
  - `GFX-UNIFY-001-host` (`agent/GFX-UNIFY-001-host`): `8a690c37c43355b21334528cf2b9d7f869b430e8` — `fix(gfx-unify): integra M02 (cold-start DX11, espadas, batch de save e submódulos)` (gitlinks `libultraship` = `5ea629fd...`, `extern/ship-lua` = `581652d3...`).
- **Artefatos de entrega aprovados em `C:\LinkSpanPlaytest\Pacotao-Clean-M02-Stage`:**
  - `OOT_NATIVE_LAYOUT_ID`: `875d1455aa6e54fbc706cd3f7ce3a50ccdf07328c1dff2049f35467f95515929` (inalterado).
  - `soh.exe`: `BEE719FBE9CC21518E7319798F181647D182F9C9EDAA2D97D020E41CF43BDEA0`.
  - `soh.symbols`: `5A1F7EA90F12715F8E7542CAEC5F79AFCA3FFD3C8648F1A35984EFBBA24425D5`.
  - `soh.pdb`: `453254FB95D189DE59959525624F449D3EF26C58D20A64599EE988E81874C8DA`.
  - `soh.o2r`: `0D67B2FF1E5D7042944BFCCA733255DE6B22E80CD5390D61E57C08FCF8CF8F71`.
  - `LinkSpan-NEI-0.3.26-layout-875d1455.shipmod`: `7B343219AB5A3E40FC384BD8C9EB1F0F0F01213279F74F34B1F815A156140F92`.
- **Métricas e gates verificados:**
  - **CTest Release (host):** **91/91** aprovados (`0` falhas, `0` `not run`, `0` `Unable to find executable`, incluindo os 2 novos `validator_missing_file_existing_parent` e `validator_missing_file_missing_parent`). Relatórios em `logs/gfx-unify-001/m02-ctest-gate-report.txt` e `logs/gfx-unify-001/m02-dx11-smoke/RELATORIO-M02-INTEGRACAO.md`.
  - **CTest NEI 0.3.26:** **7/7** `linkspan_nei_*` aprovados; `check-public-symbols.py`: `2270` entradas (`2088` funções, `182` variáveis), `0` divergências.
  - **Smoke DX11 ao vivo** (`Kokiri` cena 85, `1920×1009`, MSAA 4×, `Kokiri-Bruma-e-Sol.zip` / `nevoa-cinza`):
    - `Cold`: `41,051 s` não bloqueante (`ps_hits=0/8`, cache `LSPCSO02`, 1º frame `+813,86 ms` pós-ativação); `Warm`: `2,98 ms` (`8/8`); `Prewarm W1` (`prewarm_shader_cache.py --format w1`): `3,01 ms` (`8/8`).
    - 1º `policroma_toggle` OFF frio: `7.573 ms -> 6 ms` (`transition_ms=0,15 ms`, `msaa_cache=true`, `0` janelas pad zeradas).
    - `4/4` superfícies LabPBR carregadas sem warnings (`kokiri-floor`, `kokiri-stone`, `kokiri-wood`, `kokiri-vegetation`), `0` warnings de espadas (`OotWorldAdapter`), `0` warnings `linkspan-demo.save`, `1` `Save File Finish` (`12–15 ms`, antes 12 gravações em 44 ms) no 1º `Load File` do slot novo, e NEI 0.3.26 com `fork: active (27 items)` junto aos demais 4 mods e `linkspan.tool.playtest`.
- **Próximos candidatos prontos (fora do M02):**
  - `w4-hlsl-unbound-opt` (`logs/gfx-unify-001/codex-20261126-m02/w4-hlsl-unbound-opt/`): `unbound-opt.patch` + `prewarm_shader_cache.py` + split `PSLayerUpscaleTuned` (pendente validação A/B visual).
  - `w5-mm-and-tests` (`logs/gfx-unify-001/codex-20261126-m02/w5-mm-and-tests/mm-world-adapter.patch`): correção equivalente do prefixo `__OTR__` para `MM-NATIVE-001` (`MmWorldAdapter.cpp`).

## 27/11 manhã — fechamento Visual Fog + Interações + Correção Fairy Light (commits locais)

- **Commits locais consolidados (GIT LOCAL APENAS, sem `push`/`fetch`/`pull`/`gh`; todos verificados sem `LeakProbe`/`.serena/`/backups e com `LeakProbe` preservado unstaged em `WorldPass.cpp` e `gfx_direct3d11.cpp`):**
  - `GFX-UNIFY-001-host\libultraship` (`agent/GFX-UNIFY-001`): `cfa2a11022b882435ee3612bb2cdbdbc926cffaa` — `fix(fast): corrige projecao widescreen do FogVolume e refina lod/historico DX11` (`screen_projection.h`, `screen_projection_test.cpp`, `interpreter.cpp`, `fog_volume_shader.h`, `gfx_direct3d_common.h`, `gfx_direct3d11.cpp` sem `reuseReduced`).
  - `GFX-UNIFY-001-host` (`agent/GFX-UNIFY-001-host`): `ee5777cd792d6a755b3670a37aae4e49c38d4170` — `fix(shaderpacks): alinha projecao widescreen de luzes e promove fogLayer para FP32` (`WorldPass.cpp` + `ExportSdk.cmake`, gitlink `libultraship` = `cfa2a110...`).
  - `FOGREMASTER-001` (`agent/FOGREMASTER-001`): `935e9706d65445722a983ed2bd6b722039e618bb` — `fix(fogremaster): aplica 4 correcoes de interacao fisica, densidade e fallback` (`fog_field.{h,cpp}`, `provider.cpp`, `fog_field_tests.cpp`).
- **Artefatos atualizados e verificados em `C:\LinkSpanPlaytest\Pacotao-Clean-M02-Stage` (junction `assets` NTFS `0xa0000003` intacta, `Save` vazio, `cache` ausente):**
  - `OOT_NATIVE_LAYOUT_ID`: `875d1455aa6e54fbc706cd3f7ce3a50ccdf07328c1dff2049f35467f95515929` (inalterado).
  - `soh.exe`: `f0a8261f39f277309747f75341aaa4c8c716936f200e27d6dcdf65b5276607e5`.
  - `soh.symbols`: `9256e9c1d2fabdab7658d4468ecd6d65d9c2730c7d717fe2184d3efbd90b9805`.
  - `soh.pdb`: `12737a4a99e55b925048fd0f0e79cd4a181ffe2530d896291398f9ef4c9af913`.
  - `mods\LinkSpan-NEI-0.3.26-layout-875d1455.shipmod`: `87ec5747ba3a89352283f53126c5922f1e17799ba1928b73d2486fdbd7f63422` (`host_fingerprints = ["f0a8261f..."]`).
  - `mods\FogreMaster-0.33.8-layout-875d1455.shipmod`: `e425cbb4e2f094eb231e72aa690cb8bb843216d5402a5000b379496023baac60` (`host_layout_id = 875d1455...`).
- **Gates & CTests (reexecutados de forma independente em Release):**
  - Host (`CleanBuild\build`): **92/92 PASS** (incl. `#10 linkspan_public_symbols_pe`, `#11 linkspan_spatial_upscale_warp_tests`, `#12 screen_projection_test`, `#9 oot_native_playtest_tool`).
  - FogreMaster (`CleanBuild\fogremaster-build`): **4/4 PASS** (`fog_field`, `fog_color`, `fog_stable`, `follow_hysteresis`).
  - NEI 0.3.26 (`CleanBuild\nei-m02\build`): **7/7 PASS** (`linkspan_nei_*`).
  - C2 Fog Shader (WARP + FXC): **PASS** (`11/11` variantes DX11); `check-public-symbols.py`: `2270` entradas (`2088` funções, `182` variáveis), `0` divergências (build, stage e playtest).
- **Resultados visuais BEFORE vs AFTER (`logs/gfx-unify-001/m02-fog-visual-test/` vs `m02-fog-visual-test-after/`, 55 PNGs, `0` `[error]`/`[critical]`, `0` `cached_frames=`):**
  - **Fairy Light (Policroma `WorldPass` + FogVolume `gfx_draw_fog_volume`, `1920×1009`):** deslocamento radial `R≈1,4272` eliminado em todos os 5 ângulos — `left_side` (`-257,5 px -> +2,55 px`, `poli_off +2,86 px`), `right_side` (`+205,6 px -> old_zone_delta=0.0`), `scenic` (`+258 px -> -1,67 px` em `03_fog_off`, halo à direita eliminado), `ladder` (brilho na névoa em `02_policroma_off` e no solo/placa em `01`/`03` centrados sob a fada) e `graveyard_night` (brilho verde da Navi centrado na lápide).
  - **Regressão Iris `b10` (`ComplementaryUnbound_r5.9.3.zip`):** carregado sem erros (`0` `[error]`), luz da fada à esquerda alinhada sem dupla escala de aspecto (`info[2]=1.0f`).
  - **Névoa Densa (`d100`) & Qualidade `0/1/2` (`d25`, `fogLayer` FP32 + `PSLow` C2 + `reuseReduced` OFF):** ilhas branco-chapadas com salto de contorno (`184->196`) eliminadas em todos os modos — `quality_0` (`jumps>=10`: `575 -> 0`, `p99.9`: `13.0 -> 2.0`), `quality_1` (`387 -> 0`), `quality_2` (`15 -> 0`), `d100_spin_before` (`102 -> 0`), `d100_spin_after_1500ms` (`504 -> 0`). Interações físicas (`link=59`, `cuts=16`, `spins=1`, `lands=1`, `CRIGHT` bumerangue `+24 stirs`, fallback `volume_pref=0/1`) e multi-cena (Lost Woods, Graveyard Night, Inside Deku Tree) validadas limpas.
- **Notas não bloqueantes registradas:**
  - `fog_d25_11_interact4_boomerang.png`: passe de névoa volumétrica vaza sobre as barras pretas do letterbox durante Z-target/arremesso.
  - `fog_d25_18_lost_woods_policroma_on.png`: arestas geométricas diagonais escuras visíveis no plano escuro da saída do túnel com Policroma ON (ausentes com Policroma OFF).
- **Status dos diffs Codex C3–C6 (`logs/gfx-unify-001/codex-20261127-fog-fairy/`, não integrados nesta rodada):**
  - `c3-fog-local-light-m06`: diffs limpos (sem `LeakProbe`, preservam pré-aquecimento MSAA) aprovados em `git apply --check`, `12/12` FXC e WARP; validação visual A/B atrás de obstáculos e integração no host em aberto.
  - `c4-fog-shader-split-perf`: diff sobre `5ea629fd` especializando heatmap do `PSLayerUpscaleTuned` (`13,88 s -> 1,83 s` no `D3DCompile`, `11/11` demais DXBC idênticos), `git apply --check` OK; build do host e paridade em jogo pendentes.
  - `c5-heap-soak-diag`: diff com staging reutilizável no upload da grade fina (`+0,48987 MiB/rodada` recalculado) + roteiro de soak `30–75` rodadas, `git apply --check` OK; validação em jogo pendente.
  - `c6-mm-and-w4-ab`: `mm-world-adapter.patch` validado estaticamente (sem compilação MM) e `compare_unbound_ab.py` validado em `--dry-run`/testes sintéticos (captura DX11 real do W4 pendente).
