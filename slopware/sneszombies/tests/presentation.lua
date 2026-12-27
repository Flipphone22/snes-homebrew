local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/presentation-symbols.lua');local cpu=emu.memType.cpu
local frame,forced=0,true
local maxPhase=0
local reusedFrame,reusedV,reusedNeed=-1,0,0
local function r(a)return emu.read(a,cpu)end
local function fail(message)local f=assert(io.open(root..'/build/presentation-proof.json','w'));f:write(message..'; last reused frame='..reusedFrame..' V='..reusedV..' budget='..reusedNeed);f:close();emu.stop(1)end
emu.addMemoryCallback(function(a,v)
 if frame>=200 and v<128 and r(0x4212)<128 then fail('Display enable overran VBlank at frame '..frame)end
 forced=v>=128
end,emu.callbackType.write,0x2100,0x2100,cpu)
emu.addMemoryCallback(function(a,v)
 local port=r(v>=128 and 0x4371 or 0x4301)
 if frame>=200 and not forced and (port==0x18 or port==4 or port==0x22) and r(0x4212)<128 then fail('Video DMA outside VBlank at frame '..frame)end
end,emu.callbackType.write,0x420b,0x420b,cpu)
emu.addMemoryCallback(function()if frame>=200 and not forced and r(0x4212)<128 then fail('Scroll write outside VBlank at frame '..frame)end end,emu.callbackType.write,0x210d,0x210e,cpu)
emu.addEventCallback(function()
 frame=frame+1
 if frame==4399 then
  local reused=r(s.vblank_reuse)+256*r(s.vblank_reuse+1)
  if reused==0 and not s.async_pending then fail('Late VBlank path was not exercised');return end
  local f=assert(io.open(root..'/build/presentation-proof.json','w'));f:write(string.format('{"status":"passed","reused_vblanks":%d,"max_same_phase_groups":%d,"asynchronous":%s}',reused,maxPhase,tostring(s.async_pending~=nil)));f:close()
 end
end,emu.eventType.endFrame)
local f=assert(io.open(root..'/tests/perf.lua','r'));local script=f:read('*a');f:close()
script=script:gsub('/build/symbols.lua','/build/presentation-symbols.lua'):gsub('/build/perf%-result.txt','/build/presentation-perf-result.txt')
assert(load(script,'@'..root..'/tests/perf.lua'))()

emu.addMemoryCallback(function()
 if frame>=200 then reusedFrame=frame;reusedV=r(s.hud_table_at)+256*r(s.hud_table_at+1);reusedNeed=r(s.hud_index)+256*r(s.hud_index+1)end
end,emu.callbackType.write,s.vblank_reuse,s.vblank_reuse,cpu)

emu.addMemoryCallback(function(a,v)
 if v==7 and frame>=3800 then
  local phases={0,0,0,0}
  for slot=0,7 do local at=s.clusters+slot*14;local count=r(at+12);if count>=2 then local phase=r(at+4)%4;local same=true;for i=1,count-1 do if r(at+4+i)%4~=phase then same=false end end;if same then phases[phase+1]=phases[phase+1]+1 end end end
  for i=1,4 do if phases[i]>maxPhase then maxPhase=phases[i]end end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
