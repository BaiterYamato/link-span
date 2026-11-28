# GFX-UNIFY-001

- Status: released
- Agent: Claude
- Platform: Windows
- Branch: agent/GFX-UNIFY-001-host
- Started: 2026-11-09T20:50:00-03:00
- Depends on: FOGREMASTER-001 (review), SHADERPACK-001 (active)
- Files:
  - GFX-UNIFY-001-host/soh/src/code/z_play.c
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/ShaderPacks/**
  - GFX-UNIFY-001-host/soh/soh/OotFogBridge.h
  - GFX-UNIFY-001-host/soh/soh/native/OotNativeEngine.cpp
  - GFX-UNIFY-001-host/soh/soh/native/OotNativeViewGame.cpp
  - GFX-UNIFY-001-host/soh/native-sdk/include/oot_fog.h
  - GFX-UNIFY-001-host/soh/native-sdk/tests/EngineTests.cpp
  - GFX-UNIFY-001-host/libultraship/src/fast/**
  - GFX-UNIFY-001-host/libultraship/include/fast/**
  - GFX-UNIFY-001-host/libultraship/src/fast/backends/fog_volume_shader.h (commit 3599f853)
  - GFX-UNIFY-001-host/libultraship/src/fast/backends/gfx_direct3d11.cpp (commit 3599f853)
  - GFX-UNIFY-001-host/libultraship (gitlink, commit ef79836f3)
  - FOGREMASTER-001/oot-native/fogremaster/provider.cpp (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/main.lua (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/fog_color.h (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/fog_color_tests.cpp (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/fog_field.h (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/fog_field_tests.cpp (commit adc4a53)
  - FOGREMASTER-001/oot-native/fogremaster/fog_stable_tests.cpp (commit adc4a53)
  - FOGREMASTER-001-core/coordination/handoffs/GFX-UNIFY-001.md
  - FOGREMASTER-001-core/docs/agents/Plans.md
  - Entraram também no push de 27/11 (REV-GFX-UNIFY-001-A):
  - GFX-UNIFY-001-host/extern/ship-lua (gitlink 581652d3)
  - GFX-UNIFY-001-host/soh/CMakeLists.txt
  - GFX-UNIFY-001-host/soh/hookable_sources.txt
  - GFX-UNIFY-001-host/soh/native-sdk/ExportSdk.cmake
  - GFX-UNIFY-001-host/soh/native-sdk/nei-core/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/randomizer/randomizer_check_tracker.cpp
  - GFX-UNIFY-001-host/soh/soh/OTRGlobals.cpp
  - GFX-UNIFY-001-host/soh/soh/OotWorldAdapter.cpp
  - GFX-UNIFY-001-host/soh/src/code/z_lights.c
  - GFX-UNIFY-001-host/libultraship/cmake/dependencies/common.cmake
  - GFX-UNIFY-001-host/libultraship/tests/**
  - Commits antigos dos PRs #41 e #3 (REV-GFX-UNIFY-001-A2):
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/Cloth/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/Debris/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/Decals/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/Leaves/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/WaterRipple/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/Weather/**
  - GFX-UNIFY-001-host/soh/soh/Enhancements/controls/FlyCamera.h
  - GFX-UNIFY-001-host/soh/soh/Enhancements/controls/Mouse.cpp
  - GFX-UNIFY-001-host/soh/soh/Enhancements/randomizer/SeedContext.cpp
  - GFX-UNIFY-001-host/soh/soh/SaveManager.cpp
  - GFX-UNIFY-001-host/soh/soh/ShipLuaBootstrap.cpp
  - GFX-UNIFY-001-host/soh/soh/SohGui/SohMenuSettings.cpp
  - GFX-UNIFY-001-host/soh/soh/native/OotNativeHooksGame.cpp
  - GFX-UNIFY-001-host/soh/soh/native/OotNativeView.cpp
  - GFX-UNIFY-001-host/soh/src/code/graph.c
  - GFX-UNIFY-001-host/soh/src/code/z_effect_soft_sprite_old_init.c
  - GFX-UNIFY-001-host/soh/src/code/z_player_lib.c
  - GFX-UNIFY-001-host/soh/src/overlays/actors/ovl_En_Kusa/z_en_kusa.c
  - GFX-UNIFY-001-host/soh/src/overlays/actors/ovl_En_Wood02/z_en_wood02.c
  - GFX-UNIFY-001-host/soh/src/overlays/actors/ovl_player_actor/z_player.c
  - GFX-UNIFY-001-host/libultraship/docs/**
- Branches complementares: libultraship em agent/GFX-UNIFY-001, mod em agent/FOGREMASTER-001,
  ship-lua em agent/GFX-UNIFY-001-ship-lua, coordenação em agent/FOGREMASTER-001-plan.
- Released: 2026-11-27, noite (Claude). Fechamento no topo do handoff. Nada de código ficou sem commit. O gitlink
  extern/ship-lua (581652d3) foi publicado em 27/11 após o APROVADO da REV-A2. A revisão devolveu o lote; as correções seguem em GFX-UNIFY-001-R1.
- Goal:
  - Reunir numa única árvore do host as alterações sem commit da FOGREMASTER-001
    e da SHADERPACK-001, para que o volume de névoa e o passe de shaderpack
    rodem no mesmo executável.

## Sobreposição

Esta tarefa trabalha em cópias, numa worktree própria. Não edita
`FOGREMASTER-001-host` nem `SHADERPACK-001-host`, e não toma os caminhos do
claim ativo da SHADERPACK-001. O estado copiado da SHADERPACK-001 é o de
09/11/2026 às 20:50; edições posteriores do Codex precisam ser trazidas de novo.

Cópia de segurança do WIP da SHADERPACK-001 em
`logs/gfx-unify-001/backup-shaderpack-20261109/`, com hashes em
`logs/gfx-unify-001/backup-shaderpack-20261109.sha256`.

## Coordenação da retomada — 11/11/2026

A documentação do plano `PLN-20261111-0001` cobre
`docs/plans/gfx-unify-001-milestones.md`, o apêndice no ledger compartilhado
`docs/agents/Plans.md` e o apontador no início do handoff. A responsabilidade
técnica continua com Claude. Consulte a [fila de marcos](../../docs/plans/gfx-unify-001-milestones.md).

## Caminhos fora da lista acima — registro de 13/11/2026

Editados sem commit ao longo dos marcos e do playtest do mantenedor de 12/11. Entram aqui para a sobreposição
ficar visível antes de qualquer commit:

- `GFX-UNIFY-001-host/soh/soh/Enhancements/Graphics/WaterRipple/**` (M05 e correnteza em qualquer cena);
- `GFX-UNIFY-001-host/soh/soh/SohGui/SohMenuSettings.cpp` (resolução do mapa de sombra nas configurações) e
  `soh/soh/native/OotNativeView.cpp` (aparece alterado no `git status`; veja as seções anteriores do handoff);
- `LINK-GRASS-003/examples/grass-004-008-dynamic-vegetation/**` (grama 0.9.11 e 0.9.12, assumindo a
  GRASS-004-008 do Codex com autorização do mantenedor; registrado também no claim de lá).

Sem worktree nem claim próprios, só em `logs/gfx-unify-001/`:

- `fog-fluid/oot-native/fogremaster/`: fonte do FogreMaster 0.26.0 a 0.28.0. A worktree `FOGREMASTER-001` do
  Codex não foi tocada;
- `unified/mods/fairy-light-color/`: mod Fairy-Light-Color 0.1.0;
- `unified/pack/`: fonte do pack vivo;
- `grass-paths/`: ferramentas da máscara de estradas da grama.
