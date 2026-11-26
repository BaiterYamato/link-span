# GRASS-003 — contrato de geração e máscara

## Recorte implementado

- seed: `hash(schema_version, scene_id, chunk_x, chunk_z)`;
- schema de seed: `1`;
- chunk de laboratório: `96` unidades OoT;
- vizinhança: 3×3 chunks, três candidatos por chunk;
- teto de render: 25 clumps, sem aumento sobre GRASS-002;
- geração e raycasts: uma vez no `init` do ator agregador;
- modelo: referência vanilla `gGrassBladesDL`, sem asset distribuído;
- persistência: nenhuma.

Cada candidato recebe posição X/Z, rotação, escala, variação de cor e fase de
vento determinísticas. Cor e vento já fazem parte do dado compacto, mas ainda
não alteram o renderer; isso evita mudar a distribuição quando GRASS-005/006
passarem a consumi-los.

## Ordem de filtros

1. máscara de corredor e densidade esparsa;
2. raycast de chão;
3. superfície estática da cena (`bg_id = BGCHECK_SCENE`);
4. água;
5. normal finita e inclinação mínima;
6. teto de 25 instâncias visuais.

A máscara roda antes do world query. Assim, uma área proibida não apenas fica
vazia como também não gera custo de raycast. O corredor central é uma fixture
de laboratório relativa ao patch, não o mapa artístico final de Hyrule Field.

No layout `ce528052`, o valor vivo de `BGCHECK_SCENE` é `0x7FFF`. O comentário
exportado em `oot_world.h` ainda cita `50`; o primeiro smoke da GRASS-003
detectou essa divergência porque todos os pisos estáticos foram classificados
como dinâmicos. O provider e o teste usam o valor confirmado em
`z64bgcheck.h`; a documentação do SDK deve ser corrigida numa tarefa do host.

## Critério verificável

Os testes sem ROM cobrem:

- bordas positivas e negativas de chunk;
- estabilidade e versionamento da seed;
- candidato reproduzível e contido no chunk;
- corredor proibido e borda esparsa;
- ausência de chão, superfície dinâmica, água, normal inválida e inclinação;
- teto visual igual ao da GRASS-002.

No runtime, o status precisa mostrar `sampled=27`, `world_queries <= sampled`,
`eligible <= 25`, `render_fail=0` e pelo menos uma rejeição de máscara no ponto
de prova escolhido. A prova visual completa continua sendo A/B no mesmo quadro.

## Limites e próxima etapa

O provider ainda emite uma draw por clump elegível porque a ABI pública
`linkspan.oot.render` v1 não oferece buffers ou instancing. A densidade não deve
ser elevada antes da GRASS-004, que precisa escolher batching/mesh combinado e
culling por distância sem criar uma API específica para grama.
