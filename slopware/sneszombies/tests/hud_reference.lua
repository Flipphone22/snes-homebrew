local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/hud-reference-symbols.lua');local cpu=emu.memType.cpu
local h=assert(io.open(root..'/build/hud-reference.bin','rb'));local data=h:read('*a');h:close();local frame,case,armed=0,0,false;local snapshots={};local statsSeen=false
local function finish(msg)local f=assert(io.open(root..'/build/hud-reference-result.txt','w'));f:write(msg);f:close();emu.stop(msg:sub(1,4)=='PASS' and 0 or 1)end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>1500 then finish('FAIL HUD timeout '..case)end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 if frame<180 then return end
 if v==1 and not armed then
  case=case+1;for i=0,3785 do emu.write(s.g+i,data:byte((case-1)*3786+i+1),cpu)end;armed=true
 elseif v==4 and armed then
  local bytes={};for i=0,255 do bytes[#bytes+1]=string.char(emu.read(0x7f1000+i,cpu))end;for i=0,127 do bytes[#bytes+1]=string.char(emu.read(0x7f1680+i,cpu))end
  snapshots[#snapshots+1]=table.concat(bytes);armed=false
  if case==96 then if s.native_hud_stats then assert(statsSeen,'native counters were not exercised')end;local f=assert(io.open(root..'/build/hud-reference-output.bin','wb'));f:write(table.concat(snapshots));f:close();finish('PASS 96 HUD states captured')end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)

if s.native_hud_stats then for _,bank in ipairs({0x800000,0x7e0000})do emu.addMemoryCallback(function()statsSeen=true end,emu.callbackType.exec,s.native_hud_stats+bank,s.native_hud_stats+bank,cpu)end end
