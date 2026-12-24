R"LUA(
startPwm(0, 100, 0.0)

local runTimer = nil
local heaterLatchedOn = false

function onTick()
    local rpm = getSensor("RPM") or 0
    local clt = getSensor("CLT") or 0

    -- Engine stopped or stalling: turn heater off and delete timer
    if rpm < 300 then
        if heaterLatchedOn or runTimer ~= nil then
            heaterLatchedOn = false
            runTimer = nil
            setPwmDuty(0, 0.0)
            print("LUA: WB Heater OFF (PE6 = 0V)")
        end
        return
    end

    -- Already latched ON while engine is running
    if heaterLatchedOn then
        return
    end

    -- Require RPM > 500 and CLT > 40C before starting 10s countdown
    if rpm > 500 and clt > 40 then
        if runTimer == nil then
            runTimer = Timer.new()
            runTimer:reset()
        end

        if runTimer:getElapsedSeconds() >= 10.0 then
            heaterLatchedOn = true
            runTimer = nil
            setPwmDuty(0, 1.0)
            print("LUA: WB Heater ON (PE6 = 3.3V)")
        end
    else
        -- Delete timer if RPM drops below 500 or CLT is <= 40C before 10s completes
        runTimer = nil
    end
end
)LUA"
