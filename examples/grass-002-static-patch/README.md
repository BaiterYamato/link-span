# GRASS-002 — mancha estática de laboratório

Este pacote é o primeiro resultado visual de Hyrule Field Dynamic Vegetation no
Link-Span. Ele registra um único ator agregador e desenha até 25 clumps em uma
grade irregular apoiada no terreno, perto do Link, somente em Hyrule Field.

O modelo é o recurso vanilla `objects/gameplay_keep/gGrassBladesDL`, referenciado
pelo nome e não incluído no pacote. Isso valida integração, escala, chão e
reversibilidade antes dos assets originais planejados para `GRASS-005`.

- `G` liga/desliga o desenho para comparação A/B imediata;
- remover o `.shipmod` restaura o baseline na próxima execução;
- o mod não registra hook de save, não grava CVar e não altera dados do jogo;
- o status periódico do log informa cena, spawn, candidatos elegíveis, draws e
  falhas do renderer.

Esta fase é deliberadamente pequena: são até 25 draws por frame para tornar o
comportamento observável. Chunks, densidade, culling e batching pertencem às
fases seguintes.

## Build Win64

```powershell
cmake -S examples/grass-002-static-patch -B build/grass-002-native `
  -DOOT_NATIVE_SDK=<host>/build/x64/native-sdk/Release/OotNativeSdk.cmake
cmake --build build/grass-002-native --config Release -- /m:1
ctest --test-dir build/grass-002-native -C Release --output-on-failure
```
