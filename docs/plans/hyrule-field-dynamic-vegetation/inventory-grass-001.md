# GRASS-001 — inventário executável de capacidades

Data do recorte: 2026-09-19.

## Proveniência auditada

- Link-Span: `c084d21d33dc537c64006ff098b07706ccc1fc30`, worktree
  `LINK-GRASS-PLAN-001`, branch `agent/OOT-COREMODS-PLAN-001-grass-phase`.
- Host OoT congelado para GRASS-002: `6cfe1fbdf`, worktree isolado
  `OOT-GRASS-002`, depois da fixture CEL-003.
- Core realmente embutido nesse host: `f8749f3483dcd06dc2e0b792038c2c9d9f4f4b34`
  em `extern/ship-lua`.
- Renderer/libultraship: `0073354725df99bca805aa9ed0b98829cad4a73e`.
- CEL-002 e CEL-003 possuem implementação, commits e evidência D3D11. O host
  ativo continuou avançando em Unbound/NEI; por isso GRASS-002 não edita nem
  compila naquele checkout sujo.
- SDK usado pelo patch estático: `build/x64/native-sdk/Release/OotNativeSdk.cmake`
  do host congelado, layout completo
  `81bfc682d35b771c0d012e4df6096af407ae8cde5eead3822deef7513bdb3675`.

Nenhuma ROM, save, archive `.o2r` ou asset derivado foi lido ou empacotado.

## Superfície disponível

| Necessidade da vegetação | Estado | Evidência e consequência |
|---|---|---|
| Identificar Hyrule Field | suficiente | `linkspan.oot.scenes` v2 resolve `SCENE_HYRULE_FIELD` por nome. |
| Consultar terreno | suficiente para amostragem | `linkspan.oot.world` v1 fornece floor raycast, normal, `bg_id`, `floor_type`, linha, parede e água. |
| Atualizar por frame | parcial | `oot.play.update` permite polling seguro; não há evento explícito de enter/exit da cena. |
| Desenhar recurso no mundo | suficiente para o laboratório | `linkspan.oot.render` v1 desenha uma display list e transforma a matriz no draw do ator agregador. |
| Buffer de vértices/índices | ausente | Não existe upload/update de mesh dinâmica na ABI pública. |
| Instancing e batches nativos | ausente | Não existe contrato de instancing; o mod precisa começar com mesh/display list combinada. |
| Shader/material/uniforms de vento | ausente | CEL-002 transporta toon no renderer interno, mas não publica parâmetros de material para mods. |
| Frustum/bounds da câmera | ausente | Não existe consulta pública de frustum; culling inicial só pode ser por distância/chunk. |
| Registrar ator do mod | disponível | `linkspan.oot.actors` pode criar um ator agregador; evita um Actor por planta. |
| Empacotar DLL removível | disponível | Provider ABI 1.2 e `.shipmod` validado, sem recompilar o host. |

## Build entregue

O provider `linkspan_grass_001` é somente-leitura. Ele:

1. confere o `layout_id` do host;
2. adquire `engine`, `scenes`, `world` e `render`;
3. observa `oot.play.update`;
4. resolve Hyrule Field por nome;
5. amostra uma grade 3x3 em torno do Link a cada 20 frames apenas nessa cena;
6. classifica chão, inclinação e água;
7. calcula chunk e seed determinística versionada;
8. expõe um status compacto ao Lua.

Ele não desenha grama, não grava save/CVar, não instala patch interno e não
modifica o host. Os testes sem ROM cobrem seed, coordenadas de chunk e filtro de
superfície.

## Decisão para GRASS-002

`GRASS-002` começa sem alteração no host como um patch estático de laboratório:
um único ator agregador referencia `gGrassBladesDL` vanilla e desenha até 25
clumps apoiados por raycast. O recurso não é incluído no pacote; assets originais
continuam reservados para `GRASS-005`. Isso valida carregamento, escala, terreno,
reversibilidade e custo de draw antes da arquitetura final.

O objetivo completo de chunks reconstruídos em runtime, instancing, vento por
uniform e frustum culling **não cabe comprovadamente** em `linkspan.oot.render`
v1. O fallback atual basta para `GRASS-002` e permite iniciar a geração em
`GRASS-003`; antes de elevar densidade, `GRASS-HOST-001` deve propor somente
primitivas genéricas (buffers/material/instancing ou contrato equivalente),
mediante RFC. Não será criada uma API específica de “grama”.

## Gates ainda não satisfeitos

- carregar o `.shipmod` no runtime real com a ROM local e registrar o status em
  Hyrule Field;
- validação final dos handoffs de CEL-002/CEL-003;
- `GRASS-002` com baseline visual A/B no host congelado;
- medições de frame time, memória e draw calls;
- validação conjunta com Wind Waker Style, Unbound e NEI.

Build, teste sintético e validação do manifesto não substituem esses gates de
runtime/visual.
