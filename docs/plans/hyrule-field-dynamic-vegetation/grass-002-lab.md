# GRASS-002 — protocolo da mancha estática

## Recorte

- host congelado: Shipwright `6cfe1fbdf`, após CEL-003;
- core nativo: `f8749f3483dcd06dc2e0b792038c2c9d9f4f4b34`;
- renderer/libultraship: `0073354725df99bca805aa9ed0b98829cad4a73e`;
- mod: um ator agregador, até 25 clumps, somente em `SCENE_HYRULE_FIELD`;
- recurso visual: referência vanilla `objects/gameplay_keep/gGrassBladesDL`, sem asset de ROM no pacote;
- persistência: nenhuma função ou hook de save, nenhum CVar.

## Comportamento esperado

1. fora de Hyrule Field, `active=0` e nenhum ator é criado;
2. em Hyrule Field, depois de 40 frames, um ator nasce cerca de 150 unidades à frente do Link;
3. cada candidato faz raycast uma única vez; água e normal menor que `0.70` o eliminam;
4. o log progride para `spawned=1`, `eligible>0`, `draw_frames>0` e `render_fail=0`;
5. `G` alterna `enabled=0/1`; desligado, o callback não emite draws;
6. remover o pacote e reiniciar restaura o baseline sem migração ou dependência de save.

## Prova mínima

- build Release do provider;
- teste unitário do layout determinístico e filtro de superfície;
- validação estrutural do `.shipmod`;
- log real comprovando provider carregado e contadores de draw;
- captura A/B no mesmo ponto, com `G`, sem mover a câmera;
- verificação de integridade dos arquivos rastreados da instalação de teste.

## Limites assumidos

Os 25 clumps geram até 25 draws por frame. Isso é aceitável apenas para o
laboratório de GRASS-002 e não é a arquitetura final. `GRASS-004` deve eliminar
draw por planta por batching/mesh combinado antes de elevar densidade.

Assets originais, atlas e flores pertencem a `GRASS-005`; o recurso vanilla
serve apenas de proxy visual nesta fase e não é redistribuído.
