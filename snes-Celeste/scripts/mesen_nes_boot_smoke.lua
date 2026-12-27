local projectRoot = os.getenv("SNES_CELESTE_ROOT") or "."
local buildDir = projectRoot .. "/build-nes"
local outPath = buildDir .. "/mesen_nes_boot_result.txt"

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
        local addr, name = line:match("^%s*([0-9a-fA-F]+)%s+[0-9a-fA-F]+%s+[0-9a-fA-F]+%s+%d+%s+([_%w%.]+)%s*$")
        if addr and name then
            symbols[name] = tonumber(addr, 16)
        end
    end
    f:close()
    return symbols
end

local symbols = load_map_symbols(buildDir .. "/celeste-nes.map")
local ram = emu.memType.nesInternalRam or emu.memType.nesWorkRam or emu.memType.nesMemory
local cpu = emu.memType.nesMemory or emu.memType.nesDebug or ram

local roomWrites = 0
local deathWrites = 0
local resetEvents = 0
local frameSamples = 0
local emuFrames = 0
local audioWrites = 0
local audioWatchInstalled = false
local lastReason = "start"
local done = false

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

local function cpu_text()
    if not emu.getCpuState then return "pc=nil" end
    local ok, state = pcall(function()
        if emu.cpuType and emu.cpuType.nes then
            return emu.getCpuState(emu.cpuType.nes)
        end
        return emu.getCpuState()
    end)
    if not ok or type(state) ~= "table" then return "pc=nil" end
    return "pc=" .. hx(state.pc or state.PC, 4)
end

local function status(prefix)
    local player = symbols.GLOBAL_PlayerData
    local level = symbols.GLOBAL_ActiveLevel
    local spawnState = player and rd8(player + 0x41) or nil
    local spawnDelay = player and rd8(player + 0x42) or nil
    local playerX = player and rd16(player) or nil
    local playerY = player and rd16(player + 2) or nil
    return string.format(
        "%s reason=%s frames=%s emuFrames=%d nesfc=%s room=%s roomWrites=%d deaths=%s deathWrites=%d audioWrites=%d audioWatch=%s player=%s,%s spawn=%s/%s ppuctrl=%s ppumask=%s resetEvents=%d %s",
        prefix,
        lastReason,
        tostring(rd16(symbols.GLOBAL_FrameCount)),
        emuFrames,
        tostring(rd8(symbols.FRAME_CNT1)),
        tostring(level and rd16(level)),
        roomWrites,
        tostring(rd16(symbols.GLOBAL_DeathCount)),
        deathWrites,
        audioWrites,
        tostring(audioWatchInstalled),
        tostring(playerX),
        tostring(playerY),
        hx(spawnState, 2),
        hx(spawnDelay, 2),
        hx(rd8(symbols.PPUCTRL_VAR), 2),
        hx(rd8(symbols.PPUMASK_VAR), 2),
        resetEvents,
        cpu_text()
    )
end

local function finish(prefix)
    if done then return end
    done = true
    write_result(status(prefix))
    if emu.stop then emu.stop(prefix == "PASS" and 0 or 1) end
end

write_result("RUNNING watch-based NES boot smoke")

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
        local ok = pcall(function()
            emu.addMemoryCallback(function()
                audioWrites = audioWrites + 1
                lastReason = "audio-write"
            end, writeType, 0x4000, 0x4017, emu.cpuType.nes, cpu)
        end)
        audioWatchInstalled = ok
    end

    if symbols.GLOBAL_ActiveLevel then
        pcall(function()
            emu.addMemoryCallback(function()
                roomWrites = roomWrites + 1
                lastReason = "room-write"
                if (rd16(symbols.GLOBAL_FrameCount) or 0) > 30 and roomWrites > 6 then
                    finish("FAIL room-reload-loop")
                end
            end, writeType, symbols.GLOBAL_ActiveLevel, symbols.GLOBAL_ActiveLevel + 1, emu.cpuType.nes, ram)
        end)
    end

    if symbols.GLOBAL_DeathCount then
        pcall(function()
            emu.addMemoryCallback(function()
                deathWrites = deathWrites + 1
                lastReason = "death-write"
                if (rd16(symbols.GLOBAL_FrameCount) or 0) > 30 and (rd16(symbols.GLOBAL_DeathCount) or 0) > 0 then
                    finish("FAIL death-loop")
                end
            end, writeType, symbols.GLOBAL_DeathCount, symbols.GLOBAL_DeathCount + 1, emu.cpuType.nes, ram)
        end)
    end

    if symbols.GLOBAL_FrameCount then
        pcall(function()
            emu.addMemoryCallback(function()
                frameSamples = frameSamples + 1
                lastReason = "frame-write"
                if frameSamples >= 180 then
                    if audioWatchInstalled and audioWrites == 0 then
                        finish("FAIL no-audio-writes")
                        return
                    end
                    finish("PASS")
                end
            end, writeType, symbols.GLOBAL_FrameCount, symbols.GLOBAL_FrameCount + 1, emu.cpuType.nes, ram)
        end)
    end
end

if emu.eventType and emu.eventType.endFrame then
    pcall(function()
        emu.addEventCallback(function()
            if done then return end
            emuFrames = emuFrames + 1
            if resetEvents > 0 then
                finish("FAIL reset-event")
                return
            end
            if emuFrames >= 240 then
                if audioWatchInstalled and audioWrites == 0 then
                    finish("FAIL no-audio-writes")
                    return
                end
                finish("PASS")
            end
        end, emu.eventType.endFrame)
    end)
end
