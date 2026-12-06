# Handoff — GRASS-001

## Estado

closed: o inventário foi revalidado contra CEL-003 e consumido pelo GRASS-002.

## Resultado

- Inventário vivo de cena, world query, lifecycle e renderer concluído.
- Provider Win64 somente-leitura compilado contra o SDK exportado pelo
  `OOT-CEL-002`, sem recompilar nem alterar o host.
- Seed/chunks e classificação de superfície cobertos por teste sem ROM.
- `.shipmod` validado e reproduzível gerado em
  `build/grass-001/Hyrule-Field-Dynamic-Vegetation-0.1.0-grass001-layout-c11b987d.shipmod`.
- SHA-256 final:
  `25637EA5AEF30CF1904CE7B3305B2C5D04E34440520D60DB615D6294D4A73319`.

## Commits

- Nenhum; commit/push não foram autorizados pelo usuário.

## Arquivos alterados

- `examples/grass-001-probe/CMakeLists.txt`
- `examples/grass-001-probe/grass_probe_core.h`
- `examples/grass-001-probe/grass_probe.cpp`
- `examples/grass-001-probe/grass_probe_tests.cpp`
- `examples/grass-001-probe/main.lua`
- `examples/grass-001-probe/manifest.toml`
- `examples/grass-001-probe/README.md`
- `tools/package-grass-001.ps1`
- `docs/plans/hyrule-field-dynamic-vegetation/inventory-grass-001.md`
- `coordination/claims/GRASS-001.md`
- `coordination/handoffs/GRASS-001.md`

## Validação executada

```text
git diff --check
cmake -S examples/grass-001-probe -B build/grass-001-native -DOOT_NATIVE_SDK=<OOT-CEL-002>/build/x64/native-sdk/Release/OotNativeSdk.cmake
cmake --build build/grass-001-native --config Release -- /m:1
ctest --test-dir build/grass-001-native -C Release --output-on-failure
build/grass-001-native/Release/grass_probe_tests.exe
cmake --build <OOT-CEL-002>/build/x64 --config Release --target shiplua_manifest_validator -- /m:1
test-integration-state.ps1 -CoreRepo <LINK-CEL-002> -OotRepo <OOT-CEL-002> -RequireSameCore -AllowDirty -Strict -Json
test-integration-state.ps1 -CoreRepo <LINK-CEL-002> -OotRepo <OOT-CEL-002> -AllowDirty -Strict -Json
tools/package-grass-001.ps1 -Validator <OOT-CEL-002>/build/x64/ship-lua/Release/shiplua_manifest_validator.exe -LayoutHeader <OOT-CEL-002>/build/x64/native-sdk/oot_layout_id.h
tools/package-grass-001.ps1 ...  # segunda execução para conferir reprodutibilidade
```

## Resultado da validação

- Build Release: sucesso; DLL `linkspan_grass_001.dll`, 15.872 bytes.
- CTest: `1/1` passou.
- Teste direto: `GRASS-001 probe tests: 11/11`.
- Manifest validator: pacote válido, id
  `linkspan.hyrule_field_dynamic_vegetation`, versão `0.1.0`.
- Empacotamento repetido: mesmo SHA-256 nas duas execuções.
- Layout completo do host:
  `c11b987d2138c60d628fe966b96156f38860944001fb0589083ba074c306bb99`.
- Gate estrutural de integração: `readyForBuild=true`; o gate mais forte
  `RequireSameCore` registrou corretamente que o host embute `dac31dac` e não o
  HEAD coordenador `c084d21`. O provider usa o SDK real de `dac31dac`.
- Um `soh.exe` estava aberto em outra instalação
  (`RELEASE-UNIFICADA/OOT-teste-cenas-20260914`); não foi encerrado nem alterado.

## Pendências

- Nenhuma para o objetivo de inventário. O pacote 0.1.0 continua sendo evidência
  histórica do layout `c11b987d`; não deve ser instalado no host atual.

## Riscos

- O pacote histórico está preso ao layout `c11b987d`; o host atual deve recusá-lo.
- `linkspan.oot.render` v1 não oferece buffers, instancing, uniforms ou frustum.
- O build emitiu o warning preexistente de redefinição de `FLT_MAX` entre o
  header `libc/math.h` do SDK e o UCRT; não impediu a compilação.
- O inventário final confirmou que `GRASS-HOST-001` não bloqueia GRASS-002/003,
  mas batching em alta densidade ainda pode exigir uma RFC genérica antes de
  GRASS-004.

## Próxima ação recomendada

- Usar o handoff de GRASS-002 para revisar o patch visual e abrir GRASS-003.
