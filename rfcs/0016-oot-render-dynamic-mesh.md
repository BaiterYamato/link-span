# RFC 0016 — Mesh dinâmica combinada no renderer nativo OoT

- Status: implementando
- Tarefa: GRASS-HOST-001 / GRASS-004
- Data: 2026-09-20

## Motivação

`linkspan.oot.render` v1/v2 só desenha display lists existentes. Um mod que
posiciona centenas de instâncias precisa emitir uma chamada por planta ou usar
ponteiros/estruturas internas do host. A primeira opção não atende o orçamento;
a segunda quebra isolamento e portabilidade entre backends.

## Contrato

A versão 3 conserva integralmente v2 e adiciona `draw_mesh`:

```c
ShipNativeStatus draw_mesh(void* play_state,
                           const ShipOotRenderMeshV3* mesh);
```

O mesh contém:

- vértices em coordenadas locais (`float x/y/z`) com RGBA por vértice;
- triângulos indexados (`uint16_t a/b/c`);
- camada OPA ou XLU;
- flags explícitas para dupla face e alpha por vértice.

Defaults: camada OPA, geometria frontal, alpha ignorado. Não há clamp oculto.
Coordenada não finita, índice fora do intervalo, tamanho de struct incorreto,
ponteiro ausente com contagem não zero ou limite excedido falham com
`SHIP_NATIVE_INVALID_ARGUMENT`. Ausência de escopo de draw ou bridge retorna
`SHIP_NATIVE_UNSUPPORTED`; falha de alocação do frame retorna
`SHIP_NATIVE_FAILURE`.

Limites iniciais por submissão:

- 4096 vértices;
- 4096 triângulos;
- índices de 16 bits;
- posição quantizada para `int16_t` somente depois de validação explícita.

O host copia os dados para memória do frame e emite lotes Fast3D de até 30
vértices. O provider pode reutilizar o mesmo cache entre frames; nenhuma
referência aos buffers do mod sobrevive à chamada.

## Capacidade

O contrato é detectado solicitando serviço `linkspan.oot.render`, versão 3 e
`sizeof(ShipOotRenderV3)`. Não existe fallback silencioso para draw por planta.
Mods podem declarar `availability = "oot"`; nenhuma capacidade Lua nova é
adicionada.

## OoT e MM

- OoT: implementa o transporte sobre comandos Fast3D, comuns aos backends do
  renderer do port.
- MM: não ganha implementação nesta RFC. Um mod comum deve detectar ausência e
  desativar o recurso OoT, nunca acessar internals do 2Ship.

## Estado e segurança

- Só funciona na thread proprietária e dentro de um escopo de draw já aberto.
- O host valida todos os campos antes de emitir qualquer comando.
- Não aceita display list, ponteiro de textura, shader ou callback fornecido pelo
  mod.
- O estado de geometria e combine é restaurado ao final da submissão.
- Unload não conserva buffers, callbacks ou handles.

## Compatibilidade

V1 e v2 permanecem registrados e byte a byte compatíveis. V3 é aditiva e será
registrada ao fim da lista de serviços. A alteração do header atualiza o layout
id do SDK; providers nativos precisam ser recompilados para esse layout.

## Testes

- unitário: limites, NaN, índices, camada, escopo, bridge ausente e submissão
  válida;
- fixture backend: bridge falsa recebe uma cópia validada do mesh;
- build Windows serial do host e do provider;
- runtime D3D11 com contadores de vértices, triângulos e batches;
- regressão: serviços render v1/v2 continuam disponíveis.

## Depreciação

Nenhuma API é removida. Se um formato de mesh mais rico for necessário, uma
versão posterior será aditiva e v3 continuará funcional por pelo menos um ciclo
MINOR.
