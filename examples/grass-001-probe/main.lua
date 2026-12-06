local ship = require("ship")

-- GRASS-001 é um probe de capacidade: não desenha vegetação. A DLL consulta uma
-- grade 3x3 ao redor do Link apenas em Hyrule Field e publica o último resultado.
local frames = 0
local last_status = nil

ship.events.on("game.frame", function()
    frames = frames + 1
    if frames % 100 ~= 0 then
        return
    end

    local status, failure = ship.native.call("status", "")
    local current = status or ("falhou: " .. tostring(failure))
    if current ~= last_status then
        ship.log.info("grass-001: " .. current)
        last_status = current
    end
end)
