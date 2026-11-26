local ship = require("ship")

local frames = 0
local last_status = nil

local function call(name, value)
    local result, failure = ship.native.call(name, value or "")
    if result then
        ship.log.info("grass-v: " .. result)
    else
        ship.log.warn("grass-v " .. name .. " falhou: " .. tostring(failure))
    end
end

ship.hotkeys.register("grass_phase_v_toggle", {
    default = "V",
    label = "Vegetacao dinamica: ligar/desligar",
}, function()
    call("toggle", "toggle")
end)

ship.hotkeys.register("grass_phase_v_preset", {
    default = "F7",
    label = "Vegetacao dinamica: proximo preset",
}, function()
    call("preset", "cycle")
end)

ship.hotkeys.register("grass_phase_v_debug", {
    default = "F8",
    label = "Vegetacao dinamica: diagnostico",
}, function()
    call("debug", "toggle")
end)

ship.events.on("game.frame", function()
    frames = frames + 1
    if frames % 180 ~= 0 then
        return
    end
    local status, failure = ship.native.call("status", "")
    local current = status or ("falhou: " .. tostring(failure))
    if current ~= last_status then
        ship.log.info("grass-v: " .. current)
        last_status = current
    end
end)
