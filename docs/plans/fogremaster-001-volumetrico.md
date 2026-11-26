# FogreMaster M4 — primeiro passe volumétrico

Estado em 07/11/2026. Desenho técnico para um protótipo isolado de Shipwright e libultraship. O mod 0.2.0 continua usando o SDK do RC11.

## Contrato proposto

- O mod é dono do campo de densidade XZ, do perfil vertical, da cor, da região e dos eventos de perturbação. O host é dono dos recursos da GPU e da composição.
- A interface versionada do host recebe um snapshot com limites em coordenadas de mundo, amostras normalizadas, altura por célula e parâmetros de densidade e cor. Cada snapshot é copiado antes de retornar. A render thread consome o snapshot imutável correspondente ao frame.
- No protótipo, aceitar uma região e uma grade com tamanho limitado. Vincular a região à cena e ao dono, liberando recursos na transição, no desligamento do mod e no reset do dispositivo. O serviço anuncia suporte por backend.
- Preservar o caminho de camadas do SDK V3 para os hosts que só oferecem geometria e para a comparação A/B.

## Sequência técnica

1. **Confirmar a fronteira mundo/HUD.** Inserir um comando marcador na lista interpretada pelo Fast3D após o último draw de mundo relevante e antes de HUD, pausa ou efeitos de tela. Confirmar a ordem real por captura. O hook `oot.play.draw_end` serve de referência no game thread. As listas OPA, XLU e overlay e a captura da pausa determinam onde o marcador precisa entrar de fato.
2. **Provar profundidade amostrável no D3D11.** O backend já cria SRV para profundidade em framebuffers selecionados. Reutilizar a visão de shader no alvo do mundo, desassociando temporariamente a DSV durante a leitura. Confirmar a projeção efetivamente usada pelo Fast3D, viewport e reconstrução de posição, com uma imagem de depuração de profundidade. Começar com MSAA desativado e usar o caminho atual quando a configuração não oferecer a leitura necessária.
3. **Renderizar uma região estática.** Intersectar o raio de cada pixel com os limites da região e limitar pelo primeiro opaco. Amostrar densidade e perfil vertical com um número fixo de passos. Compor usando cor premultiplicada e a transmitância do raio. Manter o render em resolução reduzida somente após provar oclusão em terreno e paredes, e filtrar a subida de resolução usando profundidade.
4. **Trocar a grade estática pela grade 2.5D do mod.** Subir dados da CPU em resolução pequena. Comparar corrida, lâmina, projétil e explosão entre as duas formas de desenhar, com o mesmo perfil de densidade e os mesmos inputs.
5. **Medir custo separado.** Usar timestamps D3D11 antes e depois do passe, com consultas em anel lidas após ficarem prontas e descarte de amostras disjoint. Reportar mediana e P95 do passe GPU e CPU por quadro em câmera fixa. Usar o resultado para decidir o trabalho de compute, LOD e reprojeção.
6. **Expandir a compatibilidade.** Tratar o caminho com MSAA e transparências por ordem de composição, depois portar o passe para OpenGL e Metal conforme o contrato. Limpar histórico temporal em cortes, troca de cena, resize e reset de dispositivo quando a reprojeção entrar.

## Critérios da primeira prova

- Cena diurna e noturna, câmera baixa e elevada. Comparar regiões com e sem profundidade para tornar o ganho visível.
- Parede e terreno escondem a névoa atrás deles. HUD e pausa conservam suas cores e legibilidade.
- Reentrada na cena e mudança de resolução preservam o funcionamento. A rota sem mod mantém os quadros de controle no cenário automatizado.
- Medição do GPU identifica o passe individual. A referência de 50 ms por tick do RC11 mede cadência da simulação, e a CPU do processo mede trabalho somado das threads.

## Pontos verificados no RC11

- `soh/src/code/z_play.c` chama `LinkSpan_PlayDrawEnd` antes de `Play_DrawOverlayElements` e depois do ramo que captura a pausa. Isso exige verificar separadamente a captura da pausa e a montagem das listas.
- `libultraship/src/fast/backends/gfx_direct3d11.cpp` cria DSV e SRV a partir de texturas de profundidade compatíveis. O código de `GetPixelDepth` lê pontos para CPU. O passe precisa permanecer na GPU.
- `libultraship/src/fast/interpreter.cpp` escolhe o framebuffer do jogo e resolve cor MSAA. O caminho final depende de onde a profundidade do mundo permanece disponível.

## M4.1 validada — 07/11/2026

- Host e libultraship em worktrees isoladas `agent/FOGREMASTER-001-m4`, com base `ea5defb177` e `dc49904b1e`. Build MSVC Release x64 em `C:/FogM4/build`. Exe `ebccd71a…f72d7`, layout `875d1455`.
- O marcador entra na lista OVERLAY antes da cópia da pausa e dos elementos do HUD. O Fast3D copia o snapshot para um anel de 32 entradas e a lista leva apenas um ticket. O backend usa um SRV de profundidade, faz a composição no alvo corrente e restaura os bindings.
- Oclusão confirmada no CTest D3D11 WARP por profundidade sintética e visualmente no Hyrule Field no host experimental. A prova em jogo inclui dia, noite, duas alturas de câmera, HUD colorido sobre o diagnóstico de profundidade, pausa, troca de cena e reentrada após ajuste de escala interna.
- Quatro lotes de 120 amostras GPU. P50 de 0,1894 a 0,2150 ms. P95 de 0,2150 a 0,2181 ms. São timestamps do passe estático, nas condições desse runtime. CPU agregada e cadência de tick estão no recibo. A prova de compatibilidade do `FogreMaster 0.2.0` passou com o passe estático desligado.
- No runtime experimental, use `set gDeveloperTools.FogVolumeProbe 1` no Hyrule Field para ligar. Valor `0` desliga, `2` mostra a profundidade e `3` mostra o volume ignorando oclusão. O caminho experimental desenha com DirectX 11 sem MSAA.
- Próxima fatia é publicar um serviço opcional do host e enviar densidade e altura da grade 2.5D para textura. Depois comparar com as camadas do 0.2.0 no mesmo roteiro de corrida, espada, projétil e bomba.

Evidências em `logs/fogremaster-001/` com `m4-identity.json`, `m4-playtest.json`, `m4-playtest-night.json`, `m4-legacy-020-day.json` e `fogremaster-m4-comparacao.png`.

## M4.2 validada — 07/11/2026

FogreMaster 0.3.0 envia densidade e altura de uma grade de 25 × 25. O shader lê a textura durante a integração volumétrica. O impulso do giro rápido e do giro carregado, a espada no ar, o estilingue, a bomba e o AT inimigo foram observados nas provas do host experimental. O handoff reúne os recibos e os hashes.

## M5 — simulação e partículas na GPU

1. M5.1 — Migrar a atualização do campo 2.5D para compute em D3D11. Manter duas texturas alternadas para densidade e velocidade. Transferir as forças dos corpos e ataques e a máscara do terreno. Associar cada lote de forças a um tick de jogo para aplicar um impulso uma vez, mesmo com quadros de render repetidos.
2. M5.2 — Verificar direção do golpe, abertura radial, dissipação, transições e equivalência visual com o caminho em CPU. Medir upload, compute e composição em separado. Usar o campo em CPU como referência e fallback.
3. M5.3 — Adicionar partículas GPU que amostram a velocidade do campo para seguir rastros e redemoinhos. Medir contagem e custo, com limite fixo e reset em troca de cena. Avaliar injeção no volume após medir a versão sem injeção.
4. M5.4 — Medir LOD e reprojeção em escalas de render maiores, com prova de estabilidade nos cortes de câmera e reset de histórico. Expandir a compatibilidade de backend depois da prova do solver.

### Implementação de M5.1 a M5.3

- O serviço V2 recebe um snapshot final em CPU e os impulsos compostos antes e depois da advecção. O compute reaproveita o último estado GPU no tick seguinte. O snapshot inicializa uma cena nova ou recupera uma descontinuidade. A cópia em CPU permanece ativa nesta versão para essa recuperação e para o fallback.
- As partículas usam um pool GPU fixo de 96 posições com idade e vida. Um shader move as posições pela velocidade local. Um segundo shader injeta detalhes na textura que o raymarch lê, preservando a textura que alimenta o próximo tick de simulação. A mesma decisão de avanço ou reuso governa os dois efeitos.
- O caminho de partículas usa o flag opcional no fim de `ShipOotFogFlowV2`. O host lê o tamanho fornecido pelo mod para aceitar os clientes V2 anteriores. O mod expõe hotkeys de comparação para compute e partículas.

### Implementação de M5.4

- A rota V2 oferece três modos pelo CVar `gDeveloperTools.FogVolumeQuality`. Valor `0` usa resolução cheia e 16 amostras por raio. Valor `1` usa metade da largura e altura com 12 amostras e reconstrução por profundidade. Valor `2` usa oito amostras e reprojeção temporal. O host escolhe resolução cheia para a rota V1, visualizações diagnósticas ou falha ao criar os alvos reduzidos.
- A reconstrução usa filtragem bilinear quando a vizinhança é consistente em profundidade. Nas bordas, o shader escolhe o vizinho mais próximo em profundidade e verifica a oclusão. Quando nenhum vizinho representa a superfície, marcha o raio desse pixel na resolução cheia com quatro amostras. A saída mantém a composição antes do HUD. [Referência sobre reconstrução por profundidade](https://developer.download.nvidia.com/assets/gamedev/files/sdk/11/OpacityMappingSDKWhitePaper.pdf)
- O histórico usa o mesmo pixel se a câmera estiver parada. Em movimento, projeta um ponto representativo do volume na câmera anterior. O shader verifica profundidade, extensão do segmento e variação de opacidade. O host reinicializa o histórico em corte de câmera, mudança de viewport, descontinuidade de frames ou reentrada. [Referência sobre amostragem temporal volumétrica](https://www.advances.realtimerendering.com/s2014/wronski/bwronski_volumetric_fog_siggraph2014.pdf)
- No modo temporal, quadros que repetem o tick com câmera, projeção e viewport idênticos reutilizam a textura reduzida. A reconstrução segue amostrando a profundidade do quadro atual, inclusive quando atores interpolados se movem entre esses quadros.

## M6 — Compatibilidade e cobertura

1. **M6.1 — MSAA no DirectX 11.** Validado em hardware com 2× e 4×. O teste WARP também cobre 8×.
2. **M6.2 — Aumentar a leitura dos ataques.** Comparar espada, giro, projéteis e explosão com a câmera do jogo. Medir a resposta de densidade e a propagação após o último impulso. O Fogo de Din deve acionar o efeito pela sua colisão real.
3. **M6.3 — Volume no OpenGL desktop.** Compilar o shader GLSL em runtime, copiar profundidade sem leitura na CPU e compor antes do HUD. O campo vem da CPU. O MSAA lê a profundidade da amostra correspondente. Verificar o framebuffer simples e o multiamostrado, pausa e reentrada.
4. **M6.4 — Cobertura e terreno.** Deslocar a grade com Link, preservar o estado da área compartilhada e atualizar o piso ao mudar de nível. Fechar colunas submersas e bloquear a advecção lateral onde a colisão indica uma parede. Validar Hyrule Field, Kakariko Village e Lake Hylia. Cada coluna representa o piso ativo e a grade usa apenas uma altura por ponto.
5. **M6.5 — Metal.** Adiada enquanto o foco é Windows. A validação futura depende de um host e SDK macOS compatíveis e de uma GPU Apple.
6. **M6.6 — Entrega integrada.** Conferir símbolos, SDK e pacote da pasta Windows com o mesmo build. Preparar revisão da integração ao host principal e passar pelos gates de publicação.
7. **M6.7 — Configuração no jogo.** Usar o menu declarativo do Link-Span para ajustar volume, simulação, partículas, densidade, força dos ataques e qualidade. Validar a aplicação em jogo, a persistência entre sessões e a restauração dos padrões.

### Metal experimental

- O renderizador conserva cor, profundidade e stencil no passe do mundo. Compõe a névoa num passe sem attachment de profundidade e retoma o HUD com as texturas carregadas e os bindings atualizados. O shader usa a grade CPU e lê a amostra correspondente em MSAA. [Ações de load e store do Metal](https://developer.apple.com/documentation/metal/setting-load-and-store-actions) · [Metal Shading Language Specification](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf)
- Ative o passe com `gDeveloperTools.FogMetalExperimental` em uma instalação macOS isolada. Valide primeiro sem MSAA e depois com 4×. Confira oclusão em terreno e parede, giro, pausa, HUD, resize e troca de cena. O provider usa o layout exportado pelo build macOS.

## M7 — Movimento e leitura do volume

1. **M7.1 — Transporte com acúmulo.** Aplicar um fluxo de densidade por face com a mesma transferência vista por ambos os vizinhos. Reservar espaço acima da densidade de repouso para a névoa se acumular. As paredes bloqueiam o transporte em ambos os sentidos e a água fecha a coluna. [Métodos de volumes finitos](https://www.clawpack.org/fvmhp_materials/sample.pdf)
2. **M7.2 — Giro e recuperação.** Aplicar um impulso tangencial além do radial, preservar vorticidade local e amortecer a velocidade. Comparar a área liberada, as células com acúmulo e o tempo de recuperação no Hyrule Field com a 0.9.0. Usar a leitura assíncrona da textura GPU, com amostras depois que o golpe termina. [Vorticidade em GPU](https://developer.nvidia.com/gpugems/gpugems/part-vi-beyond-triangles/chapter-38-fast-fluid-dynamics-simulation-gpu)
3. **M7.3 — Aparência em jogo.** Modular o volume DirectX 11 com filamentos que seguem a velocidade local e ganham espessura onde a densidade se acumula. Comparar a câmera padrão, o período após o giro e um golpe sem alvo. O transporte físico desta etapa roda no plano XZ e o raymarch dá espessura ao volume.
4. **M7.4 — Empurrão progressivo e locais.** Distribuir a força de cada ataque por vários passos com entrada e saída graduais. Deixar o fluxo transportar a densidade e iniciar a pressão do giro perto de Link antes de atingir a borda. Expor a duração no painel e validar a persistência. Mover a névoa para Kokiri Forest, Lost Woods, sala das tochas e corredor inicial do Shadow Temple.
5. **M7.5 — Estabilidade durante movimento da câmera.** Usar no volume as matrizes interpoladas que desenham o cenário e reconstruir a posição da câmera a partir da matriz de vista. Em campos largos, manter intervalos menores nos raios longos. Verificar órbita e inclinação com Link parado.
6. **M7.6 — Transição de cobertura.** Ancorar a cobertura de Kokiri no mundo ao cruzar os desníveis da vila. Fazer as células recém-expostas ganharem densidade gradualmente, suavizar a borda do campo e reduzir o detalhe distante com uma transição contínua. Comparar o mesmo percurso no DirectX 11.
7. **M7.7 — Custo em Kokiri.** Descartar intervalos fora das alturas que as quatro células podem ocupar. Usar a integração por superfície em trechos com desnível e uma única integração em trechos planos. Repetir a subida e a volta com a mesma resolução e MSAA.

## M8 — Movimento vertical

O passo do campo calcula a elevação a partir da pressão acumulada do golpe. A densidade na faixa elevada segue o mesmo fluxo pelas faces e retorna à faixa baixa por transferência dentro da coluna. O DirectX 11 compõe as duas faixas em relação ao piso que sustenta a célula. O painel expõe **Elevação nos ataques**, de 0 a 200%, com padrão de 100%.

- Invariante de assentamento. Até quatro segundos após o impulso de referência, a densidade elevada fica abaixo de 0,003 nas células medidas. A primeira formulação desacelerava a descida em proporção direta à pouca densidade restante e deixava névoa suspensa além do limite. O teste verifica a descida, a subida progressiva, o alcance fora da hitbox e a igualdade da densidade total com a elevação desligada.
- Contrato V2. O host anuncia `LINKSPAN_OOT_FOG_FLOW_LIFT`. Um provider pode enviar o campo opcional `raised_fraction` com a mesma forma da grade. A fração vai de 0 a 0,70, inclusive. A submissão sem o campo conserva o perfil anterior.

## M9 — Borda vertical em espaços compactos

Variar a altura máxima pela posição no mundo e atenuar a densidade perto do topo. Comparar a mesma câmera na sala das tochas, verificar oclusão do chão e custo de composição.

## M10 — Continuidade da grade e das partículas

Em Lost Woods e Shadow, preencher gradualmente as faixas que entram no domínio. O host que anuncia `LINKSPAN_OOT_FOG_FLOW_DOMAIN_SHIFT` aceita deslocamentos da grade dentro da mesma geração. O campo horizontal é reinicializado com as células correspondentes à nova origem. As partículas na área compartilhada conservam posição no mundo e idade. Mudanças de sala, piso de referência ou teleporte usam uma nova geração. Conferir esses casos em jogo e no teste de compute.

## M11 — Interpolação visual do fluido

No DirectX 11, interpolar os dois estados visuais da grade e as frações elevadas usando a mesma fração das matrizes do cenário. Preservar a taxa fixa de simulação e reiniciar a interpolação em trocas de domínio. O cache de reprojeção só reutiliza um resultado quando câmera, fração do campo e extinção coincidem.

## M12 — Iluminação local do volume

Com `LINKSPAN_OOT_FOG_FLOW_LOCAL_LIGHTS`, copiar as luzes emissivas do `PlayState` para o volume. Usar a posição média da névoa visível ao longo do raio para avaliar a cor das luzes próximas. Preservar a opacidade e o corte por profundidade. Comparar a mesma tocha com a opção ligada e desligada.

## M13 — Recomposição do volume com MSAA

Avaliar a cor e a opacidade uma vez em pixels com profundidade coerente entre amostras. Manter a recomposição por amostra em bordas e superfícies que se sobrepõem. Medir os dois caminhos com MSAA 4× no mesmo percurso. Incorporar a otimização se reduzir o custo sem artefatos.

## M14 — Recuperação do rastro de Link

Relacionar a perturbação de corpo à velocidade da colisão. Ao parar, deixar a densidade voltar ao redor do personagem enquanto a profundidade oclui a geometria. Comparar as células com força ativa durante a caminhada e em repouso.

## M15 — Topo da névoa em Kokiri

Variar a altura em coordenadas do mundo, com escala maior que a grade de colisão. Normalizar a área do perfil vertical para conservar a massa óptica da coluna e manter a separação dos pisos.

## M16 — Apoios sobrepostos

Amostras abaixo de plataformas podem fornecer um segundo apoio na mesma coluna XZ. O campo inferior usa a simulação horizontal na GPU. O campo superior integra a mesma resposta de corpo e ataques na CPU. O renderer compõe as duas densidades por altura e interpola os estados visuais. O serviço V2 anuncia `LINKSPAN_OOT_FOG_FLOW_STACKED_SUPPORTS` e recebe o campo opcional `upper_cells`.

## M17 — Partículas e paredes

Usar os bloqueios das faces do campo para movimento e deposição de partículas. O movimento que atinge uma face bloqueada conserva a componente tangente. Recalcular as máscaras de deposição quando muda a topologia e reutilizá-las entre passos. Medir a preservação da névoa de fundo em ambos os lados da parede e o tempo de compute.

## M18 — Elevação na plataforma

Publicar `upper_raised_fraction` como extensão opcional de `upper_cells`. A composição interpola a elevação em ambos os pisos e preserva a densidade total de cada coluna. Verificar no shader e com explosão em Kokiri a Y=100.

## M19 — Altura livre sob plataformas

Limitar a distância de subida à altura livre até a plataforma. O perfil inferior continua conservando densidade no espaço disponível. Comparar a opacidade acima da plataforma antes e durante a força no piso inferior.

## M20 — Amostragem contínua à distância

Ampliar gradualmente o intervalo do raio de 26 para 48 unidades no volume amplo. O passe reduzido e a recomposição das bordas compartilham os mesmos intervalos. Exercitar 20, 60 e 120 FPS configurados, com MSAA e reprojeção.

## M21 — Direção da lâmina

Usar a varredura da base e da ponta da arma. O impulso muda com a posição na lâmina e com o sentido vertical da trajetória. Aplicar força aos dois apoios compatíveis e conservar o retorno gradual da névoa.

## M22 — Atmosfera ao longe

Usar a cor de neblina do cenário entre 540 e 1.120 unidades de distância em Kokiri. Atenuar a opacidade distante do volume sem alterar a densidade junto a Link. Comparar capturas na mesma câmera.

## M23 — Elevação em compute no DirectX 11

Transportar massa elevada e velocidade vertical do apoio inferior no compute do campo. A GPU recebe o impulso vertical de colisão, conserva o estado entre passos e oferece o resultado interpolado ao passe volumétrico. O apoio superior e a referência de recuperação continuam em CPU. A extensão opcional `LINKSPAN_OOT_FOG_FLOW_VERTICAL_COMPUTE` mantém o layout do SDK e permite o caminho anterior em hosts sem a flag.

- Invariante de paridade. A textura deve evoluir a partir do seu estado anterior entre inicializações. O teste substitui a densidade e a velocidade do snapshot da CPU por zeros durante passos normais e exige erro de fração abaixo de 0,0002. A composição deve dar a mesma opacidade para a mesma fração fornecida pela CPU ou pela textura de compute.

## M24 — Detalhe irregular em coordenadas de mundo

Usar duas escalas de ruído contínuo, com deslocamento pelo vento e pela velocidade local da grade. O detalhe distante perde força de forma gradual. Comparar o padrão nas mesmas câmeras de Kokiri, Lost Woods e Shadow e medir o custo no DirectX 11.

## M25 — Transição na recomposição de bordas

Ponderar a névoa reduzida pela profundidade de cada amostra. Se a pegada perder amostras compatíveis, misturar gradualmente com o cálculo local por profundidade. O caso de profundidade homogênea conserva a interpolação bilinear.

- Invariante de recomposição. Variar a diferença de profundidade em passos de 0,125 unidade deve produzir vários valores intermediários entre a estimativa reduzida e o cálculo local. O oclusor fino deve preservar alfa zero no fundo e a área visível deve continuar recebendo névoa com MSAA de 2× a 8×.

## M26 — Comparação de CPU e GPU no mesmo volume

Com `LINKSPAN_OOT_FOG_FLOW_CPU_FIELD`, publicar o snapshot de CPU para o passe V2 quando o controle de simulação GPU estiver desligado. Conservar a elevação, os apoios, a iluminação e o LOD. A opção de partículas permanece independente e usa o campo selecionado. Testar ambos os modos em DirectX 11 e carregar o pacote num host anterior sem a flag.

## M27 — Continuidade entre quadros e troca de fonte

Interpolar a extinção do volume pela mesma fração dos estados visuais do campo. A reprojeção considera a extinção já interpolada na decisão de reaproveitar a imagem reduzida. Ao alternar entre CPU e GPU na mesma grade, manter as partículas e iniciar o campo com o snapshot da fonte escolhida. Troca de domínio ou cena usa as regras de inicialização existentes.

## M28 — Borda vertical do volume amplo

Integrar uma curva cúbica com derivada zero no chão, no pico e no topo. Preservar a massa óptica da coluna e reduzir a opacidade progressivamente perto do topo. Comparar Kokiri com o perfil anterior e conferir os dois apoios com oclusão.

## M29 — Força vertical de colisores móveis

Usar o componente vertical da trajetória em cilindros, esferas e quads estreitos. Manter o impulso radial das explosões. Verificar movimentos ascendentes e descendentes no mesmo ponto XZ e comparar a solução de CPU e GPU.

## M30 — Amostragem comum nas salas menores

Usar intervalos de 14 a 32 unidades no mundo nos três caminhos do volume compacto. Reduzir gradualmente o detalhe fino no fundo de Lost Woods e Shadow. O mesmo raio e a mesma profundidade devem produzir a mesma opacidade em resolução cheia e meia resolução.

## M31 — Transição entre apoios de terreno

Usar a variação de altura ponderada pela densidade e pela distância de cada canto. Misturar o perfil conjunto e os perfis separados quando o peso de um apoio distante ainda é pequeno. Conservar o vão vazio entre apoios bem separados. Comparar a câmera fixa e a subida em Kokiri.

## M32 — Reentradas prolongadas no Windows

Repetir a subida em Kokiri, órbita, deslocamento em Lost Woods, ataques na sala das tochas, corredor de Shadow e ida a Hyrule Field. Alternar resolução cheia, meia resolução e reprojeção no mesmo processo. Registrar saídas, amostras de memória e uma passagem de controle com a névoa desativada.

## M33 — Altura irregular ancorada em Kokiri

Reutilizar o ruído em coordenadas de mundo para variar a altura do volume amplo em escala maior que a grade de colisão. Manter a massa óptica da coluna. Comparar com o padrão anterior na mesma câmera e verificar a cobertura com o volume desligado na referência.

## M34 — Separar memória privada e memória da GPU

Repetir o mesmo percurso no executável M33 com qualidade espacial fixa, MSAA 4× e alvo de 60 FPS. Medir memória privada e os contadores por processo de memória dedicada, compartilhada e comprometida da GPU. Comparar as passagens com e sem o volume e registrar o alcance da amostra.

## M35 — Iluminação volumétrica em Kokiri e validação para entrega

**Estado:** planejada. Usar o FogreMaster 0.25.0 (M33/M34) como referência local. A cena de Kokiri do remake do Switch 2 serve como referência visual para feixes, bruma em diferentes alturas e separação dos planos. [Referência de Kokiri](https://www.nintendo.com/jp/games/switch2/aa9ja/hyrule/index.html)

1. **M35.1 — Comparação de referência e pendências de teste (M7.5, M32 e M34).** Capturar a ponte e a subida de Kokiri com a câmera parada e em órbita. Fazer uma passagem com mouse físico e registrar separadamente a órbita automatizada com analógico. Repetir o teste longo de alternância de qualidade com névoa ligada e desligada no mesmo executável e pacote, com percurso, aquecimento e duração equivalentes. Registrar memória privada e memória dedicada e compartilhada da GPU ao longo das voltas para investigar a origem da diferença.
2. **M35.2 — Luz direcional e sombras na névoa.** Prototipar no DirectX 11 uma luz direcional cuja contribuição ao volume seja atenuada pela geometria que bloqueia a luz. Demonstrar, com a mesma câmera e o efeito ligado e desligado, um feixe através de uma abertura e a sombra de um obstáculo na névoa. Preservar a contribuição das tochas, o recorte pela profundidade da câmera e a composição antes do HUD.
3. **M35.3 — Bruma e leitura de distância em Kokiri.** Ajustar o perfil do volume em altura e à distância para suavizar a faixa clara ao fundo e dar contraste entre o primeiro plano e o restante da floresta. Validar a vista da ponte e a subida com a mesma câmera e iluminação. Conferir a leitura de Link e do caminho, o vão sob as plataformas e a continuidade do volume nos desníveis.
4. **M35.4 — Custo e regressão no Windows.** Comparar o P95 do passe e do quadro completo com o 0.25.0 no mesmo hardware, resolução e qualidade, com MSAA 4× e alvo de 60 FPS. Conferir as bordas com MSAA desligado, a troca de qualidade, o movimento de câmera e as reentradas. Repetir o giro e a recuperação da névoa, testar a troca entre simulação CPU e GPU e conferir o fallback. Registrar o custo antes de decidir a ativação por padrão.
5. **M35.5 — Compatibilidade e entrega (M6.3, M6.5 e M6.6).** Revalidar no OpenGL o volume CPU, MSAA, pausa e reentrada. Validar o build do host e do provider Metal e o playtest em macOS com GPU Apple. Conferir a correspondência entre pacote, SDK e símbolos, registrar os backends qualificados e passar pelos gates de integração ao host principal e publicação.
