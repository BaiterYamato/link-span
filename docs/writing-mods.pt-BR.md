[English](writing-mods.md) · **Português (Brasil)**

# Escrevendo mods Lua para Link-Span

Crie um mod, teste seu comportamento sem jogo e instale-o em um host Link-Span. Este guia usa a **API Lua 1.0.0** (`kApiVersion = "1.0.0"`). O corte `sdk-v1.0.0` cobre o Shipwright (OoT); o 2Ship2Harkinian (MM) segue na linha anterior até sua fatia própria. Recursos individuais dependem das capabilities anunciadas pelo host.

Comece com [hello-world](https://github.com/BaiterYamato/link-span-examples/tree/main/lua/hello-world). Continue com [frame-counter](https://github.com/BaiterYamato/link-span-examples/tree/main/lua/frame-counter) para timers, hotkeys, storage e testes. Esses exemplos ficam em outro repositório e não acompanham o Link-Span. As pastas `tests/fixtures/mods/` do core são fixtures de teste.

Consulte a [referência da API](../generated/docs/api-reference.pt-BR.md), as [definições LuaDoc](../generated/lua/shiplua.lua) e a [referência do manifesto](manifest.pt-BR.md). Também existem mods nativos; veja [native-mods.md](native-mods.pt-BR.md).

## 1. Crie uma pasta e um manifesto

Um mod descompactado precisa de dois arquivos. `tests/` é opcional e contém os testes Lua do runner mock.

```text
my-mod/
  manifest.toml
  main.lua
  tests/
    my_mod_test.lua
```

`manifest.toml` mínimo para um mod novo usando a API atual:

```toml
id = "community.my_mod"
name = "My Mod"
version = "0.1.0"
api = ">=1.0.0 <2.0.0"
engine = "upstream"
entrypoint = "main.lua"
```

Os cinco campos obrigatórios (`id`, `name`, `version`, `api`, `entrypoint`) são strings não vazias. Escolha um id único e estável; o estilo domínio invertido é recomendado. `engine = "upstream"` é o padrão para `api >= 1.0.0` e mantém o motor original do Shipwright 9.3.0; declare `engine = "extended"` apenas se o mod exigir o motor estendido do Link-Span. Omitir `games` permite qualquer host. Adicione `games = ["oot"]` para um mod exclusivo de OoT ou `games = ["mm"]` para MM, antes de qualquer cabeçalho de tabela TOML.

A faixa `api` descreve a API Lua, não a versão do jogo. `>=1.0.0 <2.0.0` atende à API 1.0.0 (`kApiVersion`). Amplie a faixa somente depois de conferir cada API suportada. Uma faixa terminada em `<1.0` (como `>=0.5 <0.6`) é recusada por um host 1.0.0 e pelo `shiplua_manifest_validator`.

Você pode gerar uma estrutura inicial no checkout do core com `python tools/shipmod.py new my-mod --dir mods --author "Seu Nome"`. Consulte as opções exatas em [shipmod-cli.pt-BR.md](shipmod-cli.pt-BR.md).

### Requisitos do manifesto em resumo

| Campo ou tabela | Tipo | Finalidade |
| --- | --- | --- |
| `id`, `name`, `version`, `api`, `entrypoint` | Strings | Identidade, versão, faixa de API e entrypoint Lua obrigatórios |
| `[capabilities] required` | Array | Suporte ausente no host impede a carga |
| `[capabilities] optional` | Array | Detecte melhorias com `ship.capabilities.has` |
| `[resources] required` | Array | Caminhos do VFS exigidos; ausência impede a carga antes de executar Lua ou DLL |

Para um mod OoT que usa um ícone e um modelo do jogo:

```toml
[resources]
required = [
  "textures/icon_item_static/gItemIconHammerTex",
  "objects/object_gi_hammer/gGiHammerDL",
]
```

Os caminhos são relativos ao VFS, sem `__OTR__`, barras invertidas ou `..`. O host consulta os arquivos montados em cada inicialização; a presença não é armazenada em cache. Um recurso obrigatório ausente impede a carga antes de executar Lua ou DLL. Sem a sonda de recursos do host, um mod que declara esses requisitos é recusado.

Consulte os demais campos em [manifest.pt-BR.md](manifest.pt-BR.md).

## 2. Escreva o entrypoint

Coloque isto em `main.lua`, seguindo o `hello-world`:

```lua
local ship = require("ship")

ship.events.on("game.ready", function(event)
    ship.log.info("Hello from " .. ship.game.id()
        .. " host=" .. ship.game.host_version()
        .. " API=" .. event.api_version)
end)
```

O entrypoint executa uma vez **por carregamento**. Registre callbacks no nível superior. O runtime não chama uma função Lua chamada `init`, e retornar uma tabela com `init` não inicializa o mod. Se preferir uma função auxiliar `init`, chame-a explicitamente.

`game.ready` informa que o host está pronto; não significa que um save ou uma cena jogável foi carregado. Use `save.loaded`, `scene.enter` ou um recurso disponível de estado de gameplay quando a ação exigir um jogador em uma cena. O host emite `game.shutdown` no encerramento; não dependa dele para recuperação após crash. O unload libera subscriptions, hotkeys, timers e atores pertencentes ao mod. Recarregar executa o entrypoint novamente.

### Módulos

`require("ship")` continua fornecendo a API interna. Para dividir o mod em arquivos Lua, use nomes como `require("lib.math2")`: o runtime carrega `lib/math2.lua` dentro da pasta do próprio mod.

```lua
-- lib/math2.lua
return { double = function(x) return x * 2 end }
```

```lua
-- main.lua ou tests/require_test.lua
local m = require("lib.math2")
assert(m.double(21) == 42)
assert(require("lib.math2") == m)
```

O nome aceita de 1 a 8 segmentos separados por ponto, cada um com letras ASCII, dígitos ou `_`. Não inclua `.lua`, barras ou segmentos vazios. Caminhos absolutos, `..` e links simbólicos no caminho do arquivo são recusados. O carregador não procura módulos de outros mods, bibliotecas nativas ou pacotes do sistema.

Cada módulo pode ter até 1 MiB e cada mod pode carregar até 64 módulos locais, contando os que estão em execução. `ship` não consome esse limite. O resultado fica no cache privado do mod até o unload; `nil` ou ausência de retorno vira `true`, e `false` também fica no cache. Uma nova carga do mod começa com cache vazio.

Ciclos geram `require cycle at '<nome>'`; nomes inválidos geram `invalid module name '<nome>'`. Arquivos ausentes ou recusados pelo resolver geram `module '<nome>' not found`; arquivos maiores que 1 MiB geram `module '<nome>' is too large`; o 65º módulo gera `too many modules`. Falhas de sintaxe ou execução preservam o chunk `<mod id>/<caminho.lua>` e removem a entrada pendente do cache, permitindo tentar novamente. Mods criados apenas com `LoadModFromManifestAndSource`, sem pasta, só têm acesso a `require("ship")`.

Inclua os arquivos dos módulos no pacote `.shipmod`. O `ModTestRunner` também permite `require` dos mesmos módulos em `tests/*.lua`.

## 3. Detecte recursos antes de usá-los

`ship.game.id()` retorna `"oot"` ou `"mm"`. `ship.game.host_version()`, `ship.runtime.version()` e `ship.api.version()` informam versões distintas. Registre mensagens com `ship.log.debug`, `info`, `warn` ou `error`.

Coloque recursos essenciais em `[capabilities].required`; o carregamento falha quando o host atual não anuncia algum deles. Coloque melhorias em `optional` e verifique-as em runtime. A declaração opcional não implementa nem ativa um recurso.

```toml
[capabilities]
required = ["core.events"]
optional = ["core.timers", "core.input", "core.storage", "hud.draw"]
```

```lua
for _, name in ipairs(ship.capabilities.list()) do
    ship.log.debug(name)
end

if ship.capabilities.has("oot.player.jump")
    and ship.oot and ship.oot.player
    and type(ship.oot.player.jump) == "function" then
    -- Register an action that calls ship.oot.player.jump() in gameplay.
end
```

O schema lista contratos da API, inclusive capabilities planejadas; não promete que todo build de host implemente todas. Verifique a capability e o namespace/função para bindings específicos do host. O [exemplo jump](https://github.com/BaiterYamato/link-span-examples/tree/main/lua/jump) segue esse padrão.

Uma **capability** descreve suporte do host. Uma **permissão** autoriza o mod chamador. Operações de atores precisam das duas. Veja permissões e padrões em [manifest.pt-BR.md](manifest.pt-BR.md).

## 4. Assine eventos

`ship.events.on(name, callback)` retorna um handle de subscription. A forma `ship.events.on(name, { priority = 10 }, callback)` define a prioridade do callback. Prioridades menores executam antes dentro do mesmo mod; a ordem entre mods também considera ordem de carregamento e prioridade do mod. Chame `ship.events.off(handle)` para remover uma subscription ativa do seu mod.

```lua
local frames = 0
local subscription = ship.events.on("game.frame", { priority = 10 }, function(event)
    frames = frames + 1
    if frames % 300 == 0 then
        ship.log.info("Observed frames=" .. frames .. ", host frame=" .. event.frame)
    end
end)
```

Eventos comuns de observação:

| Evento | Campos do payload | Recurso a verificar |
| --- | --- | --- |
| `game.ready` | `game_id`, `host_version`, `runtime_version`, `api_version` | Ciclo de vida central |
| `game.frame` | `frame` | Ciclo de vida central |
| `game.shutdown` | Nenhum | Ciclo de vida central |
| `input.hotkey` | `action`, `key` | Bridge de input; prefira `core.input` |
| `scene.enter` | `scene_id` | `scene.events` |
| `actor.init`, `actor.update` | Snapshot `actor`: `handle`, `actor_id`, `category` | `actor.events` |
| `actor.destroy` | `handle` | `actor.events` |
| `save.loaded` | `slot` | `save.events` |
| `text.open` | `text_id` | `text.events` |
| `audio.sequence_started` | `player_index`, `sequence_id` | `audio.sequence.events` |

Eventos de observação não cancelam o comportamento do motor. Em hooks de transformação, o host define o resultado significativo; use `ship.hooks.result(value)` dentro do callback, sem presumir que um retorno Lua ou edição do payload controle o motor. O contrato OoT `input.action` usa `input.actions` e possui `action`, `pressed`, `source`. Consulte o [schema de eventos](../schema/events.yml) e a referência da API para a lista completa de hooks.

### Resultado de evento transform

`ship.hooks.result(value)` só vale dentro do callback de um evento `transform`. O valor substitui o resultado que o bridge entrega ao ponto nativo. Aceita booleano, número finito ou texto; fora desse callback a chamada falha.

```lua
if ship.capabilities.has("hooks.bridge") then
    ship.events.on("hook.oot.player.speed.run", function(payload)
        ship.hooks.result(payload.speed * 0.8)
    end)
end
```

Consulte [schema/events.yml](../schema/events.yml) para identificar eventos `transform`. Eventos `observe` não aceitam resultado.

### Velocidade do jogador (capability `player.speed`)

```lua
if ship.capabilities.has("player.speed") then
    local applied = ship.player.set_speed_multiplier(1.15)
    -- 1.0 restaura; valores fora de 0.1 a 5.0 devolvem false.
end
```

Sem a capability ou o handler do host, a chamada falha com `unsupported`.

## 5. Adicione timers e hotkeys

Timers usam **frames do host**, não milissegundos. Atrasos e intervalos precisam ser inteiros positivos. `after` executa uma vez; `every` repete. Guarde o handle retornado para cancelar o timer antes do unload.

```lua
if ship.capabilities.has("core.timers") then
    local timer = ship.timer.every(10, function()
        ship.log.debug("ten more frames")
    end)
    ship.timer.after(60, function()
        ship.timer.cancel(timer)
    end)
end

if ship.capabilities.has("core.input") then
    ship.hotkeys.register("count", { default = "C", label = "Increment counter" }, function()
        ship.log.info("Counter hotkey pressed")
    end)
end
```

Use um id estável de hotkey e um label legível. `default` é a associação inicial; o host pode permitir remapeamento pelo jogador. Não fixe suposições sobre a associação ativa ou conflitos com outros mods. `ship.hotkeys.register` retorna um booleano; o registro exige um provider de input.

### Página de menu declarativa (capability `core.menu`)

No OoT, `ship.menu.register(page)` publica uma página de menu do mod. Teste a capability: a função existe no núcleo, mas um host sem o adaptador levanta `unsupported`. MM ainda não anuncia `core.menu`. Widgets com valor usam `ship.storage` do próprio mod.

```lua
if ship.capabilities.has("core.menu") then
    ship.menu.register({
        id = "meu_mod", title = "Meu Mod", sidebar = "Meu Mod",
        widgets = {
            { id = "toggle", type = "checkbox", label = "Ativo",
              storage_key = "active", default = true },
            { id = "modo", type = "action", label = "Modo",
              icon_path = "textures/icon_item_static/gItemIconHammerTex",
              selected = true,
              on_activate = function() ship.log.info("modo acionado") end },
        },
    })
end
```

`icon_path` é caminho relativo de recurso: não use `..`, barra invertida, `:` ou NUL. `selected` só é válido em `action` com `icon_path` e é apenas visual; a ação não é persistida automaticamente. O registro valida a página inteira antes de publicar; um registro válido substitui a página com o mesmo `(mod, id)`. Consulte widgets, limites, callbacks e input na [RFC 0025](../rfcs/0025-mod-menu.md).

## 6. Armazene valores com fallback

`ship.storage.get(key, default)` retorna o valor, o padrão fornecido ou `nil` quando ausente. `set(key, value)` aceita **booleanos, números e strings**, não tabelas, funções ou handles de atores. `delete(key)` informa se uma chave foi removida; `clear()` retorna a quantidade removida. O namespace das chaves usa o id do manifesto.

Storage é fornecido pelo host. No OoT, o host cria `shiplua-storage.bin` no diretório do aplicativo e anuncia `core.storage`. O mock oferece storage em memória. Detecte a capability nos demais hosts. Esta adaptação do `frame-counter` continua funcionando sem persistência:

```lua
local ship = require("ship")
local persistent = ship.capabilities.has("core.storage")
local memory = {}

local function read_number(key)
    if persistent then
        return tonumber(ship.storage.get(key)) or 0
    end
    return memory[key] or 0
end

local function increment(key)
    local value = read_number(key) + 1
    if persistent then
        ship.storage.set(key, value)
    else
        memory[key] = value
    end
    return value
end

ship.events.on("game.ready", function()
    ship.log.info(persistent and "Counter has storage" or "Counter is in memory")
end)

if ship.capabilities.has("core.timers") then
    ship.timer.every(10, function() increment("ticks") end)
end

if ship.capabilities.has("core.input") then
    ship.hotkeys.register("count", { default = "C", label = "Increment counter" }, function()
        ship.log.info("count=" .. increment("count"))
    end)
end
```

`core.storage.shared` só aparece sob o launcher Link-Span; fora dele, use fallback quando precisar do mesmo estado entre jogos. Para estado compartilhado entre OoT e MM, detecte separadamente `core.storage.shared` e use `ship.storage.shared.get/set/delete/clear`. O mesmo id de mod fornece o namespace nos dois jogos. Storage local não implica storage compartilhado. Declarar permissão de storage não cria um backend. Faça gravações pequenas; operações de storage podem lançar erros Lua por valores inválidos, falta de suporte ou limites de recursos.

## 7. Crie e gerencie atores

Siga [actor-spawn](https://github.com/BaiterYamato/link-span-examples/tree/main/lua/actor-spawn). Seu manifesto adiciona estas tabelas:

```toml
[capabilities]
required = ["actor.spawn", "actor.destroy", "actor.exists", "core.input"]

[permissions]
grants = ["world.entities.create", "world.entities.destroy", "world.entities.read"]

[limits]
actors = 1
```

Substitua tabelas existentes em vez de declarar a mesma tabela TOML duas vezes. Os grants autorizam, respectivamente, criar, destruir e consultar um ator pertencente ao mod. Adicione isto a um entrypoint:

```lua
local actor_type = ship.game.id() == "oot" and "oot.en_dog" or "mm.en_dg"
local active = nil

ship.hotkeys.register("spawn_actor", { default = "K", label = "Toggle actor" }, function()
    if active then
        local alive, err = ship.actor.exists(active)
        if err then ship.log.warn(err.code .. ": " .. err.message); return end
        if alive then
            local ok, destroy_err = ship.actor.destroy(active)
            if not ok then
                ship.log.warn(destroy_err.code .. ": " .. destroy_err.message)
                return
            end
            active = nil
            return
        end
        active = nil
    end

    local handle, err = ship.actor.spawn(actor_type, {
        position = { x = 0, y = 0, z = 0 },
        rotation = { x = 0, y = 0, z = 0 },
    })
    if not handle then
        ship.log.warn(err.code .. ": " .. err.message)
        return
    end
    active = handle
end)
```

A API recebe um nome lógico de ator registrado pelo host e uma posição finita no mundo, com rotação XYZ opcional em graus. Os hosts dos exemplos usam `{0,0,0}` como convenção de posicionamento perto do jogador; isso não é uma API universal de posição relativa. A disponibilidade do ator também depende da cena atual e dos objetos carregados.

Handles são opacos e pertencem ao mod chamador. Não os fabrique, edite ou serialize. Mudanças de cena invalidam handles antigos. `exists` retorna `false` para um handle próprio expirado; confira o segundo retorno para outras falhas. Spawn retorna `nil, err` em caso de falha; destroy/exists retornam um booleano e uma tabela opcional de erro. Os erros possuem `code` e `message`.

O limite padrão de atores no manifesto é 16; `actors = 1` permite um ator próprio vivo. Zero desativa a criação, e o manifesto não pode superar o limite do host/provider. Destrua atores que não usa mais. O unload limpa os atores próprios. O catálogo e eventuais aliases numéricos de atores dependem do host; não presuma que um id ou nome de um jogo funcione no outro.

## 8. Desenhe um HUD pequeno

Desenho de HUD é um contrato de OoT. Detecte `hud.draw` e o binding, e desenhe dentro de `hook.oot.hud.draw`, não em um timer ou callback arbitrário de frame:

```lua
if ship.capabilities.has("hud.draw") and ship.hud
    and type(ship.hud.draw_text) == "function" then
    ship.events.on("hook.oot.hud.draw", function()
        ship.hud.draw_rect(8, 8, 120, 24, 0, 0, 0, 160)
        ship.hud.draw_text("Counter", 12, 12, 255, 255, 255, 255, 1.0)
    end)
end
```

`draw_rect(x, y, w, h, r, g, b, a)` e `draw_text(text, x, y, r, g, b, a, scale)` usam coordenadas de tela e componentes de cor. `draw_ring` é outra primitiva de `hud.draw`. Texturas usam a capability separada `hud.icons` e `draw_icon(path, x, y, w, h, { alpha = 255 })`. O desenho exige o contexto ativo de HUD do host; consulte assinaturas e erros na referência da API. O runner mock não renderiza um HUD.

## 9. Trate erros e respeite o sandbox

Cada mod Lua tem seu próprio estado. O sandbox fornece base, coroutine, table, string, math, UTF-8 e uma tabela `os` restrita (`time`, `clock`, `date`, `difftime`). Omite `io`, `debug`, `package`, `dofile`, `loadfile` e operações perigosas de `os`. Use as APIs fornecidas para operações no host e persistência.

Um erro no entrypoint rejeita aquele carregamento. Erros de callback são registrados e isolados; falhas repetidas podem desativar a subscription, hotkey ou timer repetitivo que falhou. Corrija o primeiro traceback em vez de depender de novas tentativas. Operações de atores usam erros estruturados; muitas outras funções lançam erros Lua. Use `pcall` somente quando puder tratar a falha deliberadamente, e confira resultados `false` quando documentados. Mantenha callbacks curtos e evite loops sem limite; isolamento não torna um loop infinito seguro para o jogo.

| Sintoma | Ação |
| --- | --- |
| Faixa `api` não cobre 1.0.0 | Atualize para `>=1.0.0 <2.0.0` (e declare `engine = "upstream"` ou `"extended"`) e refaça o pacote |
| Capability obrigatória indisponível | Use um host compatível ou torne a melhoria opcional com detecção |
| `permission_denied` em chamada de ator | Adicione o grant `world.entities.*` correspondente |
| Ator retorna `invalid_argument` | Confira o nome lógico do host e o transform |
| Ator retorna `invalid_state` | Aguarde gameplay/cena válida e objetos necessários |
| Ator retorna `resource_limit` | Libere atores antigos; respeite limites do manifesto e host |
| Storage retorna `unsupported` | Use fallback em memória ou exija backend compatível |
| Hotkey não dispara | Confira suporte a input, associação atual e mods conflitantes |
| `require` rejeita módulo | Confira o nome, o arquivo dentro da pasta do mod, ciclos e os limites de módulos descritos acima |

Códigos de erro estruturado incluem `unsupported`, `invalid_argument`, `invalid_handle`, `invalid_state`, `permission_denied`, `resource_limit`, `host_failure` e `script_failure`.

## 10. Teste sem o jogo

Valide o manifesto e execute testes de comportamento no mock. No checkout do core, usando seu mod copiado:

```powershell
python tools/shipmod.py validate mods/my-mod
python tools/shipmod.py test mods/my-mod --game oot
python tools/shipmod.py test mods/my-mod --game mm
```

Para o contador com storage acima, coloque isto em `tests/my_mod_test.lua`:

```lua
local ship = require("ship")

describe("counter", function()
    it("increments on the hotkey", function()
        mock.reset()
        assert.equals(1, mock.input.press("C"))
        assert.equals(1, ship.storage.get("count"))
    end)

    it("ticks every ten frames", function()
        mock.reset()
        mock.timer.advance(9)
        assert.is_nil(ship.storage.get("ticks"))
        mock.timer.advance(1)
        assert.equals(1, ship.storage.get("ticks"))
    end)
end)
```

O runner carrega o entrypoint e emite `game.ready` antes de cada arquivo de teste. `mock` e a DSL `describe`/`it`/`assert` estendido existem apenas nos testes. Ele cria um mock novo por arquivo, não por `it`. `mock.reset()` limpa o estado de teste sem recarregar o entrypoint; use-o deliberadamente. Uma execução bem-sucedida com “nenhum teste encontrado” não testou comportamento.

O mock cobre eventos centrais, timers, hotkeys, storage e atores genéricos. Não comprova renderização, disponibilidade de cena/objeto, input físico, persistência em disco ou viagem entre processos reais. Complete essas verificações em cada jogo suportado. Veja [shipmod-cli.pt-BR.md](shipmod-cli.pt-BR.md).

## 11. Empacote e instale

Um `.shipmod` é um ZIP com `manifest.toml` e o entrypoint **na raiz**. O CLI não possui `pack`. Para um mod de dois arquivos, use o empacotador determinístico de conformance do core:

```powershell
python tests/conformance/PackageHelloWorld.py mods/my-mod dist/my-mod.shipmod
python tools/shipmod.py validate dist/my-mod.shipmod
```

Esse script empacota **somente** `main.lua` e `manifest.toml`. Para incluir testes ou assets adicionais, siga a receita explícita de ZIP em [shipmod-cli.pt-BR.md](shipmod-cli.pt-BR.md). No PowerShell, crie um `.zip` com `Compress-Archive` e renomeie para `.shipmod`; não passe um destino `.shipmod` diretamente ao `Compress-Archive`.

Sob o launcher, instale em `mods/` compartilhada ao lado de `link-span.exe`. Em hosts standalone, use a pasta de mods configurada daquele host. Copie a pasta completa ou o pacote do mod, evitando instalar ambos com o mesmo id de manifesto. O [README dos exemplos](https://github.com/BaiterYamato/link-span-examples/blob/main/README.md) documenta a instalação dos exemplos Lua como pastas.

Reinicie o host, confira no log `loaded mod` e eventuais mensagens de rejeição, e acione o recurso no contexto de gameplay necessário. Validação de manifesto não executa Lua. Veja [manifest-validator.pt-BR.md](manifest-validator.pt-BR.md) e [host-integration.pt-BR.md](host-integration.pt-BR.md).

## 12. Adicione recursos cross-world quando disponíveis

Assets de outro jogo e viagem para esse jogo são recursos diferentes. Veja caminhos de recursos em [cross-world-assets.pt-BR.md](cross-world-assets.pt-BR.md). Viagem usa `world.travel` e `ship.world.travel(world, destination)`; o [launcher](launcher.pt-BR.md) supervisiona a troca de processo. Um mod que exige os dois jogos declara `requires_both_games = true`; `games = ["oot", "mm"]` só significa que suporta qualquer host. Siga [link-home-to-clock-tower](https://github.com/BaiterYamato/link-span-examples/tree/main/lua/link-home-to-clock-tower) e teste numa instalação que anuncie viagem.
