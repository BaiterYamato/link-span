# GRASS-001 — capability probe

Este pacote é o primeiro build de Hyrule Field Dynamic Vegetation para o
Link-Span. Ele **não é ainda o patch visual de grama**: é o inventário executável
que fecha as premissas antes de `GRASS-002`.

O provider nativo:

- resolve `SCENE_HYRULE_FIELD` pelo serviço `linkspan.oot.scenes`;
- observa `oot.play.update`, sem substituir a lógica do jogo;
- em Hyrule Field, amostra a cada 20 frames uma grade 3x3 em torno do Link;
- consulta chão, normal, tipo de superfície e água por `linkspan.oot.world`;
- calcula chunk e seed determinística, sem salvar ou alterar estado do host;
- publica `ship.native.call("status", "")` para diagnóstico no log.

O renderer atual é apenas detectado. `linkspan.oot.render` v1 desenha display
lists dentro de escopos de ator/limb; ele não expõe buffers, instancing, uniforms,
frustum ou um hook global de desenho do mundo. A estratégia visual é uma decisão
de `GRASS-002`/`GRASS-HOST-001`, não deste probe.

## Build Win64

```powershell
cmake -S examples/grass-001-probe -B build/grass-001-native `
  -DOOT_NATIVE_SDK=<host>/build/x64/native-sdk/Release/OotNativeSdk.cmake
cmake --build build/grass-001-native --config Release -- /m:1
ctest --test-dir build/grass-001-native -C Release --output-on-failure
```

O build usa o SDK exportado pelo host e, por isso, fica preso ao `layout_id`
registrado no nome e no relatório do pacote. Nenhum arquivo derivado de ROM é
incluído.
