# Handoff — FOGREMASTER-001

> **Onde estão os artefatos citados (20/11/2026).** Os caminhos `C:\FogM*` abaixo não existem mais em C:. Hoje todas as `FogM4`–`FogM24`, `FogMetal`, `GfxUnify`, `Policroma*` e `ShaderPack*` estão em `D:\Desenvolvimento\ship-lua-worktrees\playtest-artifacts\`. As junções `playable\assets` apontam para `playtest-artifacts\FogM19\playable\assets`. `C:\GfxUnify` ainda existe (cópia conferida por SHA-256 em `playtest-artifacts\GfxUnify`) até o usuário trocá-la por junção. Mapa geral em `ORGANIZACAO.md`.

## Estado

review. FogreMaster 0.25.0 em OoT Windows x64, layout `875d1455`. A pasta jogável isolada está em `C:/FogM24/playable`. O DirectX 11 simula o transporte horizontal e vertical no apoio inferior e avança 96 partículas na GPU. O apoio superior usa o campo em CPU. O modo CPU preserva o volume, os apoios e a iluminação no host compatível. A cobertura inclui Kokiri Forest, Lost Woods e o acesso ao Shadow Temple. **Esc → Mods → FogreMaster** reúne os ajustes de densidade, duração e força do empurrão, elevação, luzes e qualidade do volume. A prova em jogo da órbita usa o analógico direito. As iterações abaixo registram o histórico desde a primeira versão.

## Resultado

- Volume 2,5D com transporte horizontal e vertical em DirectX 11. O fluxo responde a deslocamento de atores, lâmina, giro, projéteis, bombas e Fogo de Din.
- Kokiri usa apoios independentes para chão e plataformas. Lost Woods e a entrada do Shadow Temple usam a grade móvel. A troca de cena invalida o histórico de renderização.
- Os modos CPU e GPU conservam as partículas ao alternar na mesma grade. A 0.25.0 usa a direção vertical dos colisores móveis e uma borda vertical mais suave em Kokiri.

## Commits

- Core de coordenação `agent/FOGREMASTER-001-plan` sobre `4465885321`.
- Mod em `agent/FOGREMASTER-001` sobre `372662f1`. Alterações locais.

## Arquivos alterados

- Core: `docs/agents/Plans.md`, claim e handoff.
- Exemplos: `oot-native/fogremaster/` com provider, grade, teste, CMake, manifesto, Lua e guia.
- Evidências e pacote em `logs/fogremaster-001/`. Host de prova `ea5defb177`, exe `fcf1d49f…a9ba07d`.

## Validação executada

Foram executados CTest da grade, WARP, testes nativos, compilação com SDK portátil, percurso por três cenas com MSAA 4×, comparação CPU/GPU e prova do caminho V1 no host anterior. A M32 executou 42 minutos de reentradas no DirectX 11 com a 0.25.0.

### Validação inicial da 0.1.0

- CMake/MSVC Release x64 usando o SDK portátil extraído, layout `875d1455`.
- CTest da grade, validador canônico do manifesto/pacote e duas compactações do mesmo staging.
- Sessões MCP diurna e noturna com o pacote final. Provas em `proof-day.json` e `proof-night.json`.

## Resultado da validação

Os dois modos conservaram apoios, iluminação e partículas no host atual. A compatibilidade com o host anterior manteve o caminho V1. A bateria prolongada fechou o processo com código 0 depois de 103 voltas.

### Resultado inicial da 0.1.0

- CTest 1/1. Cobertura de rastro, altura, corte, direção, recuperação, borda e reset.
- `FogreMaster-0.1.0-layout-875d1455.shipmod` SHA-256 `37BC4CC506BC35A00D10674FBEEE2B0A82F05B5E26AE9E8F7C5EC6774601071C`. Validador aprovou e o repack repetiu o hash.
- Dia: carga nativa, corredor de corrida visível e quatro amostras de lâmina que perturbaram a grade. O agente encontrou apenas Link e Navi no raio de 125 antes do ataque. Noite: contadores de perturbação por outros atores positivos e capturas com Stalchildren. Ambas as sessões fizeram a transição e saíram com código 0. Na repetição diurna, a captura após estabilizar o desenho em Kokiri Forest confirmou a ausência da camada.
- O primeiro build expôs declarações ausentes e o SDK portátil usa outro nome para a variável de layout. A versão final usa o alvo portátil, confere layout e tamanhos no init e resolve as três funções do catálogo público. O build a partir do ZIP é a regressão para esse contrato.
- Um ensaio de diagnóstico rejeitou `scene.events` em pre_game. A versão validada usa `game.ready` e timer para registrar a primeira ocorrência de cada contador.

## Pendências

- Identificar a origem da diferença de memória privada observada no teste prolongado com alternância de qualidade. A prova curta com qualidade fixa mediu VRAM dedicada estável.
- Fazer uma comparação física com o mouse na região da ponte de Kokiri. A órbita automatizada usa o analógico direito.

## Riscos

- A grade de 25 × 25 aproxima os apoios do terreno. A composição por profundidade conserva a oclusão de obstáculos finos na prova DirectX 11.
- O caminho V1 de hosts anteriores usa uma superfície por coluna. Os dois apoios e a iluminação em modo CPU requerem a extensão V2 do host atual.

## Próxima ação recomendada

- Conferir a órbita com mouse físico na ponte de Kokiri e ampliar a medição de memória com alternância de qualidade se a diferença persistir.

## Atualização — 07/11/2026 — medição do 0.1.0 e colisores AT no 0.2.0

- A/B em D3D11 com o RC11, mesma câmera fixa, mesma entrada e fixture diurna. Quatro sessões ON/OFF/OFF/ON, cinco janelas de 1,5 s em cada. Mediana desligado/ligado de 50,038/50,035 ms por tick de jogo e de 54,43/55,99 ms de CPU do processo por tick. Cadência perto de 20 Hz nos dois casos. CPU soma trabalho de todas as threads. Tempo de apresentação e custo isolado de GPU continuam pendentes. Recibo `logs/fogremaster-001/benchmark-010.json`.
- 0.2.0 amostra colisores AT com `AT_ON` e elemento `TOUCH_ON` antes de `Play_Update` consumir a lista, inclusive quads que entraram durante o draw. Cilindros, esferas e quads afetam a grade conforme a forma e altura. O tratamento da arma de Link segue no caminho anterior, sem duplicar o efeito.
- Build portátil MSVC x64, CTest 1/1, validador verde e repack idêntico. Pacote `FogreMaster-0.2.0-layout-875d1455.shipmod` com SHA-256 `B489F602E929FA5CB5BBFAE5FE69E7C8872B74496A18A9F79D7F19FAE6701E51`.
- Em jogo, a primeira rodada diurna registrou nove amostras de quad após os disparos de estilingue e cinco esferas após a bomba. Na noturna, 21 amostras de AT inimigo com Stalchild presente. As duas transições para Kokiri Forest fecharam com código 0. Recibos `proof-020-day-initial.json` e `proof-020-night.json`. A forma cilíndrica AT ainda precisa de prova em jogo própria.
- A repetição diurna com câmera fixa no ponto da explosão confirmou nove quads e dez esferas com o mesmo pacote. `proof-020-day.json` contém as capturas antes e durante a explosão.
- M4 tem desenho técnico em `docs/plans/fogremaster-001-volumetrico.md`. A primeira fatia é localizar o limite entre mundo e HUD no Fast3D, validar profundidade em D3D11 e desenhar um volume estático com timestamps de GPU. Os efeitos 2.5D serão transferidos depois da prova dessa composição.

## Atualização — 07/11/2026 — M4.1 com volume estático

- Host isolado em `FOGREMASTER-001-host`, base `ea5defb177`. Worktree da libultraship em `FOGREMASTER-001-host/libultraship`, base `dc49904b1e`. Ambas na branch local `agent/FOGREMASTER-001-m4`. O SDK manteve o layout `875d1455`.
- Release x64 do target `soh` terminou com exit 0. O linker x86 atingiu C1002 e o retry automático x64 terminou com sucesso. Build em `C:/FogM4/build`, log `C:/FogM4/build-soh-m4.log`, runtime em `C:/FogM4/runtime`. Identidade do exe `ebccd71a…f72d7`.
- O shader compilou em VS e PS 4.0. CTest WARP 1/1. Alfa em oclusor à frente 0, profundidade atrás 230, com oclusão desativada 230. O diagnóstico de profundidade separou os planos.
- Sessões DirectX 11 diurna e noturna fecharam com exit 0. O volume de cor fixa foi renderizado no Hyrule Field, com oclusão do terreno, HUD legível, pausa e reentrada. A rodada diurna comparou duas alturas de câmera fixas e incluiu ajuste da escala interna para 0,75 após reentrada. Quatro lotes de 120 amostras de GPU com P50 de 0,1894 a 0,2150 ms e P95 de 0,2150 a 0,2181 ms.
- A prova de compatibilidade carregou o pacote 0.2.0 no novo exe com modo volumétrico desligado. Corrida, lâmina, estilingue e bomba continuaram afetando o desenho em camadas. Transição e encerramento normais.
- Recibos `logs/fogremaster-001/m4-playtest.json`, `m4-playtest-night.json`, `m4-legacy-020-day.json` e comparação `fogremaster-m4-comparacao.png`.
- Próxima etapa é o serviço do host para conectar a grade interativa. MSAA, backends alternativos, iluminação volumétrica, partículas, LOD e reprojeção ficam depois da prova do campo dinâmico.

## Atualização — 07/11/2026 — M4.2 com volume dinâmico e ataque giratório

- O SDK opcional `linkspan.oot.fog` V1 recebe uma grade copiada pelo host por frame. O backend D3D11 sem MSAA sobe densidade e altura em uma textura `R32G32_FLOAT`, preserva a profundidade da cena e compõe antes do HUD. A simulação de densidade e velocidade permanece em CPU. A ausência do serviço aciona as camadas do SDK V3.
- A animação de giro e o estado ativo da arma acionam um impulso radial por ataque. O raio usa a extensão da lâmina quando disponível e um mínimo diferente no giro carregado. O giro aplica força para fora e a densidade volta gradualmente. A espada comum conserva o impulso direcional pela varredura.
- A captura com câmera livre do agente bloqueou o início do ataque embora o pad recebesse B. A prova final usou câmera normal e inputs do jogo. Giro rápido sem magia e giro carregado com magia registraram um impulso cada. A rodada carregada também registrou 15 amostras cilíndricas do AT, nove quads de estilingue e dez amostras esféricas da bomba. A rodada noturna registrou 25 amostras de AT inimigo.
- Host Release x64 em `C:/FogM4/runtime/soh.exe`, SHA-256 `169D0D52C993B35C2E2B152A08D15EA345865C273FF54B64FB8C043AE1461EF4`. As provas de dia e de noite carregaram o mesmo pacote, confirmaram upload 25 × 25, fizeram a transição de cena e saíram com código 0.
- Build do mod com SDK do host e com o ZIP portátil extraído. CTest da grade 1/1 e D3D11 WARP 1/1. No WARP, o alfa da grade foi 230 com densidade plena e 0 no corredor sem densidade, atrás do oclusor e abaixo do piso.
- Pacote `FogreMaster-0.3.0-layout-875d1455.shipmod`, SHA-256 `A5402BF66C21929E9E063F6DB7DE5DB0BD5E6026D973839DB094B3844BE68D12`. SDK `C:/FogM4/sdk-m42/LinkSpan-OoT-SDK-0.5.0-fog-m42-layout-875d1455-Win64.zip`, SHA-256 `D3B59ED6D439F1EF73A386F7B9E29FFD20F64FCC2391B378EEAC6ADA363BB34E`.
- RTX 3060, janela 640 × 480, escala interna 1,0. Dez lotes de 120 amostras do passe dinâmico, com P50 de 0,4454 a 0,5274 ms e P95 até 0,5386 ms. O tempo inclui upload da grade e composição GPU. Recibos `m42-proof-charged-030-day.json`, `m42-proof-quick-030-day.json` e `m42-night-030-night.json` em `logs/fogremaster-001/`.
- A 1280 × 720 na mesma GPU, dois lotes de 120 amostras deram P50 de 1,2134–1,2180 ms e P95 de 1,4950–1,5555 ms. O RC11 padrão carregou o pacote 0.3.0, manteve o desenho em camadas e registrou um giro rápido. Recibos `m42-720p-030-day.json` e `m42-rc11-fallback-030-day.json`.
- O host experimental repetiu a prova do giro com MSAA 4× e caiu para o desenho em camadas. Recibo `m42-msaa4-proof-030-day.json`. A configuração de prova foi restaurada.
- A etapa seguinte é migrar a advecção e o campo de velocidade para compute, mantendo colisores como fonte de impulsos. Partículas seguirão o campo de velocidade e terão medição separada. LOD, reprojeção, MSAA e outros backends permanecem pendentes.

## Atualização — 07/11/2026 — M5.1 e M5.2 com campo de velocidade na GPU

- FogreMaster 0.4.0 usa o serviço opcional `linkspan.oot.fog` V2. O mod compõe forças aplicadas antes e depois da advecção por célula. O backend usa duas texturas alternadas para densidade, altura ponderada e velocidade XZ. Cada tick avança uma vez. Quadros repetidos leem a mesma textura, e saltos de tick usam o snapshot em CPU.
- A prova WARP comparou 625 células por tick com a CPU. Em 63 avanços e 63 repetições, os erros máximos foram 0,0000001 de densidade e 0,0000076 de velocidade. O teste também cobriu região bloqueada, desnível, reinício e lista de desenho atrasada.
- A rodada em jogo com giro carregado, estilingue e bomba confirmou um impulso de giro, dois identificadores de fluxo após reentrada, 191 avanços e 288 reusos nos primeiros 480 quadros medidos. A rodada noturna registrou 18 amostras de ataques inimigos. Ambas encerraram com código 0.
- RTX 3060, 1280 × 720 e interpolação configurada em 60. Upload e atualização do campo tiveram P50 de 0,0573 a 0,0655 ms. A medição de CPU de processo ficou fora dessa comparação. A cópia em CPU segue ativa para equivalência, inicialização e fallback. A rodada com o mesmo 0.4.0 no host V1 confirmou o volume com campo em CPU e a mesma sequência de ataques.
- Exe do host M5.1 em `C:/FogM5/runtime/soh.exe`, SHA-256 `E65C74ABEF5AF27AB7B4E88F4E03123ED780C197B4108DB6845C4F1A5515FBAC`. Pacote `FogreMaster-0.4.0-layout-875d1455.shipmod`, SHA-256 `06884DF5C12414523F464AC47D1A608B21FDC9B500882356F2AADB323EB1229C`. SDK portátil `C:/FogM5/sdk/LinkSpan-OoT-SDK-0.5.0-fog-m51-layout-875d1455-Win64.zip`, SHA-256 `1DE3C3556D0C4D130096F09DC962E431919E47B5266BAE669BF62D418CC9DF1D`. CTest 1/1 no mod a partir do SDK extraído.
- Recibos `m51-gpu60-charged-040-day.json`, `m51-gpu60-night-040-night.json` e `m51-v1-cpu60-040-day.json` em `logs/fogremaster-001/`.

## Atualização — 07/11/2026 — M5.3 com partículas GPU

- FogreMaster 0.5.0 usa 96 partículas com posição, idade e vida próprias. O compute advecta o pool pela velocidade do campo, com vento e oscilação leve. Uma segunda etapa escreve os detalhes na textura de composição, deixando o estado da simulação disponível para o próximo tick. As células vazias conservam densidade zero. O pool acompanha a mesma cadência e reinicialização do campo.
- A flag de partículas é opcional ao final da estrutura V2. O host aceita o tamanho usado pelo 0.4.0 e desenha sem partículas nesse caso. O 0.5.0 fornece hotkeys independentes para alternar compute e partículas.
- Teste WARP 2/2. O caso de partículas moveu uma amostra em +0,2818 e −0,0910 células, confirmou detalhe de densidade 0,8709 ante 0,7020 ao longe e preservou a célula vazia em 0. CTest do mod 1/1, inclusive com o SDK portátil extraído.
- A/B no mesmo exe, Hyrule Field, RTX 3060, 1280 × 720, interpolação configurada em 60 e câmera fixa de referência. Com e sem partículas, o giro rápido registrou um impulso e a reentrada criou outro fluxo. Na rodada com partículas, os primeiros quatro lotes de GPU registraram 191 atualizações amostradas e 288 reusos. P50 de 0,0635 a 0,0870 ms e P95 até 0,0881 ms para advecção e injeção das partículas. O efeito é sutil na captura.
- Exe `C:/FogM5/particles/soh.exe`, SHA-256 `CAD6BBC3451E59FD87AD9E22050866E1554EDE3233BCCDEEDA1775293A5B4597`. Pacote `FogreMaster-0.5.0-layout-875d1455.shipmod`, SHA-256 `BB2FFA3EA709E9CBFD538F407D8C5543E47B8E210D8132C13C4E6CE443919166`. SDK `C:/FogM5/sdk-particles/LinkSpan-OoT-SDK-0.5.0-fog-m53-layout-875d1455-Win64.zip`, SHA-256 `E5320C1487D04C476AFFB17855AF3D40498BC1AD6DECEA184F6BA84A61D5917E`.
- Recibos `m53-particles-050-day.json` e `m53-without-particles-040-day.json` em `logs/fogremaster-001/`. LOD, reprojeção, volume com MSAA e outros backends seguem na próxima etapa.
- A repetição com o pacote final registrou um giro carregado, 15 amostras do cilindro da magia, nove quads do estilingue e dez esferas da bomba. A transição e a reentrada passaram com código 0. A etapa das partículas ficou até 0,0901 ms no P95 nessa rodada. Recibo `m53-full-attacks-050-day.json`. O pacote instalado e a segunda compactação têm o mesmo hash.

## Atualização — 07/11/2026 — M5.4 com LOD e reprojeção temporal

- Três modos no host D3D11 pelo CVar `gDeveloperTools.FogVolumeQuality`. O modo 0 usa 16 amostras e resolução cheia. O modo 1 usa 12 amostras e metade da largura e altura. O modo 2 usa oito amostras, histórico e reaproveitamento da textura reduzida quando o render repete o tick com câmera e projeção iguais. O pacote 0.5.0 e o SDK mantêm o mesmo contrato.
- A primeira implementação reduzida teve custo maior que a referência. A versão medida usa filtragem bilinear em superfícies contínuas, seleção por profundidade nas bordas e um raio de quatro amostras quando a vizinhança reduzida não representa o pixel. A rota temporal reaproveitou 288 dos primeiros 480 quadros medidos.
- Benchmark RTX 3060, 1920 × 1080 interno, mesma câmera e pacote. Nos dois últimos lotes de 120 amostras, o passe completo de fog teve P50 de 2,4049–2,4591 ms e P95 até 2,6911 ms no modo 0. Modo 1 com P50 de 2,1960–2,2072 ms e P95 até 2,3777 ms. Modo 2 com P50 de 1,8099–1,9814 ms e P95 até 3,4468 ms. O modo espacial é o padrão por ter o menor P95 nesse roteiro. A comparação usou `C:/FogM5/soh-lod-benchmark.exe`, SHA-256 `3D4866B0B0FCB4702100E8E54AA5D1C8518000AACED1A696C49A500E01F66DA2`.
- CTest WARP 2/2. A prova reusou a textura reduzida após mover o oclusor. O alfa ficou 0 atrás do oclusor e 230 no pixel liberado. A projeção de histórico buscou o pixel correto após deslocamento de câmera. O teste rejeitou histórico quando a geometria mudou ou a densidade caiu.
- O modo temporal passou no giro carregado, estilingue, bomba, cortes de câmera, pausa e reentrada. O resize da janela alterou o viewport de 1920 × 1080 para 1440 × 810 e reiniciou o histórico. Os três modos encerraram com código 0. Recibos `m54-cache-1080-mode0-050-day.json`, `m54-cache-1080-mode1-050-day.json` e `m54-cache-1080-mode2-050-day.json`.
- Volume com MSAA e backends adicionais ficam para a etapa de compatibilidade.
- O executável de entrega `C:/FogM5/lod/soh.exe`, SHA-256 `5A5B597E38197F6D9E7945C6A1E81D1FE395D7449F140638160F8D0E8C465638`, selecionou o modo 1 sem CVar explícito. A 720p o alvo reduzido foi 640 × 360. Giro rápido, partículas e reentrada passaram com código 0. O pacote instalado tem o hash do 0.5.0 validado. Recibo `m54-default-720-050-day.json`.

## Atualização — 07/11/2026 — M6.1 com MSAA no DirectX 11

- O shader MSAA usa a profundidade e a posição de cada amostra na composição. A passagem reduzida usa a profundidade mais próxima da vizinhança. A composição lê novamente a profundidade individual para preservar cobertura parcial nas bordas. Uma troca de contagem de amostras invalida o histórico.
- WARP confirmou 2×, 4× e 8×, em resolução cheia e com LOD. A região mista produziu alfa 114–117 após resolve, ante 230–231 na região livre e 0 atrás da região coberta. As sessões de hardware confirmaram 2× e 4× pelo framebuffer real.
- Com a 0.5.0, na RTX 3060 a 720p e câmera fixa, os últimos dois lotes do modo espacial deram P50 de 1,3379–1,3394 ms em 1× e 1,8519–1,8560 ms em 4×. P95 até 1,7418 e 2,0060 ms respectivamente. O modo temporal em 4× manteve 288 reusos em 480 quadros medidos, passou em corte, pausa, resize e reentrada e teve P50 de 1,1761–1,1965 ms nos dois últimos lotes.
- Host da comparação em `C:/FogM6/soh-msaa-baseline.exe`, SHA-256 `744EB224BDCDA96FB7C0EBA9869C4A1E3F879BE33606D0B973D73DCA795B56C1`. Recibos `m6-1x-spatial-050-day.json`, `m6-2x-spatial-050-day.json`, `m6-4x-spatial-050-day.json` e `m6-4x-temporal-050-day.json`.

## Atualização — 07/11/2026 — impacto dos golpes e verificação do fluido

- A 0.6.0 aumenta a largura do rastro da espada de 33 para 64 unidades de raio e amplia a faixa vertical da varredura. O giro abre um círculo maior, e os volumes AT e quads aplicam mais pressão na direção do movimento. A composição usa uma névoa mais densa e as partículas ganham contraste nas regiões de maior velocidade.
- Diagnóstico `gDeveloperTools.FogFlowAudit` lê a textura GPU de densidade e velocidade por cópia assíncrona. Compara ticks consecutivos e separa células que receberam força naquele tick. A queda de densidade em uma célula sem força direta confirma o transporte a partir de células vizinhas. A recuperação isolada aumentaria sua densidade.
- Prova no Hyrule Field, mesmo executável, mesma entrada, DirectX 11 com MSAA 4×, 720p e um golpe comum sem alvo. A 0.5.0 ficou em quatro células abaixo de 0,5 de densidade. Na 0.6.0, passou de quatro para 16. No tick 201, depois da última aplicação extra da espada no tick 200, 20 células sem força direta perderam densidade e cinco ganharam movimento a partir de velocidade praticamente nula. A maior perda em uma célula nesse tick foi 0,04437. O giro carregado atingiu pico de 77 células abaixo de meia densidade na 0.6.0, ante 49 na 0.5.0.
- A 0.6.0 também passou em estilingue, bomba, pausa e reentrada com código 0. A captura da espada mostra a faixa aberta pelo golpe. Recibos `m6-sword-reference-050-day.json` e `m6-sword-strong-060-day.json`.
- Exe `C:/FogM6/runtime/soh.exe`, SHA-256 `EF6635F101418AF3D5102099AACCC436C7A0374284D21D6103E9290435F7C8D3`. Pacote `FogreMaster-0.6.0-layout-875d1455.shipmod`, SHA-256 `A60AB3CDE37FB38E52ACD42AAE831B49F8BFD163DA296ECFE4B82A0E103C8EED`. CTest do mod 1/1, WARP 2/2 e validador do manifesto verdes. A instalação de teste usa o LOD espacial com MSAA 4× e o diagnóstico desligado.
- O smoke com essa configuração final passou em golpe comum, giro rápido e reentrada. Recibo `m6-default-060-060-day.json`.

## Atualização — 07/11/2026 — ataques, OpenGL e terreno na 0.8.1

- O provedor preserva densidade e velocidade no trecho em comum quando a grade muda de posição. A GPU reinicializa a partir desse estado. A corrida de 1.048 unidades no Hyrule Field registrou seis mudanças de fluxo antes da reentrada. A captura após a corrida mostra o golpe abrindo o campo longe da entrada.
- A máscara fecha colunas submersas e bloqueia o transporte lateral entre duas células quando uma parede cruza a linha que as conecta. O teste sintético confirmou que o fluxo para no lado fechado e continua em um vizinho aberto. O teste WARP compara as 625 células com o campo CPU, inclusive atrás de uma parede. A grade acompanha o piso de referência e representa uma altura por coluna.
- Em jogo, as primeiras amostras registraram 12 barreiras e 39 colunas de água. O roteiro percorreu Kakariko Village e entrou na água no Lake Hylia. A prova adicional saiu do fundo do poço em `y=-500`, subiu a escada e chegou ao piso seco em `y=110`, no mesmo epoch de cena. Ao tocar o novo piso, o campo GPU mudou do fluxo 4 para o 5. Recibo `m64-deck-ladder-081-day.json`.
- Com a câmera do jogo, o estilingue aumentou de 23 para 30 células abaixo de meia densidade entre a 0.6.0 e a 0.8.1. A bomba passou de 34 para 43. O Fogo de Din chegou a 183, ante quatro antes do lançamento. O golpe comum da 0.8.1 passou de quatro para 16 e transportou densidade em 20 células sem impulso direto. Recibos `m62-ability-reference-060-day.json` e `m64-terrain-final-081-day.json`.
- O OpenGL desktop copia a profundidade para uma textura com formato e amostragem correspondentes e desenha o volume antes do HUD. A rota usa o snapshot CPU. As rodadas com 1× e 4× passaram em giro, pausa e reentrada. Recibos `m63-opengl-1x-070-day.json`, `m63-opengl-4x-070-day.json` e `m64-opengl-final-081-day.json` para o pacote final.
- Host Windows `C:/FogM7/runtime/soh.exe`, SHA-256 `B351BF0B253114E0140A758738535D574E1C1F7AC75851BC0FB653F98848CF78`. Pacote `FogreMaster-0.8.1-layout-875d1455.shipmod`, SHA-256 `A51C221718DF52CAC98B3F8C6DB092797390D39C846873F81E9C3762418F5B9D`. SDK `C:/FogM6/sdk-terrain/LinkSpan-OoT-SDK-0.5.0-fog-080-layout-875d1455-Win64.zip`, SHA-256 `698C1518F774C24905D88544A8EF6F0F32C955F5D3D4CD03AD0F6321DE7AE3A7`. CTest do mod 1/1 pelo SDK do build e pelo SDK extraído, WARP 2/2, 2.270 símbolos públicos conferidos e repack idêntico.
- A pasta jogável com DirectX 11, MSAA 4×, LOD espacial e auditoria desligada passou no smoke de espada, giro, pausa e reentrada. O validador conferiu os artefatos e o log de carregamento. Recibos `m64-default-final-081-day.json` e `m64-playable-081-result.json`.
- O RC11 padrão carregou o mesmo pacote 0.8.1. A espada, o giro e a reentrada passaram pelo fallback em camadas, com zero submissões volumétricas. Recibo `m64-legacy-final-081-day.json`.
- Metal depende de build do host e do provider em macOS com GPU Apple. A integração ao host principal e a publicação aguardam seus gates. O pacote atual tem provider Windows x64.

## Atualização — 07/11/2026 — configuração no jogo e código Metal

- O painel fica em **Esc → Mods → FogreMaster**. As caixas alternam névoa, volume, compute e partículas. Os sliders de densidade e força vão de 25% a 200%, com padrão de 100%. O seletor de qualidade deixa o padrão do host ou escolhe resolução cheia, meia ou meia com reprojeção. Os ajustes do mod persistem em `ship.storage`.
- Alterações pelo painel confirmadas no provedor. Densidade de 60%, força de 150%, modo temporal e partículas desligadas foram recuperados no reinício. O DirectX 11 selecionou o modo 2 em 1280 × 720, com alvo de 640 × 360. O compute ficou ativo e os primeiros 480 quadros tiveram 288 reusos. A prova passou no giro, na pausa e na reentrada. Recibo `m66-menu-persistence-090-day.json`.
- O botão **Restaurar padrões** voltou aos valores de 100%, ativou as partículas e selecionou o padrão do host. Provas do menu nas sessões `20261107-225253-5c0453` e `20261107-230010-a58dee`. A captura final é `1794103263249006800-fogremaster-090-painel.png`.
- Host `C:/FogM8/playable/soh.exe`, SHA-256 `C2168223154F37EC767D26918F330456ADAD72DD99609C1C0A7D7D7555CC1859`. Pacote `FogreMaster-0.9.0-layout-875d1455.shipmod`, SHA-256 `39C1A5638F1AEB3ED23F03AFBB3B32B83024EAE62CAC527B479EF1C06B89D92C`. A instalação com os padrões passou com MSAA 4×, compute, partículas, espada, giro e reentrada. O validador aprovou arquivos e log. Recibos `m66-default-final-090-day.json` e `m66-playable-090-result.json`.
- Os serviços fog V1 e V2 entram depois dos serviços existentes na política nativa. O fixture do SDK verifica as duas versões. CTest do mod 1/1 com o SDK local e com o portátil, WARP 2/2 e testes de engine e mod independente 2/2.
- O backend Metal recebeu um passe MSL com profundidade e entrada CPU para 1× e MSAA. Ele conserva os attachments para retomar o desenho do HUD. O CMake gera o manifesto macOS e o caminho `provider/fogremaster.dylib` para esse alvo. O passe exige `gDeveloperTools.FogMetalExperimental=1`. As assinaturas do backend foram conferidas no Metal-cpp usado pelo host. O compilador Metal para Windows está no portal autenticado da Apple. Build do host e do provider em macOS, compilação do MSL e playtest em GPU Apple continuam pendentes. [Metal Developer Tools](https://developer.apple.com/metal/tools/)

## Atualização — 08/11/2026 — M7 com fluxo e acúmulo na 0.10.0

- O transporte de densidade usa as faces entre células. A densidade de repouso de 0,60 abre espaço para acúmulo. O giro acrescenta força tangencial ao impulso radial. O campo amortece a velocidade e sustenta a rotação local enquanto o rastro fecha. No DirectX 11, o raymarch dá mais espessura às regiões comprimidas. O campo físico tem dois eixos horizontais e um piso por coluna.
- A comparação rodou no Hyrule Field, com o mesmo executável, câmera padrão, DirectX 11, 1280 × 720, MSAA 4× e LOD espacial. O giro atingiu 77 células abaixo de meia densidade na 0.9.0 e 99 na 0.10.0. No tick 520, após o giro, foram 4 e 91, respectivamente. A 0.10.0 registrou 61 células sem impulso direto acima de 120% da densidade de repouso nesse tick. O golpe comum passou de 13 para 19 células e transportou densidade em até 38 sem impulso direto. O Fogo de Din atingiu 191 e consumiu magia. Estilingue, bomba e reentrada passaram. Recibos `m72-reference-final-090-day.json` e `m72-vortices-final-0100-day.json`.
- Na RTX 3060, com auditoria desligada, o campo GPU teve P95 de até 0,1106 ms. A pasta jogável passou em espada, giro rápido, pausa e reentrada. O OpenGL com MSAA 4× passou em volume CPU, giro, pausa e reentrada. Recibos `m72-playable-final-0100-day.json` e `m72-opengl-final-0100-day.json`.
- CTest do mod 1/1 com SDK local e SDK final extraído, WARP 2/2 e CTest do engine e mod independente 2/2. Em 63 passos de WARP, a maior diferença de densidade entre CPU e GPU foi 0,0000004. O SDK anuncia vórtices por feature bit e mantém o layout `875d1455`. Clientes anteriores mantêm o solver original.
- Host `C:/FogM9/playable/soh.exe`, SHA-256 `1EFFAB42DF6CD655F0B60B83642AF1802F8A17D23C6E1540E7E46CA9530EE880`. Pacote `FogreMaster-0.10.0-layout-875d1455.shipmod`, SHA-256 `36E8A3DFBFBAB2426B9D01A893FEF17B3F6406C5CF5B3F4879528A671969E6D7`. SDK `C:/FogM9/sdk-final/LinkSpan-OoT-SDK-0.5.0-fog-0100-layout-875d1455-Win64.zip`, SHA-256 `63437180A392826109E941BE75F2A892E28D0DD9CDCC47AB8D8FEF4332210555`. O validador aprovou exe, símbolos, pacote e log de carregamento. Recibo `m72-playable-0100-result.json`.
- O vídeo `C:/FogM9/comparativo-giro.mp4` reúne capturas reais da janela do jogo nas duas versões, sem interpolação de movimento. Recibos `m73-video-090-day.json` e `m73-video-0100-day.json`.

## Atualização — 08/11/2026 — M7.4 com empurrão progressivo na 0.11.0

- O provider usa a trajetória da arma e os colisores AT para agendar pressão. A força entra e sai gradualmente. No giro, o impulso chega primeiro às células perto de Link. O transporte por faces leva densidade para além da hitbox. A fila mantém as células do trecho compartilhado durante o deslocamento da grade e descarta pressão ao trocar de piso, sala ou cena. Os objetos imóveis, como as tochas, ocluem o volume pela profundidade do render.
- **Duração do empurrão (ms)** oferece 150 a 1.000 ms, em passos de 50 ms, com padrão de 450 ms. A força continua independente. O menu aplicou 1.000 ms e o provider carregou a preferência no reinício. A entrega usa os valores padrão.
- O roteiro passou em Kokiri Forest, Lost Woods, sala das tochas do Graveyard (sala 0) e corredor do Shadow Temple (sala 2). A leitura da GPU parou no restante do cemitério e no Hyrule Field. A reentrada em Kokiri iniciou outro fluxo. O giro de 1.000 ms passou de 11 para 78 células abaixo de meia densidade, com até 44 células de acúmulo fora da aplicação direta de força. Espada, estilingue, bomba e Fogo de Din passaram. Recibos `m76-push-slow-0110-day.json` e `m76-push-playable-0110-day.json`.
- CTest da grade 1/1 e WARP 2/2. O teste da grade verificou início da pressão pela borda interna, acúmulo além da hitbox e a diferença entre 150 e 1.000 ms. No WARP, a diferença máxima de densidade CPU/GPU foi 0,0000013 em 63 passos.
- A versão usa o executável e o SDK da 0.10.0. Pasta jogável `C:/FogM10/playable`, com DirectX 11, MSAA 4×, meia resolução e auditoria desligada. Pacote `FogreMaster-0.11.0-layout-875d1455.shipmod`, SHA-256 `B074DB0D7C368F91C0CFC2ACCA7E063A116B1292D42CE34516FAA5EC8AF5C84B`. O repack coincidiu. O validador aprovou os artefatos e o log de carregamento. Recibo `m76-playable-0110-result.json`.
- O vídeo `C:/FogM10/comparativo-duracao.mp4` mostra a mesma sala e o giro com 450 e 1.000 ms.

## Atualização — 08/11/2026 — cobertura da vila de Kokiri na 0.11.1

- A grade de Kokiri passou de 768 para 1.920 unidades de lado. O piso é amostrado numa faixa maior de alturas e as células onde a água cobre o chão usam a superfície da água. Lost Woods e a entrada do Shadow Temple usam o espaçamento de 32 unidades.
- A câmera fixa mostrou a névoa da 0.11.1 alcançar o caminho, a margem e as plataformas do lago. Capturas `05-overlook.png` nas sessões `C:/FogM11/evidence/20261108-104141-51eb9b` e `C:/FogM11/evidence/20261108-104211-63e074`. O roteiro passou em espada e giro em Kokiri, saída para Lost Woods, corredor do Shadow Temple e reentrada em Kokiri.
- CTest da grade 1/1 e WARP 3/3. A grade de 80 unidades teve erro máximo de densidade de 0,0000001 na comparação CPU/GPU. Pasta jogável `C:/FogM11/playable`, mesmo executável da 0.11.0. Pacote `FogreMaster-0.11.1-layout-875d1455.shipmod`, SHA-256 `D4113CBA24F03D2C0886950364AE995DF0B2B740349F7CAA33079E2891F3AB3E`.
- Artefatos e log de carregamento aprovados no recibo `m77-playable-0111-result.json`.

## Atualização — 08/11/2026 — sincronização com a câmera interpolada

- O host usava a câmera do passo do jogo para a névoa, enquanto o cenário podia usar matrizes interpoladas. O ticket do volume agora carrega as chaves das matrizes de vista e projeção. O interpretador consulta as mesmas substituições que desenham o cenário e inverte a base de vista para reconstruir a câmera do quadro atual.
- Em grades largas, os raios longos usam intervalos menores em unidades do mundo e integram a largura real do último intervalo. Isso reduz a variação de opacidade por subamostragem durante o giro da câmera.
- A prova rodou com Link parado em Kokiri Forest, Free Look no analógico direito, 60 FPS, 1920 × 1012, MSAA 4× e meia resolução. A versão corrigida passou na órbita, na inclinação e nas transições para Lost Woods e Shadow Temple. WARP 3/3, catálogo de símbolos 1/1 e validação da pasta aprovada.
- Pasta jogável `C:/FogM12/playable`, mesmo pacote FogreMaster 0.11.1. Executável SHA-256 `3E9DE97797BD4C0C20507ED76F3EC129A7970AF56A7AD9AF5AAB7E9CC7502E43`. Recibo `m78-camera-playable-result.json`.
- O vídeo `C:/FogM12/comparativo-camera.mp4` compara a órbita nas sessões `20261108-120135-f01683` e `20261108-120243-73c8b8`. Nos quatro lotes de 120 amostras, o maior P95 do passe de fog passou de 4,55 para 5,80 ms.

## Atualização — 08/11/2026 — faixas junto à ponte de Kokiri

- No DirectX 11, a grade larga integra um perfil contínuo de altura por intervalo. A passagem reduzida e a recomposição nas bordas usam a mesma amostragem. O detalhe da densidade fica no plano do chão e tem contraste mais baixo. O teste WARP confirmou opacidade a ±1 nível de alfa em quatro alturas de câmera. A suíte passou 3/3.
- Comparação na ponte com Link parado, resolução 1920 × 1012, MSAA 4× e câmera configurada a 60 FPS. O analógico percorreu a mesma órbita e inclinação nas sessões `20261108-120243-73c8b8` e `20261108-121830-766b95`. A automação de mouse moveu o cursor, mas o jogo manteve a câmera parada. O vídeo lado a lado está em `C:/FogM13/comparativo-ondas.mp4`.
- Pasta jogável `C:/FogM13/playable`, pacote 0.11.1. Executável SHA-256 `EFC8EE447E32B478A1A0A5B80BC062EBE09B38EDC29EA2A9DE477D2C37EFFFB5`. Artefatos, símbolos, carregamento e transições passaram. Recibo `m79-fog-waves-playable-result.json`.

## Atualização — 08/11/2026 — separação de alturas na escada de Kokiri

- Em campos largos no DirectX 11, quando as alturas das células vizinhas divergem mais que metade da espessura da camada, o shader avalia a névoa de cada superfície antes de interpolar a densidade. Isso retira a rampa artificial entre o chão e a plataforma. Os trechos com pequenas diferenças de altura conservam a interpolação suave.
- WARP 3/3. A prova com dois pisos registrou alfa 254 em cada camada e zero na altura intermediária. O playtest reproduziu as rampas na escada indicada e comparou os mesmos ângulos alto, oblíquo e baixo. Sessões `C:/FogM14/evidence/20261108-131130-3d3395` e `C:/FogM14/evidence/20261108-131631-baa199`. Lost Woods e Shadow Temple passaram no smoke.
- Pasta jogável `C:/FogM14/playable`, pacote 0.11.1. Executável SHA-256 `F0EBEF2A7F4CB5660AD43EED357CE31109911C08F0FBEA01EEAA283DEE75F8AE`. O maior P95 do passe de névoa nas sessões a 1920 × 1012 e MSAA 4× foi 5,10 ms antes e 7,18 ms depois. Artefatos e símbolos aprovados. Recibo `m80-fog-supports-playable-result.json`.

## Atualização — 08/11/2026 — transições suaves na 0.12.0

- Em Kokiri, o campo começa ancorado na vila e a faixa de alturas fica fixa no espaço. Cruzar um patamar deixa de recalcular a grade. As células que entram em um deslocamento do campo nascem com densidade zero e recuperam névoa ao longo da simulação. A borda de 320 unidades usa uma curva suave.
- A densidade sobe gradualmente na entrada de uma cena ativa. Ao desligar pelo painel, a contribuição decai antes de o campo parar. O DirectX 11 mantém a camada geral e reduz a modulação visual progressivamente entre 420 e 980 unidades da câmera.
- A mesma caminhada no DirectX 11 percorreu a subida de 80 unidades e voltou pelo desnível. No trecho de Kokiri, a GPU registrou quatro inicializações na 0.11.1 e uma na entrada na 0.12.0. Lost Woods e Shadow Temple também passaram. Comparativo `C:/FogM15/comparativo-transicao.mp4`. Sessões `20261108-140344-94b203` e `20261108-140437-782461`.
- CTest da grade 1/1, WARP 3/3 e validação do pacote e da pasta jogável aprovados. No percurso a 1920 × 1012 com MSAA 4×, o maior P95 do passe de névoa passou de 6,54 para 7,52 ms.
- Espada, giro e reentrada também passaram com a pasta final. Recibo `m81-fog-seamless-attacks-0120-day.json`.
- Pasta jogável `C:/FogM15/playable`. Executável SHA-256 `F4A9333545AC0F8738E24EDE6626D2EADB05127B71F04C2CB526D0C7D3302A6B`. Pacote `FogreMaster-0.12.0-layout-875d1455.shipmod`, SHA-256 `99925FE164FC94BACAA14799091FC5A4B61AE73B353EDF2FEE26A2E38AF8BF69`. Recibo `m81-fog-seamless-playable-result.json`.

## Atualização — 08/11/2026 — custo em Kokiri, elevação e topo suavizado

- A M7.7 calcula limites de altura por conjunto de quatro células. A grade larga descarta passos fora desses limites e calcula um único perfil onde os pisos estão próximos. O teste WARP conservou alfa 254 no chão e na plataforma e zero entre os dois. Sessões `C:/FogM16/evidence/20261108-142118-e0575e` e `C:/FogM16/evidence/20261108-142208-848b3b`. No mesmo trajeto de Kokiri a 1920 × 1012, MSAA 4× e meia resolução, o maior P95 entre quatro lotes de 120 amostras caiu de 6,86 para 6,11 ms.
- A M8 transfere densidade entre duas faixas por coluna e preserva o total. O CTest da grade verificou subida gradual, transporte para fora da hitbox e assentamento em até quatro segundos. WARP verificou alfa acima da faixa baixa de 0 para 249 e manteve o alfa integrado na coluna em 200.
- A 0.13.0 passou no percurso com espada, giro, projétil, bomba e Fogo de Din no DirectX 11. O giro registrou 677 por mil no diagnóstico de elevação. Lost Woods, Kokiri, corredor e sala das tochas do Shadow Temple foram exercitados. O mesmo host também carregou a 0.12.0 e passou no roteiro. Comparativo com explosão em câmera fixa `C:/FogM17/comparativo-elevacao.mp4`.
- Pasta jogável da M8 `C:/FogM17/playable`. Executável SHA-256 `F8291CE9B88B7E6FD7416E6345744C69499BA0940172A5469830C498D041F92D`. Pacote `FogreMaster-0.13.0-layout-875d1455.shipmod`, SHA-256 `3F0780AA1691F98A30E9D9FBD2CC448D9BF02DDEADC24DC9B61D946E531CDACD`. O repack coincidiu, o SDK portátil compilou o provider e o validador aprovou os artefatos e o log. Recibo `m8-vertical-playable-result.json`.
- A M9 varia a altura do topo pelo espaço do mundo e usa uma transição cúbica no perfil compacto. A câmera fixa na sala das tochas mostrou a parte alta das tochas mais clara. A comparação está em `C:/FogM18/comparativo-borda.png`. WARP 3/3 e sessão `20261108-144041-4b5e82` em `C:/FogM18/evidence`. P95 máximo dos quatro lotes a 1600 × 900 passou de 3,53 para 3,98 ms. Nas três janelas posteriores, ficou entre 2,95 e 3,22 ms.

## Atualização — 08/11/2026 — continuidade, interpolação e luzes

- M10 na 0.14.0. Em Lost Woods, a grade deslocou três células de 32 unidades na mesma geração, com `keep_particles=true`. A sessão `C:/FogM19/evidence/20261108-144941-b9f823` passou no restante do roteiro. No WARP, a partícula mantida teve deslocamento zero no mundo e conservou idade de 0,55 s. A substituta começou em 0,00 s. Pasta jogável `C:/FogM19/playable`, pacote SHA-256 `EA517B497363E5A7EA5BFCE34F2A31529851B1C5C7EF336868D294C306334F83`. Recibo `m10-particles-playable-result.json`.
- O painel aplicou elevação de 50% na interface real. O diagnóstico registrou o valor imediatamente e ao reiniciar. O teste devolveu a cópia isolada para 100%. Captura em `C:/FogM18/evidence/20261108-144701-86b286/1794160076656953700-fogremaster-panel.png`.
- M11 na 0.15.0. A GPU interpolou densidade, altura ponderada, velocidade e detalhes de partículas entre os passos. A faixa elevada seguiu a mesma fração. A subida e os ataques passaram em `C:/FogM20/evidence/20261108-150227-21f5e9` e `20261108-150303-adc611`. Em uma comparação a 60 FPS, 1920 × 1012 e MSAA 4×, o maior P95 do passe subiu de 6,42 para 7,95 ms. A automação do mouse moveu o cursor com yaw fixo em 139,97 graus e não reproduziu a órbita física.
- M12 na 0.16.0. A opção de iluminação local amostra luzes pontuais emissivas do jogo. Na sala das tochas, a tocha nativa de ID 94 tingiu a névoa próxima ao ser ligada a opção. Sessões `C:/FogM21/evidence/20261108-150911-169a8a` e `20261108-150938-e5f1ad`. Comparativo `C:/FogM21/comparativo-tocha.png`. WARP 3/3, com alfa de 228 no volume e zero atrás do oclusor em ambos os modos.

## Atualização — 08/11/2026 — MSAA, rastro e pisos sobrepostos

- M13. O cache de composição reutiliza um resultado por pixel onde as amostras MSAA têm profundidades próximas. No WARP, a borda mista conservou alfa 117 em 2×, 4× e 8×. Nas sessões pareadas em `C:/FogM22/evidence`, a mediana das medianas de recomposição foi de 2,41 ms sem cache e 1,87 ms com cache. Os maiores P95 do passe total foram 6,49 e 5,28 ms na primeira dupla, e 7,38 e 7,60 ms na segunda.
- M14 na 0.17.0. A auditoria da GPU registrou força nas sequências repouso, caminhada e repouso de 4, 6 e 4 células na referência e de 0, 6 e 0 na candidata. O smoke de espada, giro, projétil, bomba e Fogo de Din passou. Sessões `C:/FogM23/evidence/20261108-151613-a3fa12`, `20261108-151645-0cc15a` e `20261108-151903-b8794c`.
- M15. A coluna larga conservou alfa 179 quando a altura passou a variar pelo mundo. As quatro vistas fixas da escada e da ponte e as transições para Lost Woods e Shadow passaram em `C:/FogM24/evidence/20261108-152128-a55db7` e `20261108-152206-df3dae`.
- M16 na 0.18.0. A consulta estática encontrou 23 colunas de Kokiri com pisos separados por pelo menos 54 unidades. O renderer recebeu 33 apoios sobrepostos em jogo. O teste DirectX 11 registrou alfa 255 no chão e na plataforma e zero no vão. A captura oblíqua mostra cobertura adicional perto do pé da escada e preserva o volume acima. Comparativo `C:/FogM24/comparativo-debaixo-plataforma.png`. Sessões `20261108-153234-640923` e `20261108-153300-f22d0b`.
- M17. As partículas conservam a componente tangente numa face bloqueada. No WARP, a densidade do detalhe ficou em 1,1542 antes da parede, com 0,7020 de base no lado oposto. A implementação inicial elevou a mediana do compute de partículas de aproximadamente 0,035 ms para 0,22 ms. As sessões `20261108-153914-e375b1` e `20261108-153951-d761b2` passaram pelo mesmo percurso. O cache das máscaras de faces mantém a prova WARP e aguarda medição em hardware.
- M18 na 0.19.0. O shader registrou alfa de 0 para 246 acima da plataforma durante a elevação. Em Kokiri, a bomba no piso a Y=100 registrou `decklift=427` com 33 apoios sobrepostos. Sessão `C:/FogM24/evidence/20261108-154614-17846e`. O pacote SHA-256 é `8DD91AD84A03BAAE1BF82B395434F3A38491F37535E3702B167FB500588CD966`.

## Atualização — 08/11/2026 — distância, lâmina, atmosfera e elevação GPU

- M19. No teste DirectX 11, o alfa acima do apoio superior ficou em 244 antes e durante o impulso inferior. A limitação pela altura livre preservou o volume acima da plataforma.
- M17 e M20. Na matriz `C:/FogM24/matrix-q*.log`, os alvos configurados de 20, 60 e 120 FPS passaram na órbita com Link parado e nas três cenas. A meia resolução a 60 FPS e MSAA 4× registrou mediana de aproximadamente 0,065 ms no compute de partículas com cache de faces, ante 0,22 ms na referência. O modo com reprojeção também passou.
- M21 na 0.20.0. Os testes de grade verificaram que uma varredura ascendente levanta mais névoa que a descendente e que a força depende da posição ao longo da lâmina. Espada, giro, estilingue, bomba, Fogo de Din e reentrada passaram em `C:/FogM24/evidence/20261108-162321-782c6a`.
- M22 na 0.21.0. O DirectX 11 registrou a cor distante de Kokiri `(0,784, 0,784, 0,588)`. WARP manteve a opacidade próxima e baixou o alfa distante de 228 para 211. Comparativo `C:/FogM24/comparativo-atmosfera.jpg`, sessões `20261108-162917-1e3bd9` e `20261108-162958-8af0b3`.
- M23 na 0.22.0. CTest da grade 1/1 e WARP 3/3. Após 63 avanços, a maior diferença de massa elevada foi de aproximadamente 0,0000001 e a de fração, de 0,0000002. A composição DirectX 11 produziu alfa 249 com ambas as fontes. O jogo confirmou a passagem pelo compute vertical, os ataques, o deslocamento da grade e a reentrada. Sessão `C:/FogM24/evidence/20261108-164140-42db14`.
- Exe M23 SHA-256 `B15EE76CF03AAE824AD3C429ADBAD02561416FB2136A0DB70596D3BB9877337E`. Pacote SHA-256 `C18D3BCE22992AABFEE380DFD41D1FD558D37384697A62145B6B28DAFBCA94CF`. Recibo `logs/fogremaster-001/m23-gpu-vertical-playable-result.json`.

## Atualização — 08/11/2026 — detalhe de mundo, LOD e seleção da simulação

- M24. O shader DirectX 11 passa a usar dois tamanhos de detalhe irregular preso às coordenadas do mundo, com vento contínuo e deformação pelo campo de velocidade. No teste WARP, o mesmo raio produziu alfa 164 em dois pontos da tela e alfa 205 após mudar o vento. As câmeras pareadas em Kokiri, Lost Woods e Shadow estão em `C:/FogM24/comparativo-detalhe.jpg`. A órbita percorreu de 139,97 a 76,72 graus com Link parado nos dois builds.
- M25. A recomposição mistura gradualmente as amostras reduzidas com o cálculo de borda. No WARP, a mudança de alfa 89 para 235 teve salto máximo 26 a cada variação de profundidade de 0,125 unidade. O alfa da borda com MSAA permaneceu 117 em 2×, 4× e 8×. A primeira versão elevou a mediana da recomposição de 1,48 para 2,57 ms no percurso. A seleção pela melhor profundidade, com transição pelo peso espacial, baixou a mediana para 1,67 ms. O maior P95 do passe inteiro ficou em 6,80 ms, ante 6,83 ms na referência M24. Sessões `20261108-164927-709647`, `20261108-165513-753fd3` e `20261108-170254-748dbe` em `C:/FogM24/evidence`.
- M26 na 0.23.0. O campo em CPU e o solver em GPU passaram em Kokiri e na sala das tochas. Os dois registraram 33 apoios, luzes, LOD espacial e 96 partículas. O caminho CPU usou snapshots V2. O caminho GPU registrou avanços do solver horizontal e vertical. Sessões `C:/FogM24/evidence/20261108-170144-16803e` e `20261108-170219-0705c8`. Pacote SHA-256 `A269B96D4AE630E0F44484CC3065CF124D70A42CB32F7A42E3CA2F1E9694251D`.
- O pacote 0.23.0 também carregou no executável M22. Com compute desligado, o volume usou V1 como previsto. Sessão `C:/FogM24/evidence/20261108-170423-4559c1`.

## Atualização — 08/11/2026 — opacidade entre quadros e colisores verticais

- M27 na 0.24.0. A troca CPU e GPU pelo painel conservou o fluxo 2 e registrou `keep_particles=true` nas duas direções. A entrada de Kokiri registrou extinção intermediária 0,000659 entre 0,000421 e 0,001611. A sessão também desligou e religou o volume pelo painel. Vídeo `C:/FogM24/transicao-no-painel.mp4`, sessão `20261108-171821-c41e54`.
- M28 na 0.25.0. O perfil amplo caiu de alfa 32 para 9 e zero na borda superior. A coluna variada conservou alfa integrado 179 e o vão entre pisos continuou em zero. As câmeras pareadas e as transições passaram em `C:/FogM24/evidence/20261108-172457-21d687` e `20261108-172535-ff0292`.
- M29 na 0.25.0. CTest 1/1 e WARP 3/3. A prova de colisor ascendente e descendente manteve a mesma massa total com transferência vertical diferente. Em jogo, espada, giro, estilingue, bomba, Fogo de Din, deslocamento da grade e reentrada passaram na sessão `C:/FogM24/evidence/20261108-172614-8c9f78`. Pacote SHA-256 `F80AD72956DBD456C0A77CA1E08836B42B973F692A1C3FDDF4DA6945DACC1DDE`.
- M30. WARP registrou alfa 164 no mesmo raio em resolução cheia e meia resolução. A órbita com Link parado, Lost Woods e Shadow passaram com MSAA 4×. A caminhada em Kokiri subiu de Y=-80 até Y=0 e voltou pelo desnível. Vídeo em `C:/FogM24/evidence/20261108-173426-2579f4/giro.mp4`.

## Atualização — 08/11/2026 — emendas de terreno e reentradas

- M31. WARP conservou alfa 169 dos dois lados da emenda ao variar a posição de amostragem em 0,5 unidade. A área entre dois apoios distantes ficou em alfa zero. O roteiro no DirectX 11 passou com a órbita em Kokiri e as entradas de Lost Woods e Shadow. Sessão `C:/FogM24/evidence/20261108-173949-3769ba`.
- Exe M31 SHA-256 `933539D06F5FEBC56A1FCA2A835FC35B649B74321E93DB0B4492C6FF58476533`. O validador conferiu o executável, os símbolos e o pacote carregado. Recibo `logs/fogremaster-001/m31-terrain-blend-playable-result.json`. CTest nativo 2/2. O SDK portátil correspondente compilou o mod e passou no CTest 1/1.
- M32. Foram 103 voltas em 2.526,38 s alternando os três modos de qualidade, com MSAA 4× e alvo de 60 FPS. O processo encerrou com código 0. Após excluir três voltas de aquecimento, as medianas de memória privada foram 982,45 e 1.057,45 MiB nas duas metades. Sessão `C:/FogM24/evidence/20261108-174138-1c7423`.
- O controle completou 94 voltas em 2.302,84 s e fechou com código 0. Ao igualar as duas sessões nas primeiras 94 voltas e excluir as três de aquecimento, a variação entre as medianas das metades foi +71,2 MiB com névoa e +12,6 MiB com ela desativada. A prova ativa usou o executável M31. O controle usou M33 com o passe de névoa desativado. Sessão `C:/FogM24/evidence/20261108-183429-acc56c`.

## Atualização — 08/11/2026 — versão jogável Windows da 0.25.0

- M33. O ruído ancorado no mundo variou o alfa da parte superior entre 28 e 41 no WARP. O alfa integrado ficou em 179. O conjunto WARP passou 3/3. A comparação desligado, M31 e M33 mantém as mesmas duas câmeras em Kokiri. Arquivo `C:/FogM24/comparativo-cobertura-kokiri.jpg`.
- A matriz em hardware exercitou os alvos de 20, 60 e 120 FPS, MSAA 2×, 4× e 8×, os três modos de qualidade e a órbita com Link parado. Na passagem a 60 FPS configurados e MSAA 4×, o maior P95 do passe foi 7,23 ms na comparação de cobertura e 8,52 ms no roteiro de matriz em meia resolução. Recibo `C:/FogM24/m33-quality-sweep.log`.
- O mesmo giro em Shadow registrou no tick 668 um total de 43 células abaixo de meia densidade em 450 ms e 22 em 1.000 ms. As duas sessões chegaram a 71 células no tick 690. O percurso também exercitou a espada e confirmou o deslocamento e a reentrada. Comparativo `C:/FogM24/comparativo-empurrao-025.mp4`.
- A subida de Y=-80 a Y=0, a volta pelo desnível, Lost Woods e o corredor de Shadow passaram no executável final. Sessão `C:/FogM24/evidence/20261108-183306-51af70`.
- Exe SHA-256 `95464A43BDBA22E738211180C00F9106C64BD2F187B22020D3E593490C7D2CD7`. Pacote SHA-256 `F80AD72956DBD456C0A77CA1E08836B42B973F692A1C3FDDF4DA6945DACC1DDE`. O repack coincidiu. O SDK ZIP correspondente tem SHA-256 `33F1380DE506E123B083F81E813692036C1A7550A78E36B3F56A91E40948BCF4` e compilou o mod com CTest 1/1. Recibo `logs/fogremaster-001/m33-world-bank-playable-result.json`.

## Atualização — 09/11/2026 — memória com qualidade espacial fixa

- M34. Duas passagens no executável final com qualidade espacial fixa, MSAA 4× e alvo de 60 FPS. Cada passagem fez 15 voltas em cerca de 372 s e saiu com código 0. Após três voltas de aquecimento, o uso dedicado da GPU ficou entre 159,3 e 160,7 MiB com névoa e entre 129,4 e 129,7 MiB sem névoa. A memória compartilhada variou nas duas passagens.
- A mediana da memória privada passou de 947,25 para 943,00 MiB com névoa e de 853,80 para 853,95 MiB sem névoa. As passagens curtas com configuração fixa não reproduziram o crescimento visto na bateria com alternância. A origem do crescimento prolongado permanece em investigação. Logs `C:/FogM24/fixed-memory-on.log` e `C:/FogM24/fixed-memory-off.log`.
- A pasta `C:/FogM24/playable` voltou ao padrão de jogo com mouse ativo, alvo de 60 FPS, MSAA 4×, LOD espacial e auditoria desativada. Ela usa os assets locais de `C:/FogM19/playable/assets`. Os hashes e o log do pacote foram conferidos no recibo `logs/fogremaster-001/m34-final-playable-result.json`.

## 21/11/2026 01:30: M35 (soak de memória) em andamento

- Roteiro `logs/fogremaster-001/soak-m35/soak_m35.py`, modos A/B/C/D, com `--disable-mod` e `--require-warp`. O LEIA-ME tem a matriz de controle e o critério.
- Modo A no `playable` (exe 978FAA3F, Policroma 0.7.2, FogreMaster 0.32.0, Vegetation 0.9.12, Fairy Light): parcial com cerca de 30 rodadas, privada **+6,1 MiB/rodada** e cerca de 47 regiões MEM_PRIVATE novas por rodada. A GPU dedicada fica quase plana (+0,05). É cerca de 5 vezes o M32. Ainda não há atribuição: faltam os controles por mod.
- Driver da GPU: NVIDIA `nvwgf2umx.dll`. Snapshots VirtualQueryEx em `soak-m35/regioes/`.
- Rascunho de upload DYNAMIC (Map com WRITE_DISCARD, Flush no reset, CVar `FogDynamicUpload`) em `logs/fogremaster-001/dynamic-upload-draft/`. Não aplicado.

## 21/11 07:40 — M35 resolvido por rebuild; F8 validado

- **Vazamento no exe 978FAA3F.** Soak sem mods: +5,5 a +6,3 MiB/rodada de memória privada (inclinação nas rodadas 6+), reproduzido no reteste de 07:07 (`A-20261121-070743`, +6,26). Todas as combinações de mods crescem, então os mods não influem. A VRAM fica plana. Cada troca de cena cria cerca de 7 regiões VirtualAlloc privadas novas. Nada no log diferencia os casos (`logs/fogremaster-001/soak-m35/analise-logs/RELATORIO.md`).
- **Build atual 1912D572** (mesmas fontes + correções de revisão): plano, −0,23 MiB/rodada.
- **Bisseção.** Objetos pré-integração: trio +0,08, backend −0,01, soh +0,34. Bisseção inversa, recompilando as fontes da era 978 no build atual: backend +0,27, entrada +0,16. Todas planas.
- **Conclusão.** O vazamento não está em nenhuma fonte. Era do binário 978FAA3F, produzido por build incremental inconsistente: TUs compilados contra headers de versões diferentes. É o mesmo padrão já visto com a virtual nova no `GfxRenderingAPI`.
- **Regra.** Depois de mudar header compartilhado (`interpreter.h`, `gfx_rendering_api.h`, `world_presentation_gate.h`), recompilar todos os TUs que o incluem antes de soak ou promoção.
- **F8 (`teste_f8.py`, exe 1912D572).** Casos a (liga/desliga), b (keyup sem keydown), c (keyup fora de foco) e d (DebugEnabled 0): todos PASS.
- **Teto de VRAM do buffer de material LabPBR.** CVar `gDeveloperTools.KokiriLabPbrMaterialBufferMaxMiB`, padrão 512 MiB. Em 4K com MSAA 4× o buffer precisa de cerca de 760 MiB, então é preciso subir a CVar para ≥760 nesse caso. O log sai uma vez por tamanho, com a causa da falha D3D registrada. Exe 6E11523F em soak.
- **Ferramentas prontas, não usadas.** `logs/fogremaster-001/soak-m35/rastreio/` (WPR/xperf, exige admin).
- **Fechado 07:40.** 6E11523F plano no soak sem mods (+0,09 MiB/rodada, A-20261121-072328). EBE324E4 (6E11523F + dedupe de log do teto, revisado) promovido ao `playable` (backup `_exe-978FAA3F`), smoke em Kokiri sem erro no log e saída limpa. `playable-regressao` restaurado ao AB556B4E com o o2r dele. Backups de exe em `logs/gfx-pbr-001/integracao-host/exe-*`. Nada commitado.
