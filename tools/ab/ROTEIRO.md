# Roteiro A/B v2.2 para o QA: "sem mods = jogo original"

Compara o Shipwright 9.3.0 upstream com o build Link-Span sem mods. Ferramenta: `ab_runner.py` 2.2 (SDK-V1-ABTOOL-R4: D36, D38/Q5 e fechamento D1/D2/D5 sobre SDK-V1-ABTOOL-R3: D16, D19, D28, D32, D34; corrige R1–R3 do `PARECER-ABTOOL-R2.md` e Q1–Q3 da QA-SDK-V1-UPSTREAM6). A 2.1 era a SDK-V1-ABTOOL-R2; a 2.0, a SDK-V1-ABTOOL. Substitui o `upstream-build/ab/ab_runner.py` (`8fadd545`) e o wrapper `qa-ab/scripts/qa_runner.py` + `qa_compare.py` + `qa_stable_px.py`.

**As execuções antigas não servem para o A/B nem para o A/A de controle.** As de `ab-runs\` e `pixel-runs\` (runner `8fadd545` e wrapper do QA) usaram o boot v1 (warp point, Link adulto); o `run` 2.x usa o boot v2 (arquivo novo + Map Select). A cena capturada é outra (D33). O `compare` 2.2 recusa misturar boots ou planos com código 3 (Q1, D34). Ele ainda lê essas pastas, mas só compara execuções antigas entre si.

A ferramenta é igual para os dois exes e não injeta nada no processo:

- **Sail:** o jogo conecta como cliente TCP em `127.0.0.1:43384`, com JSON separado por `\0`.
- **Console:** comando `entrance <hex>`.
- **Log do jogo:** `logs\Ship of Harkinian.log`, com `flush_on(info)`. A linha `Scene Init - sceneNum: 0x.., entranceIndex: 0x..` (`z_play_otr.cpp`) confirma cada transição.
- **Teclado:** `PostMessage` `WM_KEYDOWN`/`WM_KEYUP` na janela, só no boot.
- **Captura:** `PrintWindow` da janela.

O MCP `linkspan-playtest` não entra na prova: ele só existe no build Link-Span e coloca uma DLL no processo.

## O que mudou em relação à v1

| v1 (`8fadd545`) | v2 | Motivo |
|---|---|---|
| Boot por warp point (`BootSequence=4`) | File select (`BootSequence=2`) com `DebugEnabled=1`: arquivo novo no slot 1 por teclado, depois A no Map Select | O warp point usa o save de debug (`fileNum 0xFF`). O Sail recusa hooks com ele (`GameInteractor::IsSaveLoaded`). |
| Transição por `OnTransitionEnd` do Sail | Transição pela linha `Scene Init` do log, na ordem do roteiro | O Sail não manda `OnTransitionEnd` nas transições do comando `entrance`, nem no upstream nem no N01. |
| Captura em comando + 30 s (timeout) + `settle_s` | Captura em `Scene Init` + `settle_s` | O instante da captura não depende mais de um timeout. |
| `entrance` logo depois do `OnLoadGame` | `entrance` só com a cena anterior confirmada (`SceneGuard`). Sem confirmação, o run para de mandar `entrance` e marca as cenas seguintes como puladas. | Fora de cena, o `EntranceHandler` usa `gPlayState` nulo e derruba o jogo (`debugconsole.cpp`). |
| Pixels: PASS se a contagem A≠B ficasse abaixo da contagem A/A | Pixel estável: uma diferença A≠B só conta onde A1==A2 **e** B1==B2. Sem A/A, quadro diferente é INCONCLUSIVO, nunca PASS. | Achados 1 e 3 do parecer `review-upstream-r1`. |
| `motor alargado` só registrado | FAIL quando um lado **sem mod** loga `motor alargado` (texto antigo e novo) | Achado 2 do parecer. |
| Save por SHA do arquivo | Save por JSON campo a campo, ignorando `sections/sohStats/data/fileCreatedAt`. Mesmo valor numérico com tipo diferente aparece como `tipo`. | O `fileCreatedAt` muda a cada arquivo novo. |
| — | `--manual NOME=a.png,b.png` para capturas manuais, como o menu do setlocale | O setlocale só aparece num menu ImGui. |
| `--out` como recebido | `--out` resolvido para o caminho real | O host recusa a DLL de mod sob junção (`D:\lst33`). |

## O que mudou na R3 (2.2)

| 2.1 | 2.2 | Motivo |
|---|---|---|
| Toda execução do lado B precisava da linha `Link-Span: motor ...`; o 9.3.0 no lado B dava FAIL | A linha é exigida por execução, pelo log dela (`Link-Span:`/`ShipLua`), nunca pela letra do lado. upstream×upstream e Link-Span×Link-Span dão PASS. | R1, D28 |
| `run.json` só com o SHA do `soh.exe` | `run.json` grava `o2r` (SHA-256 de `oot.o2r`, `soh.o2r` e `mods\*.o2r`). No `compare`: `oot.o2r` ou `soh.o2r` diferente dentro de um lado = FAIL `lado`; `oot.o2r` diferente entre os lados = REVIEW `o2r`. Execução antiga sem o campo: calculado da cópia `rt`. | R2 |
| Mínimo 4 por lado | Mínimo **6** por lado no A/B. `--controle-aa` aceita 4 por lado, só com o mesmo exe e o mesmo `oot.o2r` em todas as execuções. | R3, D32, D34 |
| O `compare` misturava boots (v1 warp point × v2 arquivo novo) sem aviso | `run.json` grava `boot_id` e `plan_sha256`. Boot ou plano diferente entre execuções = erro 3. Execução antiga sem o campo: boot inferido do plano gravado; sem plano reconhecível = erro 3. | Q1, D34 |
| Diferença de atores por conjunto (listas vazias com 8 atores a mais) | Por contagem (multiconjunto); o relatório mostra `total` e o que sobra de cada lado, com `n` | Q2 |
| Atores da cena contados desde o comando `entrance` (8 `En_Ishi` da cena anterior somados à 08 em up6-9) | Contados a partir da entrada na cena nova: init do Player (actorId 0) e do que ele cria no próprio init (Navi), até 5 ms antes. O `run` 2.2 grava o corte (`actors_entry`, `actors_since_command`, `actors_t`); nas execuções antigas o `compare` refaz o corte com os tempos do `sail-events.jsonl`. | Q3 |
| Qualquer pixel estável A≠B = FAIL | No 6+6: só Δ1 = REVIEW (2); Δ≥2 = FAIL (1). Se o 6+6 sair REVIEW (2) ou FAIL (1) só no eixo pixel com todos os outros eixos verdes, roda +4 por lado (10+10). No 10+10, qualquer pixel estável diferente que persistir (inclusive Δ1, mesmo o runner saindo com código 2) é FAIL no gate. | D32, D36 |

## O que mudou na R2 (2.1)

| 2.0 | 2.1 | Motivo |
|---|---|---|
| `compare A1 B1 --a2 A2 --b2 B2` (até 2 por lado) | `compare --a A1 .. AN --b B1 .. BN`; mínimo 4 por lado na 2.1 (6 na 2.2, D32) | D16 |
| Pixel estável = A1==A2 e B1==B2 | Pixel estável = igual (RGB) em **todas** as execuções daquele lado | D16 |
| Só A1 e B1 passavam por exe, aborted, transição, motor, log e save; das extras só o quadro | **Toda** execução passa pelas mesmas checagens. Exe, mods, motor e "é Link-Span" precisam ser iguais dentro de cada lado: execução trocada de lado reprova. Save de cada execução é comparado com A1. | A1 |
| Captura extra faltando tirava a filtragem daquele lado em silêncio | Captura faltando (ou tamanho diferente) em qualquer execução = `ERRO`, código 3. Pasta sem `run.json` = erro, código 3. | A1 |
| `--frame-tolerance N` (`PASS_TOLERANCIA`) | Removido. Tolerância 0. | A2, D16 |
| `compare` saía 1 em FAIL e 0 no resto | PASS=0, FAIL=1, REVIEW/INCONCLUSIVO=2, erro de uso/captura=3 | A3, D19 |
| `--min-stable 0.5` | Removido. Cobertura por cena; < 1 % = INCONCLUSIVO só no eixo pixel; PASS exige ≥ 6 de 8 cenas com ≥ 1 % | A4, D19 |
| Lado Link-Span sem linha de motor passava | Execução do lado B (ou com linha `Link-Span:`/`ShipLua` no log) sem `Link-Span: motor ...` = FAIL | A5 |
| Qualquer arquivo em `rt\mods` contava como mod | Só `.shipmod` ou pasta com `manifest.toml` (recalculado da cópia `rt\mods` no `compare`) | A6 |

## Runtimes

Os runtimes ficam em `D:\lst33\sdk-stable\upstream-build\`: `runtime-upstream` e `runtime-n01-nomods`. Para o QA final do rebuild, use o runtime do build novo no lugar de `runtime-n01-nomods`.

O runner nunca altera um runtime. Cada execução copia o runtime para `<out>\rt` e altera só a cópia:

- liga o Sail (`gRemote.Sail.*`);
- define `gSettings.BootSequence=2` e `gDeveloperTools.DebugEnabled=1`;
- remove `WarpPoints`;
- move `Save\file1.sav` da cópia para `<out>\boot-moved\`, para deixar o slot 1 vazio;
- apaga `logs\` da cópia.

## O que o `run` faz

1. Inicia o `soh.exe` da cópia e espera a conexão do Sail.
2. Espera o file select aparecer, com 2 leituras seguidas de quadro não preto.
3. Cria o arquivo novo no slot 1 com as teclas de `plan.json` (`boot.create_file_keys`): A, A, A ("A"), START, A (END), A (arquivo 1), A (Sim). X é o A, e espaço é o START, no mapeamento padrão. Cada tecla tem captura em `<out>\boot-input\`.
4. Espera `OnLoadGame` com `fileNum 0`. Com `DebugEnabled`, o slot 1 usa `Sram_InitDebugSave` e abre o Map Select.
5. Aperta A no Map Select ("1: Hyrule Field") e espera a 1ª linha `Scene Init`. A partir daí o jogo está em cena.
6. Para cada cena do `plan.json`, o runner:
   1. envia `entrance <hex>`;
   2. espera no log a linha `Scene Init` com o `sceneNum` e a entrada esperados, até `transition_timeout_s`;
   3. espera `settle_s` e captura o quadro em `.bgra` cru e em `.png`;
   4. registra os `OnActorInit` (actorId e params) e os demais hooks.
7. Fecha o jogo e grava `run.json` com:
   - os SHAs do `Save\` antes e depois;
   - o resumo do log: erros, `CrashHandler`, linha de motor e lista de `Scene Init`;
   - o locale do sistema;
   - o SHA do mod adicionado;
   - as entradas enviadas.

O `run` sai com código 3 se abortar (boot, crash ou timeout) ou se a saída já existir. Mesmo abortado, ele grava `run.json` com o motivo em `aborted`.

## Comandos

Execute na pasta `ab\`, em um PowerShell normal, sem outro `soh.exe` aberto e com a janela do jogo visível e não minimizada. Não use o teclado durante o boot.

```powershell
$R='D:\lst33\sdk-stable\upstream-build'; $O='<pasta-liberada-no-claim-do-QA>'
python -I ab_runner.py selftest
# D32: 6 execucoes por lado, no minimo (pode mais). Uma pasta nova por execucao. Todas com este ab_runner e este plan.json.
foreach ($i in 1..6) { python -I ab_runner.py run --runtime <runtime-upstream-9.3.0> --out $O\up-a$i }
foreach ($i in 1..6) { python -I ab_runner.py run --runtime <runtime-do-build>      --out $O\b-a$i }
python -I ab_runner.py compare --a (1..6 | % { "$O\up-a$_" }) --b (1..6 | % { "$O\b-a$_" }) `
    --manual "setlocale=$O\manual\up-notifications.png,$O\manual\b-notifications.png" --out $O\ab.json
echo "compare saiu com $LASTEXITCODE"
# D32/D36: se o 6+6 sair com 2 (so pixel delta 1) ou com 1 (FAIL) so no eixo pixel com todos os outros eixos verdes,
# rodar +4 por lado (up-a7..10, b-a7..10) e repetir o compare com 10+10.
# No 10+10, qualquer pixel estavel diferente que persistir (inclusive delta 1, mesmo o runner saindo com codigo 2) e FAIL no gate.
# variante V1: build + 1 mod so cosmetico (pacote e SHA que o Coordenador indicar); lado A = build sem mod
foreach ($i in 1..6) { python -I ab_runner.py run --runtime <runtime-do-build> --out $O\v1-a$i --add-mod <pacote.shipmod> }
python -I ab_runner.py compare --a (1..6 | % { "$O\b-a$_" }) --b (1..6 | % { "$O\v1-a$_" }) --out $O\v1.json
```

**A/A de controle (D34):** prova que o `compare` dá 0 com o mesmo jogo nos dois lados. Use as 10 execuções do 9.3.0 da QA-SDK-V1-UPSTREAM6 (`qa-final\upstream\runs\`), todas do mesmo boot v2:

```powershell
$Q='D:\Desenvolvimento\Testes_LSG\lst33\sdk-v1\qa-final\upstream\runs'
python -I ab_runner.py compare --controle-aa --a (1..6 | % { "$Q\up6-$_" }) --b (7..10 | % { "$Q\up6-$_" }) --out aa.json   # espera 0
python -I ab_runner.py compare --controle-aa --a (7..10 | % { "$Q\up6-$_" }) --b (1..6 | % { "$Q\up6-$_" }) --out aa-inv.json   # espera 0
```

`--controle-aa` aceita 4 por lado (D16) e exige o mesmo `soh.exe` e o mesmo `oot.o2r` em todas as execuções (senão, código 3). Não use para o A/B final.

Lado A é a referência (upstream; no V1, o build sem mod). Lado B é o build em teste. Não misture execuções de lados, runtimes ou boots diferentes num lado: o `compare` reprova (lado) ou recusa (boot, código 3).

Códigos de saída do `compare` (D19, D32):

| código | veredito |
|---|---|
| 0 | PASS |
| 1 | FAIL: pixel estável com Δ≥2, save, log, transição, motor, atores, hooks, lado ou execução abortada |
| 2 | REVIEW ou INCONCLUSIVO (nunca conta como aprovado): só pixel Δ1 (D32; no 10+10, qualquer Δ1 persistente é FAIL no gate mesmo saindo 2, D36), `oot.o2r` diferente entre os lados, captura manual diferente, ou menos de 6 de 8 cenas cobertas |
| 3 | erro de uso ou de captura: menos de 6 execuções num lado (4 com `--controle-aa`), pasta repetida, `run.json` ausente/inválido, boot ou plano misturados, execução sem plano reconhecível, `--controle-aa` com exe ou `oot.o2r` diferentes, captura `.bgra` ausente ou de tamanho diferente, PNG manual ilegível, opção inválida |

Opções do `compare`:

- `--manual NOME=a.png,b.png`: captura manual (ex.: setlocale). Diferença = REVIEW.
- `--save-ignore caminho/do/campo`: soma um campo à lista de campos ignorados do save.
- `--controle-aa`: A/A de controle (D34), mínimo 4 por lado, mesmo exe e `oot.o2r`.

Não há mais `--frame-tolerance` nem `--min-stable`; passar uma delas é erro de uso (3).

## Critérios por cena (`compare`)

Cada critério vale para **todas** as execuções dos dois lados, não só para a primeira (A1).

| item | PASS | o que reprova |
|---|---|---|
| transição | `Scene Init` (scene, entrada) no log, na ordem do roteiro, depois do boot, em todas as execuções | linha ausente ou fora de ordem, ou cena pulada, em qualquer execução |
| atores | mesma contagem de cada (actorId, params) dos `OnActorInit` que A1, em todas as execuções, contados a partir da entrada na cena nova (Q2, Q3) | ator a mais ou a menos em qualquer execução; o relatório lista o que sobra de cada lado com a contagem |
| hooks | mesma sequência de hooks além dos atores que A1 | qualquer diferença |
| captura | `.bgra` presente e do mesmo tamanho em todas as execuções | ausente ou tamanho diferente → `ERRO` (código 3) |
| quadro (D16/D19/D32/D36) | cobertura ≥ 1 % e zero diferença A≠B nos pixels estáveis dos dois lados (tolerância 0) | `DIFF` numa cena com cobertura ≥ 1 %: com algum Δ≥2 → FAIL; só Δ1 → REVIEW (código 2). Se o 6+6 falhar só no eixo pixel com todos os outros eixos verdes (ou sair REVIEW por Δ1), roda +4 por lado para 10+10; no 10+10, qualquer pixel estável persistente (inclusive Δ1, mesmo com saída 2 do runner) é FAIL no gate |

Pixel estável de um lado = igual (RGB, alfa ignorado) em todas as execuções daquele lado. Cobertura da cena = fração de pixels estáveis nos dois lados (interseção). Cena com cobertura < 1 % fica `INCONCLUSIVO` só no eixo pixel: não reprova e não conta como coberta; as checagens duras (transição, atores, hooks, captura) continuam valendo nela.

Para cada cena o relatório traz `stable_a`, `stable_b`, `stable` e `stable_fraction` (cobertura), `pixels_diff_raw` (A1×B1), `diff_stable`, `delta_hist` (delta máximo por canal), `diff_stable_one_channel_d1` (Δ=1 em um canal só) e `bbox`.

Critérios gerais:

| item | o que reprova |
|---|---|
| lado | exe, `oot.o2r`, `soh.o2r`, mods, SHA do mod, modo do motor ou "é Link-Span" diferente entre as execuções de um lado (execução trocada de lado ou runtime errado) |
| o2r | `oot.o2r` diferente entre os lados → REVIEW (R2) |
| log | log ausente ou `CrashHandler` em qualquer execução; erro que aparece em alguma execução B e em nenhuma A |
| motor | execução sem mod válido que loga `Link-Span: motor alargado`; execução com linha `Link-Span:`/`ShipLua` no log (em qualquer lado) sem nenhuma linha `Link-Span: motor ...` (R1, D28) |
| save | qualquer diferença em `Save\*` (JSON) de qualquer execução contra A1, fora de `fileCreatedAt`, inclusive `tipo` (int × float) e seção só num lado |
| run | `run.json` com `aborted` em qualquer execução |
| cobertura | menos de 6 de 8 cenas (mesma proporção, arredondada para cima, com outro número de cenas) com cobertura ≥ 1 % → INCONCLUSIVO |
| manual | captura manual diferente → REVIEW (precisa de olho humano para ler o texto) |

Mod válido (A6): `.shipmod` ou pasta com `manifest.toml` em `rt\mods`. O `compare` recalcula a lista a partir da cópia `rt\mods`; sem a cópia, só os nomes `.shipmod` do `run.json` contam.

**Veredito** (em ordem):

1. `ERRO` (3) se faltar captura ou o tamanho do quadro divergir.
2. `FAIL` (1) se houver qualquer item que reprova.
3. `REVIEW` (2) se houver só pixel Δ1 (D32), `oot.o2r` diferente entre os lados ou captura manual diferente.
4. `INCONCLUSIVO` (2) se menos de 6 de 8 cenas tiverem cobertura ≥ 1 %.
5. `PASS` (0): zero achado de pixel nas cenas cobertas, ≥ 6 de 8 cenas cobertas, e save/log/transição/motor/atores verdes em todas as execuções.

Antes de tudo, o `compare` confere o número de execuções (D32/D34), pastas repetidas e o boot/plano (Q1); qualquer falha aí é erro 3 e não gera relatório.

**V1:** um mod só cosmético não deve ligar o motor alargado (D1, chave `engine`). Atores, hooks e transições devem ficar iguais. O quadro só pode mudar onde o mod atua. O `bbox` e os mapas de pixel ajudam nessa leitura. Seções `linkspan` ou `unbound` no save são diferença de save e aparecem no relatório.

## Passos manuais (o runner não cobre)

- **setlocale:**
  1. Nos dois exes, abra Settings > Notifications com a mesma janela (640x480).
  2. Capture com `PrintWindow` ou print da janela, com o mesmo enquadramento.
  3. Passe as duas capturas com `--manual`.
  4. Leia os números: `10,0` contra `10.0`.
- **Diálogo longo:** Saria, ou uma placa em Kokiri. Exige input.
- **Kaleido, área 22:** pause (Start).
- **Noite em Hyrule Field:** o arquivo novo começa de dia.

## Limites

- A posição do Link não volta pelo Sail nem pelo log. Ela só aparece de forma indireta, pelo quadro.
- O quadro capturado depende do tempo real. Por isso a prova de quadro exige 6 execuções por lado (D32). Com 5×4, um A/A puro do 9.3.0 deixou 75 px estáveis diferentes em Zora (67 com Δ1, 8 com Δ2 a Δ92). Cena muito animada tem cobertura baixa e pode ficar INCONCLUSIVO no eixo pixel.
- `DebugEnabled=1` e o Sail ficam ligados nos dois exes, só na cópia. Com o Sail ligado, os dois ativam `DarkLinkFixes` (achado 4 do parecer), de forma simétrica. Não há Dark Link nas 8 cenas.
- O boot por teclado depende do mapeamento padrão (X=A, espaço=START) e dos tempos de `plan.json`. Se o boot falhar, veja as capturas em `boot-input\`.
- O `run` 2.1 rodou 10 vezes com o 9.3.0 na QA-SDK-V1-UPSTREAM6. A R3 mudou no `run` só o que ele grava no `run.json` (`o2r`, `boot_id`, `plan_sha256`, `clock_anchor` e o corte de atores por cena); isso ainda não rodou com o jogo. Validado sem jogo: `selftest`, 86 testes unitários (R4), mutações e o `compare` sobre as 20 execuções reais.
- O corte de atores (Q3) supõe que o Player é o primeiro ator de cada cena e que só o que ele cria no próprio init chega até 5 ms antes dele. Foi o que se viu nas execuções reais (Navi e Player no mesmo instante; as pedras da cena anterior, 53 ms antes). Limites conhecidos do corte (R3 D3/D4/D6): os 5 ms medem o relógio do host na chegada do evento (D4), os atores descartados antes do Player (`actors_dropped`) ficam apenas informativos e não entram no veredito (D3), e se o `sail-events.jsonl` de uma execução antiga não alinhar com `run.json` a execução fica sem corte com aviso em `actors_source` (D6, falha para o lado seguro).
