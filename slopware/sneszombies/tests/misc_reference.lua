local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/misc-symbols.lua')
local layout=dofile(root..'/build/misc-cluster-layout.lua')
local cpu=emu.memType.cpu
local f=assert(io.open(root..'/build/misc-reference.bin','rb'));local data=f:read('*a');f:close()
local h=assert(io.open(root..'/build/enemy-render-fixtures.bin','rb'));local enemyData=h:read('*a');h:close()
local frame,case,armed=0,0,false;local effects,enemies=false,false;local output={};local fixedSeen=false
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>2200 then emu.stop(1)end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 if frame<180 then return end
 if enemies and armed and v==4 and case<=84 then
  for i=0,27 do emu.write(s.scanline_tiles+i,case%3==0 and 30 or 0,cpu)end
  emu.write(s.scanline_tiles+case%28,case%2==0 and 31 or 32,cpu)
 end
 if v==(enemies and 1 or effects and 10 or 3) and not armed then
  case=case+1;if s.grid_stale then emu.write(s.grid_stale,1,cpu)end;local input=enemies and enemyData or data;for i=0,3785 do emu.write(s.g+i,input:byte((case-1)*3786+i+1),cpu)end
  for i=0,543 do emu.write(s.oam+i,0,cpu)end
  for i=0,127 do emu.write(s.oam+i*4+1,240,cpu)end
  for i=0,27 do emu.write(s.scanline_tiles+i,0,cpu)end
  if enemies then for i=0,layout.size*8-1 do emu.write(s.clusters+i,0,cpu)end end
  emu.write(s.sprites,0,cpu);armed=true
 elseif v==(enemies and 7 or effects and 11 or 4) and armed then
  if enemies and case>=85 then assert(emu.read(s.sprites,cpu)==128,"complete 128-sprite fixture")end
  if effects then
   for i=0,3785 do output[#output+1]=string.char(emu.read(s.g+i,cpu))end
  else
  for i=0,543 do output[#output+1]=string.char(emu.read(s.oam+i,cpu))end
  for i=0,27 do output[#output+1]=string.char(emu.read(s.scanline_tiles+i,cpu))end
  output[#output+1]=string.char(emu.read(s.sprites,cpu));output[#output+1]=string.char(emu.read(s.hud_status,cpu))
  end
  armed=false
  if case==96 and not effects and not enemies then case=0;effects=true
  elseif case==96 and effects then case=0;effects=false;enemies=true
  elseif case==96 then if s.native_enemy_fixed then assert(fixedSeen,'compiled renderer was not exercised')end;local out=assert(io.open(root..'/build/misc-result.bin','wb'));out:write(table.concat(output));out:close();emu.stop(0)end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)

if s.native_enemy_fixed then emu.addMemoryCallback(function()
 if frame>=180 then local state=emu.getState();assert(state['cpu.k']==140 and state['cpu.dbr']==0 and state['cpu.d']==0,'compiled renderer bank');fixedSeen=true end
end,emu.callbackType.exec,s.native_enemy_fixed+0x800000,s.native_enemy_fixed+0x800000,cpu)end
