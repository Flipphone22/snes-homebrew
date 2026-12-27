local projectRoot = os.getenv("SNES_CELESTE_ROOT") or "."
local buildDir = projectRoot .. "/build-nes"
local outPath = buildDir .. "/mesen_nes_breakable_room1_result.txt"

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

local function wr8(addr, value)
    emu.write(addr, value & 0xFF, ram)
end

local function wr16(addr, value)
    wr8(addr, value)
    wr8(addr + 1, math.floor(value / 256))
end

local function wr32(addr, value)
    wr8(addr, value)
    wr8(addr + 1, math.floor(value / 256))
    wr8(addr + 2, math.floor(value / 65536))
    wr8(addr + 3, math.floor(value / 16777216))
end

local OBJ_SIZE = 25
local OBJ_TYPE_OFFSET = 9
local OBJ_LIST_SIZE = 29
local OBJ_STRAWBERRY = 26
local OBJ_BREAKABLE_WALL = 64
local PLAYER_POSF_OFFSET = 25
local PLAYER_SPD_OFFSET = 34
local PLAYER_DASHES_LEFT = 61
local PLAYER_DASH_COUNTER = 62
local PLAYER_SPAWN_STATE = 65

local frame = 0
local done = false
local resetEvents = 0
local readyFrame = nil
local breakFrame = nil
local wallIndex = nil
local wallX = nil
local wallY = nil
local sawStrawberry = false
local room1Observed = false
local sawFruitCollected = false
local berryX = nil
local berryY = nil

local function obj_base(index)
    return symbols.GLOBAL_OBJList + index * OBJ_SIZE
end

local function find_object(objectType)
    for i = 1, OBJ_LIST_SIZE - 1 do
        local base = obj_base(i)
        if rd8(base + OBJ_TYPE_OFFSET) == objectType then
            return i, rd16(base), rd16(base + 2)
        end
    end
    return nil, nil, nil
end

local function force_player(x, y, dashCounter)
    local player = symbols.GLOBAL_PlayerData
    wr16(player + 0, x)
    wr16(player + 2, y)
    wr32(player + PLAYER_POSF_OFFSET + 0, x * 65536)
    wr32(player + PLAYER_POSF_OFFSET + 4, y * 65536)
    wr32(player + PLAYER_SPD_OFFSET + 0, 0)
    wr32(player + PLAYER_SPD_OFFSET + 4, 0)
    wr8(player + PLAYER_DASHES_LEFT, 1)
    wr8(player + PLAYER_DASH_COUNTER, dashCounter)
end

local function finish(ok, reason)
    if done then return end
    done = true
    local room = symbols.GLOBAL_ActiveLevel and rd16(symbols.GLOBAL_ActiveLevel) or nil
    local fc = symbols.GLOBAL_FrameCount and rd16(symbols.GLOBAL_FrameCount) or nil
    local wallType = wallIndex and rd8(obj_base(wallIndex) + OBJ_TYPE_OFFSET) or nil
    local fruitCount = symbols.GLOBAL_FruitCount and rd8(symbols.GLOBAL_FruitCount) or nil
    local bankDepth = symbols.s_prgBankStackDepth and rd8(symbols.s_prgBankStackDepth) or nil
    local bankHigh = symbols.s_prgBankStackHighWater and rd8(symbols.s_prgBankStackHighWater) or nil
    local bankOverflow = symbols.s_prgBankStackOverflowCount and rd8(symbols.s_prgBankStackOverflowCount) or nil
    write_result(string.format(
        "%s reason=%s emuFrames=%d gameFrames=%s room=%s wallIndex=%s wall=%s,%s wallType=%s berry=%s,%s strawberry=%s fruit=%s bankDepth=%s bankHigh=%s bankOverflow=%s resetEvents=%d",
        ok and "PASS" or "FAIL",
        reason,
        frame,
        tostring(fc),
        tostring(room),
        tostring(wallIndex),
        tostring(wallX),
        tostring(wallY),
        tostring(wallType),
        tostring(berryX),
        tostring(berryY),
        tostring(sawStrawberry),
        tostring(fruitCount),
        tostring(bankDepth),
        tostring(bankHigh),
        tostring(bankOverflow),
        resetEvents
    ))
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
    else
        set_pad({})
    end

    if resetEvents > 0 then finish(false, "reset") return end
    if not symbols.GLOBAL_ActiveLevel or not symbols.GLOBAL_PlayerData or not symbols.GLOBAL_OBJList then
        finish(false, "missing-symbol")
        return
    end

    local room = rd16(symbols.GLOBAL_ActiveLevel)
    local spawnState = rd8(symbols.GLOBAL_PlayerData + PLAYER_SPAWN_STATE)
    if room == 1 then room1Observed = true end

    if room == 1 and spawnState == 0xFF and readyFrame == nil then
        readyFrame = frame
        wallIndex, wallX, wallY = find_object(OBJ_BREAKABLE_WALL)
        if wallIndex == nil then
            finish(false, "no-breakable-wall")
            return
        end
    end

    if readyFrame ~= nil and breakFrame == nil then
        force_player(wallX + 8, wallY + 4, 4)
        if rd8(obj_base(wallIndex) + OBJ_TYPE_OFFSET) ~= OBJ_BREAKABLE_WALL then
            breakFrame = frame
        end
    elseif breakFrame ~= nil and frame < breakFrame + 80 then
        local berryIndex
        berryIndex, berryX, berryY = find_object(OBJ_STRAWBERRY)
        if berryIndex ~= nil then sawStrawberry = true end
        if berryX ~= nil and berryY ~= nil then
            force_player(berryX, berryY, 0)
        else
            force_player(wallX + 8, wallY + 4, 0)
        end
        if symbols.GLOBAL_FruitCount and rd8(symbols.GLOBAL_FruitCount) and rd8(symbols.GLOBAL_FruitCount) > 0 then
            sawFruitCollected = true
        end
    end

    if breakFrame ~= nil and frame >= breakFrame + 180 then
        local bankOverflow = symbols.s_prgBankStackOverflowCount and rd8(symbols.s_prgBankStackOverflowCount) or 0
        if not sawStrawberry then
            finish(false, "strawberry-not-spawned")
        elseif bankOverflow ~= 0 then
            finish(false, "bank-stack-overflow")
        else
            finish(true, "breakable-spawn-survived")
        end
        return
    end

    if frame >= 1500 then
        finish(false, room1Observed and "timeout" or "never-entered-room1")
    end
end, emu.eventType.endFrame)
