local ship = require("ship")

local frames = 0
local last_status = nil

ship.hotkeys.register("grass_002_toggle", {
    default = "G",
    label = "GRASS-002: alternar mancha de grama",
}, function()
    local result, failure = ship.native.call("toggle", "")
    if result then
        ship.log.info("grass-002: " .. result)
    else
        ship.log.warn("grass-002 toggle falhou: " .. tostring(failure))
    end
end)

ship.events.on("game.frame", function()
    frames = frames + 1
    if frames % 120 ~= 0 then
        return
    end

    local status, failure = ship.native.call("status", "")
    local current = status or ("falhou: " .. tostring(failure))
    if current ~= last_status then
        ship.log.info("grass-002: " .. current)
        last_status = current
    end
end)
