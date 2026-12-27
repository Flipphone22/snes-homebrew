local projectRoot = os.getenv("SNES_CELESTE_ROOT") or "."
local buildDir = projectRoot .. "/build-nes"
local outPath = buildDir .. "/mesen_nes_start_result.txt"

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

local function load_expected_start_room(path)
    local f = io.open(path, "r")
    local in_nes_block = false
    if not f then
        return 1
    end
    for line in f:lines() do
        if line:match("^%s*#ifdef%s+__NES__") then
            in_nes_block = true
        elseif in_nes_block and (line:match("^%s*#else") or line:match("^%s*#endif")) then
            in_nes_block = false
        elseif in_nes_block then
            local room = line:match("^%s*#define%s+PORT_START_ROOM_ID%s+(%d+)")
            if room then
                f:close()
                return tonumber(room) or 1
            end
        end
    end
    f:close()
    return 1
end

local symbols = load_map_symbols(buildDir .. "/celeste-nes.map")
local expectedStartRoom = load_expected_start_room(projectRoot .. "/src/port/port.h")
local ram = emu.memType.nesInternalRam or emu.memType.nesWorkRam or emu.memType.nesMemory
local cpu = emu.memType.nesMemory or emu.memType.nesDebug or ram
local ppu = emu.memType.nesPpuMemory or emu.memType.nesVideoRam or emu.memType.ppuMemory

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

local function hx(value, width)
    if value == nil then return "nil" end
    return string.format("%0" .. tostring(width) .. "X", value)
end

local function sum_sprite_chr(tile)
    if ppu == nil then return nil end
    local sum = 0
    local base = 0x1000 + tile * 16
    for i = 0, 15 do
        local b = emu.read(base + i, ppu, false)
        if b == nil then return nil end
        sum = sum + b
    end
    return sum
end

local frame = 0
local resetEvents = 0
local roomWrites = 0
local audioWrites = 0
local seenStartRoomAt = nil
local startRoomFrameCount = nil
local lastReason = "start"
local done = false

local function status(prefix)
    local player = symbols.GLOBAL_PlayerData
    local level = symbols.GLOBAL_ActiveLevel
    local playerX = player and rd16(player) or nil
    local playerY = player and rd16(player + 2) or nil
    local spawnState = player and rd8(player + 0x41) or nil
    local spawnDelay = player and rd8(player + 0x42) or nil
    return string.format(
        "%s reason=%s emuFrames=%d gameFrames=%s room=%s roomWrites=%d audioWrites=%d player=%s,%s spawn=%s/%s ppuctrl=%s ppumask=%s resetEvents=%d",
        prefix,
        lastReason,
        frame,
        tostring(rd16(symbols.GLOBAL_FrameCount)),
        tostring(level and rd16(level)),
        roomWrites,
        audioWrites,
        tostring(playerX),
        tostring(playerY),
        hx(spawnState, 2),
        hx(spawnDelay, 2),
        hx(rd8(symbols.PPUCTRL_VAR), 2),
        hx(rd8(symbols.PPUMASK_VAR), 2),
        resetEvents
    )
end

local function finish(prefix)
    if done then return end
    done = true
    write_result(status(prefix))
    if emu.stop then emu.stop(prefix == "PASS" and 0 or 1) end
end

write_result("RUNNING")

if emu.eventType and emu.eventType.reset then
    pcall(function()
        emu.addEventCallback(function()
            resetEvents = resetEvents + 1
            lastReason = "reset"
        end, emu.eventType.reset)
    end)
end

local writeType = emu.callbackType and emu.callbackType.write
if writeType and ram then
    if cpu then
        pcall(function()
            emu.addMemoryCallback(function()
                audioWrites = audioWrites + 1
                lastReason = "audio-write"
            end, writeType, 0x4000, 0x4017, emu.cpuType.nes, cpu)
        end)
    end
    if symbols.GLOBAL_ActiveLevel then
        pcall(function()
            emu.addMemoryCallback(function()
                roomWrites = roomWrites + 1
                lastReason = "room-write"
            end, writeType, symbols.GLOBAL_ActiveLevel, symbols.GLOBAL_ActiveLevel + 1, emu.cpuType.nes, ram)
        end)
    end
end

emu.addEventCallback(function()
    if done then return end
    frame = frame + 1

    if frame >= 90 and frame < 210 then
        set_pad({ Start = true })
    else
        set_pad({})
    end

    if resetEvents > 0 then
        finish("FAIL reset-event")
        return
    end

    local room = rd16(symbols.GLOBAL_ActiveLevel)
    local gameFrames = rd16(symbols.GLOBAL_FrameCount) or 0
    if room == expectedStartRoom and seenStartRoomAt == nil then
        seenStartRoomAt = frame
        startRoomFrameCount = gameFrames
    end

    if seenStartRoomAt ~= nil and frame >= seenStartRoomAt + 180 then
        local advanced = ((gameFrames - (startRoomFrameCount or 0)) % 65536) > 60
        local playerY = symbols.GLOBAL_PlayerData and rd16(symbols.GLOBAL_PlayerData + 2) or 0
        local oam = symbols.OAM_BUF
        local tile0 = oam and rd8(oam + 1) or 0
        local tile1 = oam and rd8(oam + 5) or 0
        local tile2 = oam and rd8(oam + 9) or 0
        local tile3 = oam and rd8(oam + 13) or 0
        local chr0 = sum_sprite_chr(tile0) or 0
        local chr1 = sum_sprite_chr(tile1) or 0
        local chr2 = sum_sprite_chr(tile2) or 0
        local chr3 = sum_sprite_chr(tile3) or 0
        if not advanced then
            lastReason = "framecount-stalled"
            finish("FAIL framecount-stalled")
        elseif playerY > 256 and playerY < 0xFF00 then
            lastReason = "player-y-invalid"
            finish("FAIL player-y-invalid")
        elseif audioWrites == 0 then
            lastReason = "no-audio-writes"
            finish("FAIL no-audio-writes")
        elseif tile0 == 0 and tile1 == 0 and tile2 == 0 and tile3 == 0 then
            lastReason = "player-oam-tiles-zero"
            finish("FAIL player-oam-tiles-zero")
        elseif chr0 == 0 and chr1 == 0 and chr2 == 0 and chr3 == 0 then
            lastReason = "player-chr-empty"
            finish("FAIL player-chr-empty")
        else
            lastReason = "ok"
            finish("PASS")
        end
        return
    end

    if frame >= 900 then
        lastReason = "timeout"
        finish("FAIL timeout")
    end
end, emu.eventType.endFrame)
