# GRASS-003 — terreno, máscara e geração determinística

Este pacote substitui a grade fixa da GRASS-002 por candidatos derivados de
`schema + scene + chunk`. Uma entrada em Hyrule Field cria um único ator
agregador, ancora uma vizinhança 3×3 no chunk atual e gera três candidatos por
chunk.

Antes de consultar a colisão, uma máscara de laboratório remove um corredor
central e reduz deterministicamente a densidade nas bordas. Depois, o provider
rejeita ausência de chão, superfícies dinâmicas, água, normais inválidas e
inclinação abaixo de `normal.y = 0.70`.

- a mesma chave produz exatamente os mesmos candidatos;
- a versão da seed é explícita (`schema=1`);
- no máximo 25 clumps são desenhados, o mesmo teto da GRASS-002;
- `V` liga/desliga o desenho para comparação A/B sem usar a tecla `G`;
- o mod não registra hook de save, não grava CVar e não altera o host;
- o status separa rejeições de máscara e de terreno.

A máscara atual é deliberadamente relativa à área de laboratório. O art pass
com exclusões completas de caminhos e entradas de Hyrule Field pertence à
GRASS-007. Chunks persistentes, cache, batching e culling pertencem à
GRASS-004; esta etapa ainda usa o recurso vanilla
`objects/gameplay_keep/gGrassBladesDL` como proxy visual e não o redistribui.

## Build Win64

```powershell
cmake -S examples/grass-003-terrain-generation -B build/grass-003-native `
  -DOOT_NATIVE_SDK=<host>/build/x64/native-sdk/Release/OotNativeSdk.cmake
cmake --build build/grass-003-native --config Release -- /m:1
ctest --test-dir build/grass-003-native -C Release --output-on-failure
```
