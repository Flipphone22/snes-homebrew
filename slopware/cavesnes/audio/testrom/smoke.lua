-- Harness protocol/cache test on the complete SNES emulator.
dofile(assert(os.getenv('CS_AUDIO_CLOCK_HELPER')))
local out=assert(os.getenv('CS_AUDIO_HARNESS_OUT'))
local frames=0
local completedAt=nil
local f=assert(io.open(out..'/emulator.csv','w'))
f:write('frame,status,stage,error,loaded_song,loaded_fx,uploads,evictions\n')
local function read(a) return emu.read(a,emu.memType.snesMemory) end
local function word(a) return read(a)+256*read(a+1) end
local timing=assert(io.open(out..'/timing.csv','w'))
timing:write('frame,address,value,master_clock\n')
emu.addMemoryCallback(function(address,value)
  timing:write(string.format('%d,%d,%d,%d\n',frames,address,value,emu.getState().masterClock));timing:flush()
end,emu.callbackType.write,0x1f10,0x1f11)
emu.addMemoryCallback(function(address,value)
  timing:write(string.format('%d,%d,%d,%d\n',frames,address,value,emu.getState().masterClock));timing:flush()
  if value==3 then
    local start=assert(tonumber(os.getenv('CS_AUDIO_CACHE_START')))
    local size=assert(tonumber(os.getenv('CS_AUDIO_JUMP_SIZE')))
    local data=assert(io.open(out..'/jump-cache.bin','wb'))
    for a=start,start+size-1 do data:write(string.char(emu.read(a,emu.memType.spcRam))) end
    data:close()
  end
end,emu.callbackType.write,0x1f01,0x1f01)
emu.addEventCallback(function()
  emu.setInput({start=frames>=240 and frames<244},0)
end,emu.eventType.inputPolled)
emu.addEventCallback(function()
  frames=frames+1
  if frames==180 then
    local d=assert(io.open(out..'/boot-debug.txt','w'))
    for a=0,63 do d:write(string.format('%02x ',read(a))) end
    d:write('\nROM E30400: ')
    for a=0xe30400,0xe3040f do d:write(string.format('%02x ',read(a))) end
    d:close()
  end
  local status=read(0x7e1f00)
  local stage=read(0x7e1f01)
  if status~=0 and completedAt==nil then completedAt=frames end
  if frames%60==0 or status~=0 then
    f:write(string.format('%d,%d,%d,%d,%d,%d,%d,%d\n',frames,status,stage,read(0x7e1f02),read(0x7e1f08),read(0x7e1f09),word(0x7e1f04),word(0x7e1f06)))
    f:flush()
  end
  if (completedAt~=nil and frames>=completedAt+3) or frames==3600 then
    local screenshot=assert(io.open(out..'/screen.png','wb'));screenshot:write(emu.takeScreenshot());screenshot:close()
    local state=assert(io.open(out..'/state.txt','w'))
    for k,v in pairs(emu.getState()) do state:write(tostring(k)..'='..tostring(v)..'\n') end
    state:close()
    local ram=assert(io.open(out..'/spc.ram','wb'))
    for a=0,65535 do ram:write(string.char(emu.read(a,emu.memType.spcRam))) end
    ram:close();f:close();timing:close()
    local cpu=assert(io.open(out..'/cpu.ram','wb'))
    for a=0,8191 do cpu:write(string.char(read(a))) end
    cpu:close()
    local result=assert(io.open(out..'/result.txt','w'))
    result:write(string.format('%s frame=%d stage=%d error=%d\n',status==0x55 and 'PASS' or 'FAIL',frames,stage,read(0x7e1f02)));result:close()
    emu.stop(status==0x55 and 0 or 1)
  end
end,emu.eventType.endFrame)
