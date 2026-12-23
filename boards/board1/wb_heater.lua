// File: firmware/config/boards/<your_board>/wb_heater.lua
R"LUA(
startPwm(0, 100, 0.0)

local runTimer = nil
local heaterLatchedOn = false

function onTick()
    local rpm = getSensor("RPM") or 0

    if rpm < 300 then
        if heaterLatchedOn or runTimer ~= nil then
            heaterLatchedOn = false
            runTimer = nil
            setPwmDuty(0, 0.0)
        end
        return
    end

    if heaterLatchedOn then
        return
    end

    if rpm > 500 then
        if runTimer == nil then
            runTimer = Timer.new()
        end

        local clt = getSensor("CLT") or 0
        if runTimer:getElapsedSeconds() >= 10.0 and clt > 40 then
            heaterLatchedOn = true
            runTimer = nil
            setPwmDuty(0, 1.0)
        end
    end
end
)LUA"
