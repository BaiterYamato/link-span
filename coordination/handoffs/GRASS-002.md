# Handoff — GRASS-002

## Estado

review: build, pacote e prova em jogo concluídos no host final da rodada W (layout `ce528052`,
`soh.exe` `43CAD3FC`). Commit local, nada empurrado.

## Resultado

- `.shipmod` 0.2.0 independente, com um único ator agregador e até 25 clumps estáticos em Hyrule Field.
- O ator nasce perto do Link, amostra chão uma vez por candidato e elimina água
  ou normal menor que `0.70`.
- `G` desliga/religa o desenho sem matar o ator, permitindo comparação imediata.
- Nenhum asset de ROM é redistribuído: o pacote apenas referencia
  `objects/gameplay_keep/gGrassBladesDL`. Assets originais continuam em GRASS-005.
- Nenhuma API de save/CVar é usada; o `Save` da cópia de teste ficou byte a byte idêntico
  (`file1.sav` em `1788F5DD` antes e depois).

**Divisão do trabalho:**

- **Codex:** o recorte inteiro — ator, distribuição determinística, filtro de superfície, hotkey,
  teste unitário, `tools/package-grass-002.ps1`, notas de laboratório e a primeira prova em jogo no
  host congelado `D1F88ADD` (layout `81bfc682`), com a mancha aparecendo em Hyrule Field de noite,
  com o Link a cavalo.
- **Claude, ao assumir:** nada do código do mod foi alterado. Recompilei o provider contra o SDK do
  host final da rodada W, reempacotei no layout `ce528052` e refiz a prova em jogo para fechar a
  pendência da captura A/B. O pacote antigo (`81bfc682`) não carrega no host da rodada, porque o
  layout id mudou depois da CEL-003 com as UNBOUND-013/014 e a NEI-012.

## Commits

Local, no worktree `LINK-GRASS-PLAN-001`, branch `agent/OOT-COREMODS-PLAN-001-grass-phase`
(nada foi empurrado):

- `grass-002: mancha estatica de Hyrule Field como mod independente` — recorte do Codex mais o
  pacote no layout da rodada W.

## Arquivos alterados

- `examples/grass-002-static-patch/**`
- `tools/package-grass-002.ps1`
- `docs/plans/hyrule-field-dynamic-vegetation/inventory-grass-001.md`
- `docs/plans/hyrule-field-dynamic-vegetation/grass-002-lab.md`
- `coordination/claims/GRASS-002.md`
- `coordination/handoffs/GRASS-002.md`

## Validação executada

Build e pacote no layout da rodada W:

```text
cmake -S examples/grass-002-static-patch -B build/grass-002-native-ce528052 -A x64 \
  -DOOT_NATIVE_SDK=<OOT-UPSTREAM-78DC-001>/build/x64/native-sdk/Release/OotNativeSdk.cmake
cmake --build build/grass-002-native-ce528052 --config Release --parallel 8
ctest --test-dir build/grass-002-native-ce528052 -C Release --output-on-failure

tools/package-grass-002.ps1 \
  -ProviderDirectory build\grass-002-native-ce528052\mod\provider \
  -Validator <OOT-UPSTREAM-78DC-001>\build\x64\ship-lua\Release\shiplua_manifest_validator.exe \
  -LayoutHeader <OOT-UPSTREAM-78DC-001>\build\x64\native-sdk\oot_layout_id.h
```

Jogo: `soh.exe` `43CAD3FC` na cópia `OOT-teste-cenas-20260914`, com o `.shipmod` como único mod.
Sessões em `OOT-UPSTREAM-78DC-001/build/oot-upstream-001/evidence/grass-002-w/` (`w1` a `w5`); a
prova boa é a `w5`. Roteiro: console → `file_select` → `shiplua_open_file 0` → tela Scene Selection →
entrada `1: Hyrule Field` (dia, criança) → captura → `G` → captura → `G` → captura, sem mover a câmera.

## Resultado da validação

- `grass_static_patch_core`: 1/1 teste passou.
- Manifesto válido. Pacote `Hyrule-Field-Dynamic-Vegetation-0.2.0-grass002-layout-ce528052.shipmod`,
  SHA-256 `C4907C99526966C7E20D2ABCF2C804F394A8E654C2FD3125E6324BF7D1AC5A1F`.
- Runtime D3D11: `ShipLua carregou 1 mod(s)`; o `status` reporta
  `layout=ce52805272f9239680a743f9e24c3448a4bd10060388766fd00ac71ab648bcb3`.
- Em Hyrule Field (`Scene Init - sceneNum: 0x51`): `scene=81 active=1 spawned=1 sampled=25
  eligible=25 spawn_fail=0 render_fail=0`, `draw_calls` subindo 25 por frame desenhado.
- **A/B/C no mesmo enquadramento** (pendência do recorte anterior, agora fechada):
  `x3-a-ligado.png` com a mancha à frente do Link, `x4-b-desligado.png` sem nada no mesmo ponto e
  `x5-c-ligado.png` com a mancha de volta; o log acompanha com `enabled=0` e `enabled=1`, e
  `draw_frames` para de subir enquanto está desligado.
- Fixtures da cópia: `file1.sav` em `1788F5DD` e `shipofharkinian.json` em `75D9DF11` no fim.

## Riscos

- Esta fase emite até 25 draws por frame deliberadamente. Não elevar densidade
  antes do batching/mesh combinado de GRASS-004.
- OpenGL e Metal não foram testados; a prova atual é D3D11.
- O proxy visual vanilla é temporário e não representa o art pass final.
- O pacote é preso ao layout id: qualquer rodada que mexa em header do host exige recompilar o
  provider e reempacotar, como foi feito aqui.

## Pendências

- Review humana do recorte e decisão de promover para GRASS-003.
- **Colisão de tecla.** Na cópia `OOT-teste-cenas-20260914` o `G` também é o D-pad para baixo
  (`gSettings.Controllers.ButtonMappings`, bitmask 1024, scancode 34), então a hotkey padrão do mod
  dispara junto com um input do jogo. Vale escolher outra tecla padrão ou documentar a colisão.

## Próxima ação recomendada

- Revisar GRASS-002 e iniciar GRASS-003 com a mesma distribuição determinística,
  agora aplicada a chunks e máscara de terreno, sem aumentar a densidade ainda.
