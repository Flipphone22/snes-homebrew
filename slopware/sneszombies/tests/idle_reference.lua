local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/idle-symbols.lua');local cpu=emu.memType.cpu
local frame,reads,waits=0,0,0
emu.addMemoryCallback(function()if frame>=200 then reads=reads+1 end end,emu.callbackType.read,s.frame_count,s.frame_count+1,cpu)
if s.native_idle_wait then
 for _,bank in ipairs({0x800000,0x7e0000})do emu.addMemoryCallback(function()
  if frame>=200 then
   local line=emu.read(s.idle_scanline,cpu)+256*emu.read(s.idle_scanline+1,cpu)
   assert(line~=224 and line~=225,'WAI entered too close to NMI');waits=waits+1
  end
 end,emu.callbackType.exec,s.native_idle_wait+bank,s.native_idle_wait+bank,cpu)end
end
emu.addEventCallback(function()frame=frame+1;if frame==4399 then local f=assert(io.open(root..'/build/idle-proof.json','w'));f:write('{"counter_reads":'..reads..',"interrupt_waits":'..waits..'}');f:close()end end,emu.eventType.endFrame)
local f=assert(io.open(root..'/tests/perf.lua'));local script=f:read('*a');f:close();script=script:gsub('/build/symbols.lua','/build/idle-symbols.lua'):gsub('/build/perf%-result.txt','/build/idle-perf-result.txt');assert(load(script))()
