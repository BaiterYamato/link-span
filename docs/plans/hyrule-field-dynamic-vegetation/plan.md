# Plano do mod — Hyrule Field Dynamic Vegetation

## 0. Controle

| Campo | Valor |
|---|---|
| ID do plano | `GRASS-PLAN-001` |
| Fase do plano OoT | `V` |
| Estado | `planned` |
| Jogo inicial | Shipwright / Ocarina of Time |
| Cena inicial | Hyrule Field |
| Runtime | Link-Span / ShipLua |
| Pacote | `Hyrule-Field-Dynamic-Vegetation-0.1.0.shipmod` |
| Dependências de decisão | `CEL-002`, `CEL-003`, `OOT-CORE-004`, `OOT-CORE-005` |
| Dependências de pacote | nenhuma de Unbound, NEI ou Wind Waker Style |
| Atualizado em | 2026-09-19 |

Este documento adapta o conceito “Hyrule Field Dynamic Grass & Flowers” ao
modelo atual do Link-Span. A vegetação é um mod removível e não uma feature
compilada permanentemente no fork. Código, configuração, assets e licenças
viajam no mesmo `.shipmod`; uma eventual lacuna do host só pode gerar uma
extensão genérica e versionada, nunca uma API específica para grama.

---

## 1. Objetivo e limites

Adicionar ao Hyrule Field:

- grama procedural e pequenos tufos;
- flores originais distribuídas em clusters;
- variação determinística de rotação, escala, cor e fase de vento;
- chunks, batching, frustum/distance culling e LOD;
- vento e rajadas sem física individual;
- presets gráficos, diagnóstico e desligamento completo;
- visual coerente com OoT, usando Breath of the Wild apenas como referência de
  densidade percebida e legibilidade.

Não fazem parte da primeira versão:

- colisão ou gameplay por planta;
- grama cortável, coletáveis ou drops;
- persistência de cada instância no save;
- vegetação em outras cenas;
- occlusion culling;
- física individual;
- assets extraídos de Breath of the Wild ou de qualquer ROM;
- tecnologia exclusiva de uma API gráfica ou de GPU moderna.

O sistema não cria um `Actor` por blade ou flor. No máximo poderá existir um
owner de cena/hook para o sistema inteiro; todas as plantas são dados compactos
gerados e renderizados em lotes.

---

## 2. Decisões Link-Span

1. **É um mod independente.** Instalar, atualizar ou remover o pacote não altera
   `soh.exe`.
2. **Um pacote por mod.** DLL opcional, Lua, archive, máscaras, configuração,
   documentação e licenças ficam no mesmo `.shipmod`.
3. **Sem dependência funcional de outros mods.** Unbound, NEI e Wind Waker Style
   são combinações de compatibilidade, não requisitos.
4. **Capability antes de símbolo interno.** O pacote usa serviços publicados e
   consulta capacidades. Escape hatch só pode aparecer como compatibilidade
   temporária, com fingerprint explícito e plano de remoção.
5. **Fallback portável primeiro.** Se instancing não estiver disponível de forma
   equivalente, o renderer usa mesh combinado por chunk.
6. **Host neutro.** Eventual código novo em Shipwright/libultraship deve oferecer
   batches, buffers, uniforms ou deformação genéricos; nenhuma CVar, máscara ou
   regra de Hyrule Field pertence ao host.
7. **Desligado significa vanilla.** Nenhum draw, geração, hook ativo, save
   obrigatório ou modificação persistente permanece quando o mod está off.
8. **Unidades medidas, não presumidas.** Metros do conceito original são apenas
   referência. `GRASS-001` converte chunks, LOD e distâncias para unidades reais
   do OoT com uma medição registrada.

---

## 3. Pacote-alvo

```text
Hyrule-Field-Dynamic-Vegetation-0.1.0.shipmod
├── manifest.toml
├── lua/
│   └── main.lua
├── native/
│   └── win64/linkspan_grass.dll       # somente se GRASS-001 justificar
├── assets/
│   └── hyrule-field-vegetation.o2r
├── config/
│   └── defaults.toml
├── data/
│   ├── scenes/hyrule_field.toml
│   └── masks/hyrule_field.mask
├── docs/
│   ├── README.pt-BR.md
│   └── PERFORMANCE.md
└── licenses/
```

O resultado de `GRASS-001` decide o `kind` do manifesto:

- `mod`, se Lua + serviços existentes conseguirem lifecycle, geração e draw;
- `core_extension`, se o caminho de alto desempenho exigir uma DLL carregada no
  boot.

A escolha não muda a regra principal: a implementação pertence ao pacote, não
ao executável do host.

---

## 4. Pesquisa obrigatória antes do renderer

`GRASS-001` produz
`docs/plans/hyrule-field-dynamic-vegetation/inventory-grass-001.md` e registra:

- versão e commit efetivos do Shipwright e libultraship após a Fase W;
- contrato real de `linkspan.oot.render` e seus escopos de draw;
- contrato real de `linkspan.oot.collision` para floor, normal, água e surface;
- lifecycle de cena, câmera/frustum e acesso ao tempo;
- VFS/resource factories e caminho Fast64 → archive → `.shipmod`;
- disponibilidade comum de vertex/index buffers, mesh combinado, instancing,
  uniforms, alpha test, fog, texture atlas e métricas de frame;
- equivalência entre D3D11, OpenGL e Metal;
- limites de allocations, ownership e restauração de estado;
- uma tabela “já existe / falta / fallback possível / exige RFC”.

Os nomes abaixo são candidatos de projeto, não contratos aprovados:

```text
linkspan.oot.render.instances/1
linkspan.oot.render.vertex_deform/1
linkspan.oot.world_query/1
```

Se o inventário encontrar lacuna, `GRASS-HOST-001` só poderá começar depois de:

1. demonstrar que mesh combinado e serviços atuais não atendem ao gate;
2. escrever uma RFC para uma extensão genérica e aditiva;
3. provar imagem vanilla idêntica sem consumidor;
4. definir fixtures sem ROM e matriz de backends;
5. encaixar a mudança em uma rodada de host aprovada, sem recompilação futura
   por ajuste de densidade, máscara, asset ou algoritmo do mod.

---

## 5. Arquitetura do mod

```text
scene.enter / scene.exit / frame
              │
              ▼
VegetationManager
├── SceneConfig              # Hyrule Field, presets e máscara
├── TerrainSampler           # consultas publicadas pelo host
├── VegetationGenerator      # seed e distribuição determinística
├── ChunkCache               # ownership e rebuild controlado
├── VegetationRenderer       # batches/mesh combinado/instancing
├── VegetationWind           # parâmetros de vento e rajada
├── VegetationLOD            # seleção e transição determinística
└── VegetationDebug          # contadores e visualizações
```

Fluxo:

```text
scene + chunk coordinate
        ↓
seed determinística
        ↓
candidatos X/Z
        ↓
floor/normal/surface/water query
        ↓
máscara + rejeições
        ↓
instâncias compactas
        ↓
cache por chunk
        ↓
frustum + distância + LOD
        ↓
batch de grama/flores
        ↓
linkspan.oot.render
```

Estrutura conceitual, ajustada somente após medir alinhamento e tamanho:

```cpp
struct VegetationInstance {
    Position3 position;
    PackedRotation rotation;
    PackedScale scale;
    uint16_t type;
    uint8_t colorVariation;
    uint8_t windPhase;
};
```

Não armazenar matriz 4×4 por planta quando posição, rotação e escala compactas
forem suficientes.

---

## 6. Geração, terreno e máscara

Cada chunk usa uma seed estável:

```text
hash(mod_schema_version, scene_id, chunk_x, chunk_z)
```

O schema da seed é versionado. Alterá-lo exige nota de migração visual, mas não
save por instância.

Para cada candidato:

1. gerar X/Z;
2. consultar floor, normal e surface por serviço do host;
3. rejeitar água, ausência de chão, paredes e inclinação excessiva;
4. aplicar máscara artística e exclusões;
5. escolher tipo, rotação, escala, cor e fase de vento;
6. gravar no buffer do chunk.

A máscara de Hyrule Field preserva:

- caminhos principais;
- entradas de Market, Kakariko e Lon Lon Ranch;
- água, estruturas e áreas com leitura de gameplay sensível;
- zonas vazias, baixas, médias e densas;
- clusters de 2–8 flores em vez de distribuição uniforme.

O limite de inclinação inicial do conceito (`normal.y ≈ 0.7`) é apenas hipótese.
O valor final é configurável e deve ser validado contra a convenção real das
normais do host.

Geração ocorre na entrada da cena ou sob orçamento incremental. Nunca reconstruir
o campo inteiro por frame. Troca de cena cancela trabalho, solta buffers e remove
callbacks do owner anterior.

---

## 7. Chunks, rendering e culling

O protótipo calibra uma célula equivalente a aproximadamente 16 × 16 m e uma
área de teste equivalente a 10 × 10 m. Os valores finais usam unidades do OoT.

Cada chunk contém:

- coordenada e bounds;
- seed e versão do schema;
- buffers de grama e flores;
- LOD atual e distância da câmera;
- flags visible/dirty;
- métricas de memória e draw.

Ordem de decisão por frame:

1. rejeitar cena diferente de Hyrule Field;
2. distance culling por chunk;
3. frustum culling por bounds;
4. selecionar LOD com hysteresis;
5. emitir batch por material/tipo/LOD;
6. restaurar todo estado de render no fim do callback.

Prioridade de transporte:

1. instancing genérico e comum aos backends, se já existir;
2. mesh combinado estático por chunk;
3. vários chunks no mesmo batch, se mensuração provar benefício.

É proibida uma draw call por planta. A meta inicial é no máximo uma draw por
`material + tipo + LOD + lote visível`, e não necessariamente uma por chunk se o
renderer permitir fusão segura.

---

## 8. LOD e transições

Faixas conceituais do primeiro benchmark:

| Nível | Referência | Densidade | Representação |
|---|---:|---:|---|
| LOD0 | próximo, ~0–12 m | 100% | blades e flores completas |
| LOD1 | médio, ~12–30 m | 50–65% | subconjunto determinístico |
| LOD2 | distante, ~30–55 m | 15–30% | clumps e poucas flores |
| LOD3 | além do limite | 0% | sem geometria individual |

As faixas só viram defaults depois da conversão para unidades do jogo e do
profiling. Presets Low/Medium/High/Ultra alteram densidade e distância sem mudar
a seed base.

Transições usam hash estável por instância + distância + faixa de hysteresis.
Quando houver suporte portável, usar dither; não dissolver todo o campo com alpha
blending. O teste visual rejeita popping agressivo em corrida, cavalo e câmera
livre.

---

## 9. Assets, material e vento

Todos os assets são originais:

```text
assets/vegetation/
├── models/
│   ├── grass_blade_a
│   ├── grass_blade_b
│   ├── grass_blade_c
│   ├── grass_clump_lod1
│   ├── grass_clump_lod2
│   ├── flower_white_a
│   ├── flower_white_b
│   ├── flower_yellow_a
│   └── flower_blue_a
├── textures/
│   ├── grass_atlas.png
│   └── flower_atlas.png
└── materials/
    └── vegetation
```

Regras:

- blades low-poly com silhueta ajustada e pouca área transparente;
- flor próxima com 8–20 triângulos como referência, reduzida se profiling pedir;
- atlas inicial de 256×256 ou 512×512, sem troca de textura por planta;
- cor pintada, baixa frequência, sem aparência fotográfica;
- alpha test onde necessário, evitando blending tradicional na grama;
- vertex color, fog e iluminação de cena; nada emissivo ou PBR realista;
- paleta com verdes sutis e flores brancas, amarelas e azuis;
- nenhuma textura, mesh ou animação extraída de BOTW.

O vento mantém a raiz estável e combina duas ondas simples com fase por
instância. Rajadas atravessam o campo por parâmetros globais; não existe física
individual. GPU vertex deformation é o alvo final apenas se o caminho for
genérico e equivalente nos backends. Até esse contrato existir, o protótipo pode
ser estático; não se aceita uma solução final exclusiva de OpenGL ou D3D11.

---

## 10. Configuração e diagnóstico

Se a API de menu genérica estiver disponível, o pacote registra:

```text
Enhancements → Graphics → Vegetation
```

Opções:

- Dynamic Vegetation: on/off;
- Density: Low/Medium/High/Ultra;
- Distance: Low/Medium/High/Ultra;
- Wind: on/off;
- Flowers: on/off;
- Player Interaction: off na v0.1, reservado para versão futura.

Sem API de menu, os mesmos valores ficam no TOML do pacote e a ausência de UI
não autoriza editar menus estáticos do host.

Diagnóstico de desenvolvimento:

- bounds e LOD dos chunks;
- chunks totais, visíveis e culled;
- instâncias totais e visíveis;
- draws/batches;
- tempo de geração e update no CPU;
- memória do cache;
- frame time CPU/GPU quando o host publicar a métrica;
- freeze culling e visualização da máscara.

Logging por frame é proibido em build normal.

---

## 11. Testes e orçamento

### 11.1 Sem ROM

- seed produz bytes idênticos para mesma cena/chunk/config;
- máscaras, inclinação, água e surface filters com fixtures sintéticas;
- LOD e seleção de subconjunto determinísticos;
- bounds/frustum/distance culling;
- rebuild e cancelamento de chunks;
- limites de instância, allocation failure e shutdown;
- parser de configuração e presets;
- package validation e scanner de conteúdo protegido;
- backend fixture para qualquer extensão genérica nova.

### 11.2 Playtest real

- boot sem o pacote, com o pacote desligado e ligado;
- entrada/saída repetida de Hyrule Field;
- caminhada, corrida, Epona e câmera livre;
- dia, amanhecer, pôr do sol, noite, chuva e fog;
- caminhos e entradas legíveis;
- nenhuma planta em água, parede ou estrutura bloqueada;
- LOD e culling sem popping agressivo;
- troca de scene, save/load e shutdown sem crash ou callback órfão;
- D3D11 obrigatório no Windows; build/regressão de OpenGL e Metal conforme a
  matriz do host.

### 11.3 Matriz de convivência

| Configuração | Boot | Hyrule Field | Troca de cena | Reinício | Shutdown |
|---|---:|---:|---:|---:|---:|
| Link-Span sem mods | obrigatório | baseline | obrigatório | obrigatório | obrigatório |
| Vegetation sozinho | obrigatório | obrigatório | obrigatório | obrigatório | obrigatório |
| Vegetation + Wind Waker Style | obrigatório | obrigatório | obrigatório | obrigatório | obrigatório |
| Vegetation + Unbound | obrigatório | obrigatório | obrigatório | obrigatório | obrigatório |
| Vegetation + NEI | obrigatório | obrigatório | obrigatório | obrigatório | obrigatório |
| Vegetation + Unbound + NEI + WWS | obrigatório | obrigatório | obrigatório | obrigatório | obrigatório |

### 11.4 Desempenho

Medir baseline e cada preset no mesmo save, câmera, resolução e backend. Registrar
mediana e p95 de frame time, memória, draws e tempo de geração.

Referência inicial, não promessa de densidade final:

- 1080p / 60 FPS no PC-alvo;
- área de laboratório com 100, 500, 1k, 5k e 10k blades;
- expansão progressiva até 50k–100k candidatos próximos somente enquanto o
  orçamento medido permanecer aceitável;
- hardware integrado quando disponível;
- mod desligado sem regressão mensurável fora do ruído do baseline;
- regressão acima do orçamento de 5% do plano OoT exige redução de preset ou
  justificativa aprovada, nunca ocultação do resultado.

---

## 12. Tarefas da Fase V

| Tarefa | Resultado | Depende de |
|---|---|---|
| `GRASS-001` | inventário do renderer, world query, assets e lacunas | `CEL-002`, `CEL-003`, `OOT-CORE-004`, `OOT-CORE-005` |
| `GRASS-002` | pacote mínimo e patch estático na área-laboratório | `GRASS-001` |
| `GRASS-HOST-001` | extensão genérica do host, somente se aprovada por RFC | `GRASS-001` |
| `GRASS-003` | terrain sampling, máscara e geração determinística | `GRASS-002`, `GRASS-HOST-001` se necessário |
| `GRASS-004` | chunks, cache, batching e culling | `GRASS-003` |
| `GRASS-005` | assets originais, atlas, flores e material | `GRASS-002` |
| `GRASS-006` | vento, rajadas, LOD e transições | `GRASS-004`, `GRASS-005` |
| `GRASS-007` | art pass de Hyrule Field, presets, menu e debug | `GRASS-006` |
| `GRASS-008` | profiling, matriz combinada e pacote reproduzível | `GRASS-007` |

Aceite mínimo por tarefa:

- `GRASS-001`: decisão documentada entre serviços atuais, fallback e RFC;
- `GRASS-002`: remover/desligar o pacote restaura o baseline e não altera save;
- `GRASS-003`: mesma seed gera a mesma distribuição e áreas proibidas ficam
  vazias;
- `GRASS-004`: nenhuma draw por planta e nenhum rebuild integral por frame;
- `GRASS-005`: scanner confirma assets originais e nenhuma dependência de ROM;
- `GRASS-006`: LOD e vento funcionam no caminho portável escolhido;
- `GRASS-007`: caminhos continuam legíveis e presets são reproduzíveis;
- `GRASS-008`: build, hashes, relatório de performance e playtest anexados.

`GRASS-HOST-001` é condicional. Se não for necessário, o handoff de `GRASS-001`
o marca `cancelled/not_needed` com evidência; dependências seguintes usam o
fallback aprovado.

---

## 13. Gate V

A Fase V só fecha quando:

- [ ] existe um único `.shipmod` instalável e removível;
- [ ] instalar ou atualizar o pacote não altera `soh.exe`;
- [ ] sem pacote e com o mod desligado o host mantém o baseline visual;
- [ ] Hyrule Field possui distribuição natural com caminhos preservados;
- [ ] terreno, água, paredes, inclinação e estruturas são filtrados;
- [ ] não existe Actor nem draw call por planta;
- [ ] chunks, cache, culling, LOD e vento estão ativos;
- [ ] não há reconstrução integral por frame;
- [ ] flores aparecem em clusters e todos os assets são originais;
- [ ] save vanilla não ganha dependência obrigatória do mod;
- [ ] troca de cena e shutdown não deixam callbacks ou buffers vivos;
- [ ] matriz com Unbound, NEI e Wind Waker Style passa;
- [ ] desempenho antes/depois está publicado por preset e backend validado;
- [ ] riscos e limitações reais constam do pacote e do handoff.

---

## 14. Extensões futuras

Depois do Gate V, novas tarefas podem avaliar:

- inclinação visual das blades ao redor do Link por posição publicada;
- suppression mask temporária para corte de grama;
- expansão para Kokiri Forest, Lost Woods, Lake Hylia, Lon Lon Ranch e Gerudo
  Valley, cada cena com configuração e máscara próprias;
- occlusion culling somente com profiling que prove benefício;
- data packs de espécies adicionais sem nova alteração de host.

Esses itens não podem atrasar nem enfraquecer os critérios da primeira release.

