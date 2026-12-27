local projectRoot = os.getenv("SNES_CELESTE_ROOT") or "."
local buildDir = projectRoot .. "/build-nes"
local outPath = buildDir .. "/mesen_nes_transition_result.txt"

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
    if not f then
        return symbols
    end
    for line in f:lines() do
        local addr, name = line:match("^%s*([0-9a-fA-F]+)%s+[0-9a-fA-F]+%s+[%w%.]+%s+%d+%s+([_%w%.]+)%s*$")
        if addr and name then
            symbols[name] = tonumber(addr, 16)
        else
            addr, name = line:match("^%s*([0-9a-fA-F]+)%s+[0-9a-fA-F]+%s+[%w%.]+%s+%d+%s+([_%w%.]+)%s*=")
            if addr and name then
                symbols[name] = tonumber(addr, 16)
            end
        end
    end
    f:close()
    return symbols
end

local symbols = load_map_symbols(buildDir .. "/celeste-nes.map")
local ram = emu.memType.nesInternalRam or emu.memType.nesWorkRam or emu.memType.nesMemory
local cpu = emu.memType.nesMemory or emu.memType.nesDebug or ram

local inputState = {
    up = false, down = false, left = false, right = false,
    select = false, start = false, a = false, b = false,
    x = false, y = false, l = false, r = false
}

local function set_pad(tbl)
    for k, _ in pairs(inputState) do
        inputState[k] = false
    end
    for k, v in pairs(tbl) do
        inputState[string.lower(k)] = v and true or false
    end
end

if emu.setInput then
    emu.addEventCallback(function()
        local ok = pcall(function() emu.setInput(inputState, 0) end)
        if not ok then
            pcall(function() emu.setInput(inputState, 1) end)
        end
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

local function wr8(addr, value)
    emu.write(addr, value & 0xFF, cpu)
end

local frame = 0
local forcedExit = false
local seenRoom2At = nil
local done = false

local function status(prefix, reason)
    local level = symbols.GLOBAL_ActiveLevel
    local player = symbols.GLOBAL_PlayerData
    local room = level and rd16(level) or nil
    local spawn_x = level and rd8(level + 333) or nil
    local spawn_y = level and rd8(level + 334) or nil
    local object_count = level and rd8(level + 335) or nil
    local player_x = player and rd16(player) or nil
    local player_y = player and rd16(player + 2) or nil
    local spawn_state = player and rd8(player + 0x41) or nil
    return string.format(
        "%s reason=%s emuFrames=%d gameFrames=%s room=%s spawnMeta=%s,%s objects=%s player=%s,%s spawnState=%s",
        prefix,
        reason,
        frame,
        tostring(rd16(symbols.GLOBAL_FrameCount)),
        tostring(room),
        tostring(spawn_x),
        tostring(spawn_y),
        tostring(object_count),
        tostring(player_x),
        tostring(player_y),
        tostring(spawn_state)
    )
end

write_result("RUNNING")

local function finish(ok, reason)
    if done then return end
    done = true
    write_result(status(ok and "PASS" or "FAIL", reason))
    if emu.stop then emu.stop(ok and 0 or 1) end
end

emu.addEventCallback(function()
    if done then return end
    frame = frame + 1

    if frame >= 90 and frame < 210 then
        set_pad({ Start = true })
    else
        set_pad({})
    end

    local level = symbols.GLOBAL_ActiveLevel
    local player = symbols.GLOBAL_PlayerData
    if not level or not player then
        finish(false, "missing-symbol")
        return
    end

    local room = rd16(level)
    local spawn_state = rd8(player + 0x41)
    if room == 1 and spawn_state == 0xFF and not forcedExit then
        wr8(player + 2, 0xFB)
        wr8(player + 3, 0xFF)
        forcedExit = true
        return
    end

    if forcedExit and room == 2 then
        if seenRoom2At == nil then
            seenRoom2At = frame
            return
        end
        local spawn_x = rd8(level + 333)
        local spawn_y = rd8(level + 334)
        local object_count = rd8(level + 335)
        local player_y = rd16(player + 2)
        local spawn_state_now = rd8(player + 0x41)
        if spawn_x == 1 and spawn_y == 14 and object_count == 0 and player_y ~= 0xFFFB and spawn_state_now ~= 0xFF then
            finish(true, "room2-loaded")
        elseif frame >= seenRoom2At + 120 then
            finish(false, "room2-metadata-wrong")
        end
        return
    end

    if frame >= 1200 then
        finish(false, forcedExit and "transition-timeout" or "room1-not-ready")
    end
end, emu.eventType.endFrame)
