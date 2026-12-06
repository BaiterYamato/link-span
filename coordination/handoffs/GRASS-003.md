# Handoff — GRASS-003

## Estado

review: implementação, build, testes, pacote e smoke D3D11 por log concluídos no
layout `ce528052`; a captura visual A/B no mesmo enquadramento continua pendente.

## Resultado

- `.shipmod` 0.3.0 independente com geração determinística por
  `schema + scene + chunk`, vizinhança 3x3 e três candidatos por chunk.
- A máscara roda antes do raycast: remove o corredor central de laboratório e
  reduz deterministicamente a borda externa.
- O filtro de terreno rejeita ausência de chão, normal inválida, superfície
  dinâmica, água e inclinação com `normal.y < 0.70`.
- O teto continua em 25 clumps e o provider mantém um único ator agregador.
- Cada candidato já carrega escala, rotação, variação de cor e fase de vento;
  cor e vento ainda não alteram o renderer.
- `V` liga/desliga o desenho, evitando a colisão da tecla `G` detectada na
  GRASS-002.
- Nenhum asset protegido, hook de save ou persistência foi incluído.
- O primeiro smoke revelou drift no SDK: `oot_world.h` ainda comenta
  `BGCHECK_SCENE (50)`, mas o header vivo `z64bgcheck.h` define `0x7FFF`.
  O provider e o teste foram corrigidos para o valor do layout compilado.

## Commits

- Nenhum; commit nao foi autorizado.

## Arquivos alterados

- `examples/grass-003-terrain-generation/CMakeLists.txt`
- `examples/grass-003-terrain-generation/README.md`
- `examples/grass-003-terrain-generation/grass_terrain_generation.cpp`
- `examples/grass-003-terrain-generation/grass_terrain_generation_core.h`
- `examples/grass-003-terrain-generation/grass_terrain_generation_tests.cpp`
- `examples/grass-003-terrain-generation/main.lua`
- `examples/grass-003-terrain-generation/manifest.toml`
- `tools/package-grass-003.ps1`
- `docs/plans/hyrule-field-dynamic-vegetation/grass-003-generation.md`
- `coordination/claims/GRASS-003.md`
- `coordination/handoffs/GRASS-003.md`

## Validação executada

```text
cmake --build build/grass-003-native-ce528052 --config Release -- /m:1
ctest --test-dir build/grass-003-native-ce528052 -C Release --output-on-failure
build/grass-003-native-ce528052/Release/grass_terrain_generation_tests.exe

tools/package-grass-003.ps1 \
  -ProviderDirectory build/grass-003-native-ce528052/mod/provider \
  -Validator <OOT-UPSTREAM-78DC-001>/build/x64/ship-lua/Release/shiplua_manifest_validator.exe \
  -LayoutHeader <OOT-UPSTREAM-78DC-001>/build/x64/native-sdk/oot_layout_id.h
```

Runtime D3D11 em `OOT-teste-cenas-20260914`, sessões `grass-003-w-r1` a
`grass-003-w-r4`, com manifestos e logs em `build/grass-003/evidence/`.

## Resultado da validação

- Build Win64 passou em modo serial; único aviso é a redefinição preexistente de
  `FLT_MAX` entre o SDK do host e o UCRT.
- `grass_terrain_generation_core`: 1/1 teste CTest passou; execução direta:
  `GRASS-003 terrain generation tests: 21/21`.
- Manifesto válido. Pacote
  `Hyrule-Field-Dynamic-Vegetation-0.3.0-grass003-layout-ce528052.shipmod`,
  SHA-256 `7CA1AC6A56506D547354F5996D0F80A92E62FCDEAEAFE347EBCB2DF1189DB8D0`.
  Uma segunda geração produziu o mesmo hash.
- DLL provider: SHA-256
  `A51E966AEF8E8149D51FB45549AF8A792788E8CBFEE64EAA666C6329F3BD49B9`.
- Runtime carregou apenas a GRASS-003 no layout
  `ce52805272f9239680a743f9e24c3448a4bd10060388766fd00ac71ab648bcb3`.
- Em Hyrule Field (`scene=81`), o log r4 repetiu quatro gerações com
  `sampled=27 mask_path=2 mask_sparse=5 world_queries=20 eligible=20`,
  `spawn_fail=0` e `render_fail=0`; as draw calls subiram 20 por frame.
- O toggle `V` registrou `enabled=0` e `enabled=1`.
- A cópia de teste foi restaurada: `soh.exe` `43CAD3FC`, save `1788F5DD`,
  configuração `75D9DF11` e pacote GRASS-002 `C4907C99`; nenhum processo ficou
  aberto e o Caps Lock voltou ao estado anterior.
- Na checagem final, `OOT-UPSTREAM-78DC-001` recebeu mudanças concorrentes ainda
  não commitadas de NEI-003/004 em `soh/native-sdk/nei-core/`. Elas não alteram
  headers públicos neste momento e não foram tocadas nem compiladas por esta tarefa.
  O pacote GRASS-003 foi validado contra o EXE e o SDK já compilados acima.

## Pendências

- Obter captura A/B/C válida no mesmo enquadramento. As capturas atuais caíram
  na tela de nome e não são evidência visual, embora o log confirme toggle e draw.
- A tentativa r5 reutilizou o roteiro que fechou a GRASS-002, mas o executor
  cancelou ao perder o foco depois de abrir o console. O guard evitou que input
  fosse enviado a outro aplicativo; não deve ser contornado. A próxima prova
  precisa garantir foco estável e revalidar o perfil de input da instalação.
- Corrigir o comentário desatualizado sobre `BGCHECK_SCENE` em `oot_world.h`
  dentro de uma tarefa autorizada do host.
- Fazer review humana e decidir se o gate de log é suficiente para promover ou
  se a captura visual deve bloquear o início da GRASS-004.

## Riscos

- O renderer v1 ainda nao oferece batching nem frustum; esses gates pertencem ao GRASS-004.
- A etapa ainda emite uma draw por clump elegível; não elevar densidade antes da
  GRASS-004.
- O pacote é preso ao layout do host e precisa ser recompilado se os headers
  mudarem.
- O próximo rebuild do host deve esperar a consolidação do trabalho NEI
  concorrente e então repetir o integration gate do layout.
- OpenGL e Metal não foram testados; o smoke atual é D3D11.

## Próxima ação recomendada

- Fazer uma captura controlada A/B/C em Hyrule Field corrigindo o roteiro de
  input. Depois do review, iniciar GRASS-004 com chunks persistentes, cache,
  batching/mesh combinado e culling por distância.
