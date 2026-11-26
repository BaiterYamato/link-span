# Handoff — GFX-PBR-001

## Estado

review do piloto M07.1–M07.2 em DirectX 11. A frente 6 continua em andamento.

## Resultado

- Shaderpack opcional `KokiriLabPBR.zip` ilumina duas placas sintéticas no piso da vila de Kokiri. Decodifica normal tangente e AO de `_n`, suavidade, F0/metal e emissão de `_s`, com BRDF GGX, Smith e Schlick.
- Perfis de material, normal plana e controle sem material. Texturas de dados carregadas como RGBA8 UNORM na ponte Policroma V3. A projeção do piloto usa profundidade e posição mundial.
- O catálogo do Policroma 0.7.2 rejeitou o manifesto HLSL v3 antes de chamar a ponte. A correção admite até oito passes HLSL de tela cheia e lê os PNGs declarados antes do parser compartilhado. A versão local do provider é 0.7.3-pbr.1.

## Commits

Nenhum. Branch de trabalho `agent/GFX-PBR-001-labpbr`, base examples `372662f`.

## Arquivos alterados

- `GFX-PBR-001-examples/oot-native/labpbr-pilot/` com shader, manifesto, gerador do ZIP, README e patch do catálogo.
- `logs/gfx-pbr-001/provider-source/oot-native/policroma/Catalog.cpp` e versão do manifesto na cópia de teste do provider.
- Claim, este handoff e apêndice no plano `PLN-20261111-0001`.

## Validação executada

- FXC SDK 10.0.26100.0, `/WX /Ges /O3 /T ps_4_0 /E main`, nos três perfis. Include isolado compilado também em `ps_5_0` com quatro casos-limite de decodificação e iluminação.
- ZIP regenerado com SHA-256 idêntico; CRC válido. `git apply --check` passou sobre o catálogo de origem.
- CMake Visual Studio 2022 x64, MSVC 19.44, alvos Release `policroma` e `policroma_iris_tests`. `ctest -C Release --output-on-failure` passou 1/1.
- Playtest do host SHA-256 `AB556B4E20FEA4AF619EAA04B2745389D0494CB7023927607C6A2075EC249CCF` na cópia `logs/gfx-pbr-001/playable`. Kokiri 0x55, entrada 0x211, DX11, 1920×1009, MSAA 4×. Câmera fixa em (130,160,180) mirando (130,0,330).

## Resultado da validação

- Capturas de material, normal plana e controle em `logs/playtest/20261115-163347-c93dbb`, `20261115-163453-94531d` e `20261115-163504-53078a`. A região metálica variou 29,78 níveis RGB médios em relação à normal plana. No A/B com controle, a região amostrada fora do material variou 0,00 nível.
- Em `20261115-163545-d5dc92`, o catálogo recusou o ZIP com `kokiri_s.png` ausente. Em `20261115-163552-a30f58`, o Kokiri Vidro v2 continuou aplicado em Kokiri.
- Meio-dia `20261115-163711-28ba61` e noite `20261115-163729-35ea06` mostram a mudança de iluminação na mesma câmera. Em lotes de 300 quadros, a mediana do passe foi 0,435/0,419 ms e o P95 1,273/1,277 ms, respectivamente. O total do shaderpack mediu mediana de 1,001/0,966 ms com a preparação da composição.
- Identidade e arquivos do host e do pacote conferidos nos recibos em `logs/gfx-pbr-001/evidence/`.

## Pendências

- Associação por material ou textura e UVs originais do Fast3D. Consumo dos mapas nos `gbuffers` do Iris e compatibilidade com resource packs.
- Ensaiar o material junto com FogreMaster, vegetação e demais efeitos, incluindo a ordem da composição e o custo do quadro completo.
- Aplicar o patch do catálogo no checkout coordenado do Policroma e revisar a distribuição.

## Riscos

- A seleção por posição e inclinação é específica da amostra de piso. O custo medido pertence ao piloto com os outros mods gráficos ausentes.
- Porosidade, espalhamento subsuperficial e relevo por paralaxe ficam fora do recorte atual. O comportamento de metais pré-definidos usa o fallback permitido pelo LabPBR.

## Próxima ação recomendada

Provar vínculo explícito de um material com o caminho exato da textura e UVs do Fast3D. Depois, seguir a ordem do mantenedor para bruma de distância, feixes solares e acabamento da névoa rasteira.

## 15/11/2026 — Composição com Kokiri Unbound e correção em widescreen

- A variante KokiriUnboundLabPBR usa nove passes. O LabPBR entra depois de diffuse e antes de world, mantendo o grafo original, água, sombras, vitrais e o ponto de composição da névoa. A tentativa de adicionar as texturas dentro do world colidiu com o registro t4 da água. O provider 0.7.3-pbr.2 aceita até 16 passes no v3 e preserva o limite de 8 no v2.
- O piloto reconstruía posições com o NDC horizontal já alterado pelo Fast3D. O shader agora divide X pelo fator oficial em LinkSpanIris b10 antes de reconstruir a posição. Os três perfis passaram no FXC ps_4_0 /WX.
- O log da sessão 20261115-221826-0c0d19 registrou a variante de nove passes no DX11 em 1920×1009/MSAA 4× e câmera interpolada. O filme de câmera automatizado percorreu 21 poses. Fazendo a projeção de pontos de piso em três vistas, a classificação do metal foi 19/20 dentro e 0/10 fora em cada vista. A captura central anterior tinha 5/10 fora.
- A cópia de teste foi deixada em Kokiri, com Link próximo ao painel e com a posse de câmera da automação liberada. Free Look e mouse estavam ativos na configuração. O movimento de mouse físico fica para confirmação do mantenedor.


## 16/11/2026 — UVs do piso original de Kokiri

- O gerador em `GFX-PBR-001-examples/oot-native/labpbr-pilot/package_kokiri_floor.py` lê localmente o draw opaco e os vértices de quatro triângulos do piso. Valida o tile de `spot04_sceneTex_010618` e extrai seus UVs, com faixa contínua nos três lados internos compartilhados.
- A variante mantém a cor de entrada produzida pelo combiner de dois tiles e aplica normal tangente, oclusão, rugosidade/reflexo e emissão pela composição existente. Os mapas de teste são sintéticos. O gerador aceita um par de PNGs LabPBR próprios com a mesma dimensão.
- FXC `ps_4_0 /WX /Ges` passou no piso, no controle e no painel anterior. A fonte entregue regenerou o ZIP com SHA-256 `4F6AE3CC60ABB833D60AE616BFC6D679297631EF4D65397ED421B1F90A8DDB1F`. Os mapas extraídos do ZIP, usados como arquivos de entrada, reproduziram o hash. Dimensões divergentes foram recusadas.
- O host e o provider do piloto rodaram `Kokiri-Piso-LabPBR.zip` em DX11, 1920×1009, MSAA 4×, nove passes. Comparação no quadro 250 ou posterior com a mesma câmera e FogreMaster retirado temporariamente na cópia de teste. Diferença absoluta média de 7,95 níveis RGB no recorte de piso (720,500)–(1150,680) e 0,26 em um recorte fora (1390,110)–(1750,240). Partículas e a animação de Link variam entre capturas.
- Sessões A/B sem FogreMaster `20261116-071027-db117d` (controle) e `20261116-071046-2a642c` (LabPBR). FogreMaster restaurado e shaderpack ativo em `20261116-071107-b82555`. Link no chão em (130,0,228) e posse da câmera liberada. Uso físico do mouse pendente.
- A seleção do piso permanece um pós-processamento guiado pela profundidade. A próxima etapa é associar a textura ao draw no Fast3D em tempo de execução e transportar os mapas para os `gbuffers` do Iris.


## 16/11/2026 — Material nativo no Fast3D e entrada do shaderpack

- O overlay `logs/gfx-pbr-001/fast3d-src` demonstrou seleção por textura no draw opaco de Kokiri, com UV do TEXEL0 nativo, iluminação após o combiner e CVar `gDeveloperTools.KokiriLabPbr`. O build `c85a44bb…` aplicou KokiriUnboundFull em MSAA 4× e permitiu A/B em três vistas na sessão `20261116-073855-299845`. As posições do olho medidas no replay coincidiram com as poses pedidas pelo harness.
- O build anterior retornava `0xC0000374` ao fechar. O PDB confirmou que o cache DX11 de escopo global era destruído antes de Ship::Context. O registro agora é alocado sob demanda e liberado pelo último renderer. A correção está nos dois overlays isolados.
- O overlay `fast3d-material-src` e o provider Policroma 0.7.3-pbr.3 aceitaram a entrada HLSL v3 `scene.material.normal`. RGBA32F contém normal octaédrica em mundo, AO e profundidade + 1. A CVar do buffer acrescenta MRT em MSAA 1× e devolve entrada nula em 4×. O probe compara profundidade antes de exibir o normal. O piso ficou marcado e a silhueta de Link permaneceu em cor de cena.
- Host corrigido SHA-256 `376806466c8cc84a55cb444b66361d0de779e2c856d7e07033d959f0ed06673b`. FXC ps_4_0 /WX passou para os perfis normal e AO e CTest do Policroma passou 1/1. Sessão `20261116-121841-c44d47`: MSAA 1×, marca em 87400/87400 pixels do recorte (725,470)–(1105,700), zero com CVar desligada, 87400 ao reativar. Sessão `20261116-122021-04cf54`: MSAA 4×, zero marcas no mesmo recorte. As duas sessões fecharam com código 0.
- Pendências do material: cadastro para múltiplas texturas, buffer de roughness/F₀, resolução MSAA do material e integração com os programas `gbuffers_*` do Iris. O movimento físico do mouse fica para playtest.


## 16/11/2026 — Bruma de distância em Kokiri

- O gerador em `GFX-PBR-001-examples/oot-native/kokiri-distance-haze` produz `KokiriUnboundFull-Nevoa-Cinza.zip`, SHA-256 `dc3e5286d4fcdc9fb8b138f1dec1c6a064d16d0e909d9b5c129366e6ba8e81cc`. O perfil `controle` gerou o mesmo bytecode world do original. `nevoa-cinza` compila separadamente e usa a distância já reconstruída no world para atenuar geometria iluminada de Kokiri de 450 a 1450 unidades.
- O passe world continua com `fog: over`. O perfil preserva o ramo original para céu e água. A exposição automática pode reagir à mudança de luminosidade da cena.
- Os dois perfis foram aplicados em DX11, 1920×1009, MSAA 4×, oito passes, LabPBR nativo ligado e FogreMaster densidade 25. A/B da sala 0 com duas câmeras fixas nas sessões `20261116-122235-ed654d` e `20261116-122556-2c67d6`. O contraste RGB (máx–mín) médio dos dois recortes de fundo caiu de 9,50 para 1,41 e de 9,00 para 2,29. O primeiro plano continua legível e recebe a exposição da cena.


## 16/11/2026 — Sombra solar na névoa volumétrica

- A prova em `GFX-PBR-001-examples/oot-native/kokiri-volume-sun` pede `scene.fogshadow` no slot contact:t2, preserva world:t3 e a composição `fog: over`. O R028 em espaço de tela fica desligado nessa variante. O host seleciona uma cascata para o contrato de névoa.
- O primeiro ensaio não publicou o mapa. O recurso de cena de Kokiri em `oot.o2r` usa skybox 0x1D. A regra genérica aceitava apenas 0x01 e o aviso inicial de foco parecia falta de jogador. O overlay limita a exceção à sala 0 de Kokiri com skybox 0x1D e pack que pede o mapa da névoa. A substituição de sombras originais mantém o critério genérico.
- Host SHA-256 `0d5ed384c757a4aa3d6f9ebd27478c939f98154cc03b7a250524b3f3377196bb`. Sessão `20261116-123440-bd40f2` no perfil `nevoa-cinza`, MSAA 4×. Mapa 4096² com 1704 triângulos opacos e 80 de recorte em 19 lotes. A alternância de `FogSunTest` gerou `Fast3D fog solar=1/2/0`. No recorte rasteiro (830,625)–(1175,770), o RGB absoluto médio variou 4,73 níveis entre sol desligado e com oclusão e 4,36 entre os dois modos com luz. No recorte de céu o desvio foi 0,19 e 0,21. A iluminação observada acompanha a névoa perto do chão.


## 16/11/2026 — Teste de névoa mais alta

- Cópia de provider em `logs/gfx-pbr-001/fogre-canopy-source`. Release x64 0.32.0-canopy.2, DLL SHA-256 `6482d97bf2a4e4cad02abc271e16f343217b04c2cb5bf0964d0cdc556e8bd7b3`, testes fog_field e fog_color 2/2. Usa a ABI do 0.32 e configuração `gDeveloperTools.FogreKokiriCanopy` de 0 a 100.
- Na versão plana, `20261116-123724-4ec039` registrou 20 células altas e faixa reta. Na versão curva, `20261116-124128-dc20bf` comparou 0 e 100 em dois ângulos, DX11/MSAA 4×. As linhas diminuíram no ângulo mais baixo e continuaram aparentes no ângulo próximo à altura da névoa. Fechamento gracioso retornou código 0.
- O teste aberto de Kokiri usa LabPBR nativo, perfil de bruma cinza e mapa solar para FogreMaster, com camada alta desligada. A próxima etapa visual é um gradiente de densidade com altura, que permita feixes atravessarem a névoa acima do chão.


## 16/11/2026 — Perfil aéreo contínuo e luz direcional

- Overlay `logs/gfx-pbr-001/fast3d-air-src`. A sala 0 de Kokiri usa uma curva vertical contínua quando a camada elevada opt-in está ligada. O host publica o modo em um bit interno de FastFogFlow, ajusta os limites e invalida a interpolação ao alternar o perfil. O DX11 integra a campânula de raio 56 u por passo, com a mesma integral vertical do perfil estreito. A escolha preserva as funções da camada rasa, mas a caixa maior pode mudar posições de amostragem, e a troca de perfil reinicializa o histórico de campo.
- A/B `20261116-171739-6bb8b0`, DX11/MSAA 4×. Vista (130,125,330) para (1600,110,330). Em (839,458)–(1214,561), mediana por linha da diferença de luminância contra a camada desligada e média móvel de cinco linhas. Pico 12 níveis no perfil de plataforma e 4 no contínuo. A soma das segundas diferenças absolutas passou de 15,6 para 1,6 no mesmo recorte.
- FogreMaster 0.32.0-canopy.3, DLL `41b07ed1bcb041b327c0c91db168eb7901201519c54d083f85102b81ae0b5e8a`. Faixa de calibração 0–250, preservando resposta 0–100 e default zero. CTest 2/2. A/B de densidade `20261116-172200-d0d839`, vista (540,96,255) para (1170,155,345), horário 0x5000. Com 100 e 250, diferença RGB absoluta média 3,42 e 7,22 níveis em (440,425)–(1080,605) em relação a zero.
- O host final `3a39e29ee5640c55c55f5d9fb32f73634fcfbddded30567c6cd3a95eb9bec6a1` usa fase solar Henyey–Greenstein só para a contribuição da camada alta. Compilação HLSL PSLayer SM4 e PSMain MSAA SM4.1 com as flags do host passou. O FXC repetiu avisos X4000 presentes na base.
- Na sessão `20261116-172622-f649ad`, a mesma câmera e densidade 250 deram luminância média 88,29 no recorte alto com fase isotrópica, 91,09 e 91,71 nos dois registros de fase direcional com oclusão, 92,31 sem oclusão e 88,00 sem sol. O log confirmou sol 1→2→0→1. A luz fica mais legível em contraluz, com recortes altos ainda suaves.


## 16/11/2026 — Excesso de contraste do LabPBR com sol baixo

- Reprodução do piso quase preto com pontos brancos na sessão `20261116-173549-082c56`, DX11/MSAA 4×, hora 0x5000, câmera (540,96,255) mirando (1170,155,345). O problema desaparece com KokiriLabPbr=0 e persiste com FogSunTest=2. O material usa os mapas periódicos do piloto, sem emissão.
- O shader nativo acrescentava a diferença GGX entre normal mapeada e plana à cor já iluminada pelo combiner. A soma chegava ao clamp em direção ao preto ou branco. O overlay air reduz o ganho dessa diferença e a comprime suavemente com limites por canal proporcionais à cor linear. Escrita LabPBR de normal/AO continua antes desse ajuste.
- A revisão foi aplicada só no template HLSL de `soh.o2r` do staging, SHA-256 do membro `2a00e7883cd4b378b37d30064695fca7bd5da34a6c15cd86abac6d22efbafd49`. O executável permanece com o SHA 3a39e29e da revisão anterior. O relight compilou pelo caminho normal do DX11 com LabPBR ativo. Comparação em jogo `20261116-173801-15a76c`, mesma câmera/horário/fog: no recorte (620,675)–(1150,950), pixels com os três canais abaixo de 8 foram 22625 antes, 691 com a revisão e 566 com LabPBR desligado. O padrão claro da encosta deixa de chamar atenção. Assert de limites validou casos com resposta extrema.


## 16/11/2026 — Mapas do piso derivados do TEXEL0 original

- Gerador em `GFX-PBR-001-examples/oot-native/labpbr-pilot/generate_kokiri_maps.py`. Lê RGBA5551 opaco de 32×32 do recurso `spot04_sceneTex_010618`, usa luminância linear filtrada com wrap e calcula a normal em U/V crescentes. O relevo é inferido da cor. Roughness .851, F₀ .039, AO neutro e emissão zero são parâmetros de calibração de terra seca.
- Teste do gerador verificou hashes repetíveis, resultado plano para entrada uniforme, equivariância ao deslocamento em ambos os eixos, canais esperados e rejeição de recurso curto. P95 10,55° e máximo 12,27° depois de quantizar RGB. A antiga geração do shaderpack espacial reproduziu o mesmo ZIP byte a byte.
- Substituição do par no staging `fast3d-material-playable/materials`. Hash do normal `274b323bf6f7ef7ce77f591b33df8a6ed2262384508c206baefc71dbe47b86e1`, especular `f8f24d94553ef1a3f5ec4462a5dba51543dd890d95512bf1efe452f264ed56a2`. Par anterior preservado em `held-materials/antes-do-relevo-de-kokiri` do staging.
- Playtest DX11/MSAA 4× em `20261116-183404-6e7c87`, A/B/A em vista próxima e rasante, intensidade discreta e sem recorrência do padrão recortado do sol baixo. O recorte rasante de (620,675)–(1150,950) teve 650 pixels abaixo de 8 com o material contra 582 e 599 nos controles. O efeito colorido é comparável à variação temporal da própria cena. A prova de aplicação da normal foi feita separadamente.
- `20261116-183550-0baafc` rodou o perfil `normal` do Kokiri-Material-Buffer em MSAA 1×. No recorte (725,470)–(1105,700), 87400/87400 pixels apresentaram a marca verde válida, com variação de normal nos canais X/Z e a silhueta do Link respeitada. O mesmo recorte marcou zero com o buffer desligado.

## 16/11/2026 — LabPBR nativo em piso e parede de pedra

- A cópia `logs/gfx-pbr-001/fast3d-catalog-src` seleciona cada par de mapas pelo TEXEL0, mantém os UVs do tile (incluindo shift V=1 da pedra) e descarrega o lote ao trocar de material. O piso mantém `spot04_sceneTex_010618` (32×32) e a parede usa `spot04_room_0Tex_00C708` (32×16). O par ausente volta ao draw original e ganha nova tentativa independente.
- O gerador `generate_kokiri_maps.py --material all` reproduziu os PNGs do piso byte a byte e gerou a pedra em 32×16 a partir de seu TEXEL0 local. Passaram os checks de determinismo, entrada uniforme, wrap nos dois eixos, RGBA8 e rejeição de texels curtos ou transparentes.
- Build parcial Windows MSVC 14.44 x64, `python -B logs/gfx-pbr-001/fast3d-build/build_fast3d.py catalog --symbols`. Host SHA-256 `0323b5657228723e8657c1b8a0639ec25220d5a1fc95282054ba0903415086c0`. Playtest `20261116-222129-e29325`, Kokiri sala 0 via fixture, DX11/MSAA 4×. Os dois recursos e pares de mapas foram registrados no log. FogreMaster carregado, sem shaderpack selecionado nessa sessão.
- A/B/A da parede com olho (3881,684,-1851), alvo (4196,667,-1697). No recorte (705,660)–(1370,955) a diferença média RGB foi 0,20 e 0,18 níveis entre controle e os dois braços ativos, contra 0,03 entre os ativos. Nenhum pixel do recorte com máximo RGB abaixo de 8. O efeito é discreto nesse ângulo. Saída 0 e manifesto `runtime-session-kokiri-catalog-dx11-4x` válido.

## 16/11/2026 e 17/11/2026 — Quatro materiais, MRT e Iris

- O overlay Windows acrescentou tábuas `00D508` (16×32) e trepadeiras `010D08` (32×64). O código mantém o recorte TEX_EDGE do Fast3D e usa clamp em V. O gerador ignora RGB invisível antes de estimar o relevo. Piso e pedra continuaram byte a byte idênticos no gerador. MSVC, FXC e teste D3D11 WARP passaram para o recorte com blend independente dos metadados.
- `scene.material.specular` publica F₀ em RGBA16F RGB e rugosidade em A. O resolve escolhe a amostra de menor profundidade do DSV final e lê dessa amostra os dois buffers. A marca encoberta é zerada. Um teste WARP confirmou rejeição do material oculto e coerência de dados da amostra visível.
- DX11 1920×1009 MSAA 4×, sessão `20261116-223158-cd2f3b`. O ZIP nativo exibiu piso RGB (217,217,217) e parede RGB (194,194,194) nos recortes esperados. Desligar a CVar restaurou a cor da cena. O manifesto `kokiri-mrt-dx11-4x` passou.
- O provider `Policroma-0.7.3-pbr.5.shipmod` SHA-256 `57347adc10c4055b5f0a66bf6bc3b10550a45a0cf29d550ff399d7fba37a60cc` passou CTest 2/2, FXC e WARP. Em jogo, `IrisMaterial.zip` ativou dois passes em MSAA 4× na sessão `20261116-224559-5d5385`. O pós-processamento visualizou F₀/AO nos quatro materiais. O Complementary Unbound r5.9.3 passou nos nove passes de tela no WARP. Os programas de geometria `gbuffers_*` continuam fora desse contrato.
- O build combinado `0648f54e...` encerrou com código 0, manifesto válido e registro dos quatro recursos nativos. A cena de jogo usa o perfil `nevoa-cinza` do pack solar. Os packs de diagnóstico ficam opcionais. A captura do MRT inicia desligada no preset de jogo.

## 17/11/2026 — Névoa e qualidade em Kokiri

- DX11 1920×1009 MSAA 4×. Com câmera (540,96,255) para (1170,155,345), a mediana do volume caiu de 6,98 ms em resolução cheia para 3,26 ms em meia resolução com reconstrução por profundidade. A diferença média no recorte do fundo foi 0,62 níveis RGB. Com luz volumétrica desligada nesse mesmo recorte, a diferença média foi 2,72 e 43,17% dos pixels mudaram pelo menos quatro níveis em um canal.
- Preset local com névoa rasteira 25%, copas em 175 e qualidade 1. O teste em `20261117-052002-05c74b` capturou manhã, meio-dia, fim da tarde e meia-noite com a mesma câmera. O log confirmou o mapa solar durante o dia e o desligamento à meia-noite. A bruma ao longe preserva a água e o céu. Os feixes de fim da tarde são suaves neste cenário.

## 17/11/2026 — Câmera de voo e preset jogável

- O overlay final `logs/gfx-pbr-001/fast3d-kokiri-mouse-src` liga a câmera de voo por F8, captura o mouse na entrada e devolve a captura anterior ao sair. O evento DXGI usa a tecla virtual quando necessário. As teclas curtas de movimento ficam pendentes até o update de jogo e o pad de Link fica neutro durante o voo. Eventos absolutos de mouse são convertidos em deslocamento no desktop, com referência por dispositivo.
- Playtest `20261117-053505-649dce`, host SHA-256 `a786f3b3c33bbb070f81b5e007701a720b8ce1f130b325d670d2089393904954`. F8 alternou normal → external → normal. W moveu o olho em 7,87 unidades em Z. O gesto de mouse à direita e para cima produziu yaw −15,12° e pitch +4,96°. A posição (55,0,335), rotação (0,0,0) e contato com o chão do Link permaneceram iguais. Entrada automatizada pela janela Windows. Saída 0, manifesto `kokiri-entrada-dx11` válido, telemetria em `logs/gfx-pbr-001/evidence/kokiri-flight-a786f3.json`.
- A opção `--preset-jogavel` em `kokiri-volume-sun/package.py` gera `Kokiri-Bruma-e-Sol.zip`, SHA-256 `f7213f4e2fbc0e16905e74728ece9ef34c05dbc00c428851d67fd32536234467`. Inicia no perfil cinza e desativa os vitrais de demonstração. O pack anterior é reproduzido byte a byte quando a opção é omitida.
- A sessão de entrega `20261117-054000-973a0b` abriu Kokiri sala 0 sem Sail. Log confirma oito passes, DX11 1920×1009 MSAA 4× e mapa solar 4096² com 1704 triângulos opacos e 80 de recorte. A captura da vila confirmou ausência dos painéis de demonstração. O preset inicia em fim de tarde com qualidade 1 e copas em 175.
- Runtime local em `logs/gfx-pbr-001/fast3d-kokiri-playable`. Os patches para host e provider passaram `git apply --check` sobre suas bases de referência. O candidato está em revisão para o host principal. O contrato Iris implementado cobre os passes de tela. Geometria `gbuffers_*` continua aberta.

## 17/11/2026 — Feixe solar na bruma alta de Kokiri

- O overlay fast3d-kokiri-beam-tuned-src modifica o backend DX11 e o shader volumétrico. FogreKokiriBeamGain aceita 100–300 e 100 reproduz a lógica anterior. O ganho se aplica à contribuição solar da camada alta de Kokiri. O shader ajusta o piso angular e o limite HDR com o ganho ativo, mantendo o mapa de sombras, a densidade e o número de passos.
- Build MSVC x64 com símbolos. SHA-256 a08f5747a286e01a3b736704f18b99949e0bcc953738670dbb31799b9c3bbfd3. O patch passou git apply --check sobre fast3d-kokiri-mouse-src.
- Playtest 20261117-085523-0873ae em DX11/MSAA 4×. Às 08h04, ganho 100 → 260 elevou a luminância média em 8,65 níveis no recorte (940,490)–(1190,620) acima do caminho. A repetição do controle variou 0,52. O controle sem sol ficou 12,02 níveis abaixo do ganho 260. À meia-noite o log confirmou solar=0. A vista lateral produziu uma diferença mais suave.
- O executável em logs/gfx-pbr-001/fast3d-kokiri-beam-playable usa ganho 260, horário inicial 08h04, sombras solares e qualidade 1. A sessão 20261117-085823-88b2ae confirmou a abertura do preset, oito passes ativos, MSAA 4×, mapa solar e saída 0. As duas capturas do preset às 08h04 foram feitas com a mesma câmera. O candidato segue isolado do host de integração.

## 17/11/2026 — Abertura da copa para o feixe da lagoa

- A primeira captura do contraste de oclusão entrou no seletor de cenas e foi descartada. A sessão 20261117-112518-baa78a desativou esse atalho durante o ensaio e confirmou cena, sala e pose a cada captura. A curva da fração iluminada da camada alta ficou abaixo da variação A/A; o overlay fast3d-kokiri-beam-contrast-src ficou como evidência de exploração.
- Candidato fast3d-kokiri-beam-shaft-src. O raio solar atravessa uma abertura elíptica definida em espaço de mundo, centrada em (1100,285,405) acima da lagoa. A abertura afeta a contribuição solar da camada alta com transições suaves. O mesmo mapa de sombras aplica a oclusão da cena. A intensidade é configurável por FogreKokiriShaftStrength de 0 a 300, com valor 0 por padrão no host e 300 no preset local.
- Build MSVC x64, FXC ps_5_0 para PSLayer e PSLayerUpscale e git apply --check sobre fast3d-kokiri-beam-tuned-src concluídos. Host SHA-256 560c0a4bdb66ee968112e794c170ffd412dd67e1feaab5770797f7a63c5ced91, símbolos conferidos.
- Playtest 20261117-113113-9067e0 em DX11/MSAA 4×, qualidade 1. Na travessia às 09h11 com câmera (650,104,487) para (1100,172,303), a intensidade 300 elevou a luminância média em 9,56 no recorte (1050,450)–(1180,540) e 0,64 no recorte vizinho (775,450)–(965,540). O A/A variou 1,29 no recorte do feixe. A intensidade 180 mostrou +6,38. O log confirmou o desligamento solar no controle e à meia-noite. A mediana da GPU para a névoa ficou em ~6,34 ms no controle e ~6,40 ms com a abertura nesta cena.
- Pacote local fast3d-kokiri-beam-shaft-playable com as 09h11 como horário inicial. O recorte continua mais suave pelos lados e tem o alcance da camada alta disponível na cena. Candidato DX11 isolado em revisão para integração.

## 20/11/2026 20:30 — feixe da GFX-PBR-001 integrado na árvore do host (exe `E32811B4`)

- O overlay `logs/gfx-pbr-001/fast3d-kokiri-beam-shaft-src` foi copiado para `GFX-UNIFY-001-host`. São 12 arquivos trocados, 4 novos (`FlyCameraInput.h`, `fog_air_profile.h`, `labpbr_kokiri.h` e `FlyCamera.h`) e 4 que já eram idênticos. Não houve merge de 3 vias: nenhum arquivo do host mudou depois de 15/11 11h17, e os overlays são de 16/11 em diante.
- O backup dos arquivos substituídos e os hashes de antes estão em `logs/gfx-pbr-001/integracao-host/` (`backup-host-pre-shaft`, `host-antes.txt`), junto com o script `integrar-beam-shaft.ps1`.
- O build foi feito pelo `build2` com 9 unidades. Entrou a receita nova `rsp/soh_Mouse.rsp`, e o `link.rsp` agora liga `soh/Mouse.obj` no lugar de `base/MOUSE.OBJ`.
- A lib foi refeita a partir do próprio `build2/libultraship.lib`, trocando 4 membros, porque a base `C:\ShaderPackTest\relink` não existe mais. O `soh.symbols` foi gerado pelo `linkspan_symdump` (6.885 símbolos).
- O backup do `build2` de antes da integração está em `integracao-host/backup-build2-pre-shaft` (exe AB556B4E, lib, rsp e objs).
- O jogável de teste é `C:\LinkSpanPlaytest\GfxUnify\playable-feixe`. Ele usa o exe E32811B4, o `soh.o2r` 05A43BD9 do candidato, Policroma 0.7.3-pbr.5, FogreMaster 0.32.0-canopy.3 e o pack `Kokiri-Bruma-e-Sol.zip`. As CVars do feixe são ShaftStrength 300, BeamGain 260, Canopy 175, LabPbr 1, PrevTime 09h11 e FreezeTime.
- O jogável principal `playable` continua com o exe AB556B4E.
- Playtest na sessão `logs/playtest/20261120-202024-d826c0`, em DX11 e MSAA 4×, com 8 passes e câmera (650,104,487) → (1100,172,303).
  - A/B/A de ShaftStrength 300/0/300 no recorte (1050,450)–(1180,540): +9,70 de luminância, com A/A de 0,08.
  - Recortes vizinhos: ±0,4.
  - Saída com código 0.
- Pendências:
  - Regressão com as CVars no padrão contra o exe AB556B4E. O `gfx_dxgi.cpp` mudou o mouse bruto sem CVar, e `FogreKokiriAirPhase` vem com padrão 1.
  - As mudanças dos providers (Policroma pbr.5, FogreMaster canopy.3) ainda não estão nas fontes canônicas.
  - O `soh.o2r` do candidato não foi regenerado a partir da árvore.
  - Nada foi commitado.

## 20/11/2026 20:50: regressão no padrão e correção (exe 978FAA3F)

- Com o E32811B4 e as CVars no padrão, o piso de Kokiri ficou cerca de 1 de luminância mais claro que a referência AB556B4E, com +9 perto da janela da casa do Link. A/A: ref×ref2 dá 0,05, novo×novo2 dá 0,10. Causa: `UsesSolarGeometry` (WorldPass.cpp) passou a capturar a geometria solar na sala 0 de Kokiri com qualquer pack `lightsFog`, sem CVar. `AirPhase` 0 ou 1 não muda nada sem Canopy.
- Correção (sem commit): o ramo de Kokiri só vale com `FogreKokiriShaftStrength > 0` ou `FogreKokiriCanopy > 0`. Exe 978FAA3F (build2, `soh.symbols` com 6885 símbolos). Piso geral 75,62, contra 75,75 e 75,80 na referência; sem erros no log. Sessão `logs/playtest/20261120-204444-19b15e`. Backup do E32811B4 em `logs/gfx-pbr-001/integracao-host/exe-E32811B4`.
- Instalado em `playable-regressao` e `playable-feixe` (backup em `_exe-E32811B4`). Falta o A/B do feixe (Shaft 300/0) com o 978FAA3F.
- Revisões só de leitura (job-10, job-13). Pendências:
  - F8 sem keydown/DebugEnabled e passando adiante.
  - Flush por triângulo quando o shader LabPBR é recusado.
  - Retry de PNG a cada 1 s na thread de render.
  - `std::map` do mouse absoluto sem lock.
  - Custo de VRAM do buffer de material em 4K/MSAA.
- O SHA do membro HLSL citado acima (2a00e788) está desatualizado: o atual é 4ea2d30b.

## 21/11/2026 01:30: feixe com o 978FAA3F, canônicos e correções da revisão (exe 1912D572)

- 978FAA3F no `playable-feixe`: A/B ShaftStrength 300/0/300 deu +9,51 no recorte, com A/A 0,01 (o E32811B4 deu +9,70). Promovido ao `playable` com o `soh.o2r` 05A43BD9 (backup em `playable\_exe-AB556B4E`).
- Smoke dos canônicos no `playable-feixe`: FogreMaster 0.32.1 (47D32573) e Policroma 0.7.3 (2D158084). Os dois carregam e descarregam, sem erros no log, e o feixe dá +9,47. Os pré-release ficaram em `playable-feixe\_mods-pre-release`. Sessão `logs/playtest/20261121-004830-7f007a`.
- Correções no host, sem commit. Patches em `logs/gfx-pbr-001/integracao-host/patches-20261121/`, backups `backup-pre-fix-*`:
  - F8: só alterna com keydown prévio e com DebugEnabled ligado, e é consumido. O keydown agora mapeia VK_F8 como o keyup.
  - Recusa de shader LabPBR memorizada: sem Flush por triângulo.
  - PNG `_n`/`_s`: backoff de 1 a 30 s e checagem de existência antes de decodificar.
  - Estado LabPBR: `retiredShaders`, sem ponteiro pendente na troca de device e limpo no ClearShaderCache. A checagem de SRV usa 16 slots e roda antes de liberar.
  - `vertices[]` só é escrito quando armado. `seconds` da câmera livre limitado a 0,1 s.
  - `LINKSPAN_FORCE_WARP=1` força o WARP, para o M35 modo D.
- Exe 1912D572 no build2: compila e linka. Falta o teste em jogo, com o roteiro `logs/gfx-pbr-001/teste-f8/teste_f8.py`.
- Revisões sem pendência no padrão:
  - A gama dupla do LabPBR com `srgb_mode` é latente: ninguém chama `EnableSRGBMode`. Há patch proposto na revisão do job-20.
  - O cache de D3DCompile inclui macros e target, então não há colisão da variante MSAA.
- Pendências baixas:
  - A recusa memorizada não é limpa na troca de device.
  - O F8 consumido tira o atalho de quem o remapeou, com DebugEnabled ligado.
  - VRAM do buffer de material em 4K com MSAA.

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
- **Feixe no EBE324E4 (10:12).** `playable-feixe` (canônicos, backup `_exe-978FAA3F`), lagoa, FreezeTime: recorte (1050,450)-(1180,540) 124,92 / 115,79 / 124,89 com Shaft 300/0/300, +9,1 (antes +9,47). Sessão `logs/playtest/20261121-101104-688ee8`.

## 21/11/2026 16:25 — Policroma 0.7.4/0.7.5 em jogo (F0 e névoa `k`)

- **F0 (0.7.5, opt-in "Normais reconstruídas (F0)")** passou em jogo no EBE324E4 com o Complementary r5.9.3:
  o pack sobe com 10 passes (`linkspan-gbuffer-f0` + 9). Custo, mesma vista: pack 7,04 → 7,70 ms (+0,66 ms);
  o passe custa 0,19 ms e o resto vem do pack usando as normais (`composite.fsh` 0,11 → 0,81 ms).
  Muda só chão horizontal (grama perto |diff| 15, água 2,9), sem halo. Continua desligada por padrão.
  Evidência: `logs\policroma-001\f0-prova\em-jogo\RESULTADO.md`.
- **Névoa `k` (0.7.4)**: divisor 32 (`k=1/32`) com chão 0 tira a névoa de altitude do chão em Kokiri,
  Hyrule Field e Kakariko; com `k=1` as nuvens (550) cortam Kakariko ao meio. Com `k=1/32` a nuvem precisa
  voltar a 3000. Proposta de padrão: divisor 32, chão 0, nuvem 3000 (decisão do usuário).
  Evidência: `logs\policroma-001\nevoa-complementary\em-jogo\RESULTADO.md`.
- Pendente: ponto de 50% da névoa em unidades, interior (`sky_light`), noite; decidir os padrões novos.

## 22/11/2026 06:00 — k automático da névoa provado em jogo (Policroma 0.7.8 + host DD297FC1)

- **Pacotes:** Policroma 0.7.7 (fase 1: k pela névoa que já chega ao shader) e 0.7.8 (fase 2: k pela rampa suavizada que o host envia em `clock.zw`, com bit 16; escala calculada uma vez por pixel). Saem em `logs\policroma-001\`. O padrão continua divisor 32; `fog_divisor = 0` liga o automático.
- **Prova em jogo** (matriz automática, `logs\policroma-001\matriz\out-20261122-054129\RESULTADO.md`): o automático fica igual ao divisor 21 no Kokiri (diferença média 0,5) e igual ao 32 em Hyrule Field e Kakariko (0,9 e 0,3). Sem custo extra de GPU.
- **Instalado no `playable-feixe`:** continua o exe F42B78C3 com o Policroma 0.7.6. O DD297FC1 ainda não passou por soak.
- **Pendente:**
  - soak do DD297FC1;
  - suavização na troca de hora e de cena;
  - interiores e noite;
  - `sky_light` automático, com plano em `logs\policroma-001\skylight-auto\PLANO.md`;
  - decisão do usuário sobre tornar o automático o padrão.
