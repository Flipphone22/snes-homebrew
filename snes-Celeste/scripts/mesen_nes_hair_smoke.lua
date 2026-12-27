local projectRoot = os.getenv("SNES_CELESTE_ROOT") or "."
local buildDir = projectRoot .. "/build-nes"
local outPath = buildDir .. "/mesen_nes_hair_result.txt"

local function write_result(text)
    local f = io.open(outPath, "w")
    if f then
        f:write(text)
        f:close()
    end
end

local function load_map_symbols(path)
    local symbols = {}
    local f = io.open(path, "r")
    if not f then return symbols end
    for line in f:lines() do
        local addr, name = line:match("^%s*([0-9a-fA-F]+)%s+[0-9a-fA-F]+%s+[%w%.]+%s+%d+%s+([_%w%.]+)%s*$")
        if addr and name then
            symbols[name] = tonumber(addr, 16)
        else
            addr, name = line:match("^%s*([0-9a-fA-F]+)%s+[0-9a-fA-F]+%s+[%w%.]+%s+%d+%s+([_%w%.]+)%s*=")
            if addr and name then symbols[name] = tonumber(addr, 16) end
        end
    end
    f:close()
    return symbols
end

local symbols = load_map_symbols(buildDir .. "/celeste-nes.map")
local ram = emu.memType.nesInternalRam or emu.memType.nesWorkRam or emu.memType.nesMemory
local cpu = emu.memType.nesMemory or emu.memType.nesDebug or ram
local inputState = { up=false, down=false, left=false, right=false, select=false, start=false, a=false, b=false, x=false, y=false, l=false, r=false }

local function set_pad(tbl)
    for k, _ in pairs(inputState) do inputState[k] = false end
    for k, v in pairs(tbl) do inputState[string.lower(k)] = v and true or false end
end

if emu.setInput then
    emu.addEventCallback(function()
        local ok = pcall(function() emu.setInput(inputState, 0) end)
        if not ok then pcall(function() emu.setInput(inputState, 1) end) end
    end, emu.eventType.inputPolled)
end

local function rd8(addr)
    if not addr then return nil end
    local mem = (addr >= 0 and addr < 0x0800) and ram or cpu
    return emu.read(addr, mem, false)
end

local function rd16(addr)
    local lo = rd8(addr)
    local hi = rd8(addr and (addr + 1))
    if lo == nil or hi == nil then return nil end
    return lo + hi * 256
end

local frame = 0
local done = false
local readyFrame = nil
local resetEvents = 0
local HAIR_OAM = 16

local function finish(ok, reason)
    if done then return end
    done = true
    local oam = symbols.OAM_BUF
    local text = string.format(
        "%s reason=%s emuFrames=%d gameFrames=%s room=%s player=%s,%s spawn=%s scroll=%s active=%s ready=%s hx=%s,%s hy=%s,%s oam0=%s,%s hair0=%s,%s,%s hair1=%s,%s,%s old=%s,%s,%s,%s resetEvents=%d",
        ok and "PASS" or "FAIL",
        reason,
        frame,
        tostring(rd16(symbols.GLOBAL_FrameCount)),
        tostring(symbols.GLOBAL_ActiveLevel and rd16(symbols.GLOBAL_ActiveLevel)),
        tostring(symbols.GLOBAL_PlayerData and rd16(symbols.GLOBAL_PlayerData)),
        tostring(symbols.GLOBAL_PlayerData and rd16(symbols.GLOBAL_PlayerData + 2)),
        tostring(symbols.GLOBAL_PlayerData and rd8(symbols.GLOBAL_PlayerData + 0x41)),
        tostring(symbols.s_nesRendererScrollCurrent and rd8(symbols.s_nesRendererScrollCurrent)),
        tostring(symbols.s_nesRendererActive and rd8(symbols.s_nesRendererActive)),
        tostring(symbols["s_nesHairReady"] and rd8(symbols["s_nesHairReady"])),
        tostring(symbols["s_nesHairX.0"] and rd16(symbols["s_nesHairX.0"])),
        tostring(symbols["s_nesHairX.1"] and rd16(symbols["s_nesHairX.1"])),
        tostring(symbols["s_nesHairY.0"] and rd16(symbols["s_nesHairY.0"])),
        tostring(symbols["s_nesHairY.1"] and rd16(symbols["s_nesHairY.1"])),
        tostring(oam and rd8(oam)),
        tostring(oam and rd8(oam + 1)),
        tostring(oam and rd8(oam + HAIR_OAM)),
        tostring(oam and rd8(oam + HAIR_OAM + 1)),
        tostring(oam and rd8(oam + HAIR_OAM + 3)),
        tostring(oam and rd8(oam + HAIR_OAM + 4)),
        tostring(oam and rd8(oam + HAIR_OAM + 5)),
        tostring(oam and rd8(oam + HAIR_OAM + 7)),
        tostring(oam and rd8(oam + 248)),
        tostring(oam and rd8(oam + 249)),
        tostring(oam and rd8(oam + 252)),
        tostring(oam and rd8(oam + 253)),
        resetEvents
    )
    write_result(text)
    if emu.stop then emu.stop(ok and 0 or 1) end
end

write_result("RUNNING")

if emu.eventType and emu.eventType.reset then
    pcall(function()
        emu.addEventCallback(function() resetEvents = resetEvents + 1 end, emu.eventType.reset)
    end)
end

emu.addEventCallback(function()
    if done then return end
    frame = frame + 1

    if frame >= 90 and frame < 210 then
        set_pad({ Start = true })
    elseif readyFrame ~= nil and frame >= readyFrame + 8 and frame < readyFrame + 14 then
        set_pad({ Right = true, B = true })
    elseif readyFrame ~= nil and frame < readyFrame + 90 then
        set_pad({ Right = true })
    else
        set_pad({})
    end

    if resetEvents > 0 then finish(false, "reset") return end
    if not symbols.GLOBAL_ActiveLevel or not symbols.GLOBAL_PlayerData or not symbols.OAM_BUF then
        finish(false, "missing-symbol")
        return
    end

    local room = rd16(symbols.GLOBAL_ActiveLevel)
    local spawnState = rd8(symbols.GLOBAL_PlayerData + 0x41)
    if room == 1 and spawnState == 0xFF and readyFrame == nil then
        readyFrame = frame
    end

    if readyFrame ~= nil and frame >= readyFrame + 40 then
        local oam = symbols.OAM_BUF
        local y0 = rd8(oam + HAIR_OAM)
        local t0 = rd8(oam + HAIR_OAM + 1)
        local x0 = rd8(oam + HAIR_OAM + 3)
        local y1 = rd8(oam + HAIR_OAM + 4)
        local t1 = rd8(oam + HAIR_OAM + 5)
        local x1 = rd8(oam + HAIR_OAM + 7)
        local y2 = rd8(oam + HAIR_OAM + 8)
        local t2 = rd8(oam + HAIR_OAM + 9)
        local y3 = rd8(oam + HAIR_OAM + 12)
        local t3 = rd8(oam + HAIR_OAM + 13)
        local x3 = rd8(oam + HAIR_OAM + 15)
        if y0 == 240 or y1 == 240 or y2 == 240 or y3 == 240 then
            finish(false, "hair-hidden")
        elseif t0 ~= 180 or t1 ~= 181 or t2 ~= 182 or t3 ~= 183 then
            finish(false, "wrong-hair-tiles")
        elseif x0 == x3 and y0 == y3 then
            finish(false, "hair-not-trailed")
        else
            finish(true, "hair-visible")
        end
        return
    end

    if frame >= 1200 then finish(false, "timeout") end
end, emu.eventType.endFrame)
