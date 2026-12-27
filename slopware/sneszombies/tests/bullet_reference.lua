local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local f=assert(io.open(root..'/build/bullet-reference.bin','rb'));local data=f:read('*a');f:close()
local case,armed,frame,fastSeen=0,false,0,false
local gridWrites=0
local function done(message)
 local out=assert(io.open(root..'/build/bullet-reference-result.txt','w'));out:write(message..'\n');out:close();emu.stop(0)
end
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()
 frame=frame+1
 if frame>1800 then done('FAIL projectile fixture timeout at case '..case)end
end,emu.eventType.endFrame)
emu.addMemoryCallback(function(address,value)
 if frame<180 then return end
 if value==11 and not armed then
  case=case+1;local base=(case-1)*o.size*2
  if s.effect_cursor then emu.write(s.effect_cursor,0,cpu);emu.write(s.effect_cursor+1,0,cpu)end
  if s.shot_cursor then emu.write(s.shot_cursor,0,cpu);emu.write(s.shot_cursor+1,0,cpu)end
  for i=0,o.size-1 do emu.write(s.g+i,data:byte(base+i+1),cpu)end
  if s.grid_stale and (case<=24 or case>=39 or case%2==1 or case==30 or case==32) then emu.write(s.grid_stale,1,cpu)end
  local alive=0;for i=0,95 do if emu.read(s.g+o.e+i*o.enemy_size+o.e_hp,cpu)>0 then alive=alive+1 end end;emu.write(s.render_alive,alive,cpu)
  gridWrites=0;armed=true
 elseif value==9 and armed then
  local base=(case-1)*o.size*2+o.size
  for i=0,o.size-1 do
   local expected=data:byte(base+i+1);local actual=emu.read(s.g+i,cpu)
   if actual~=expected then done('FAIL projectile case '..case..' Game offset '..i..' expected '..expected..' actual '..actual);return end
  end
  if s.grid_stale and (case==26 or case==28 or case==38) and gridWrites~=0 then done('FAIL stable grid was rebuilt at case '..case);return end
  if s.grid_stale and (case==30 or case==32 or case==34 or case==36) and gridWrites==0 then done('FAIL grid invalidation missed at case '..case);return end
  armed=false
  if case==46 then
   if not fastSeen then done('FAIL projectile loop did not execute from FastROM')
   else done('PASS 46 projectile fixtures including spatial-grid reuse, movement, spawn and clock invalidation match every Game byte against portable rules; FastROM execution verified')end
  end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.addMemoryCallback(function()
 if frame<180 then return end
 local st=emu.getState()
 if st['cpu.k']~=139 or st['cpu.dbr']~=0 or st['cpu.d']~=0 then done('FAIL native projectile execution bank or data bank')else fastSeen=true end
end,emu.callbackType.write,s.bp_ptr,s.bp_ptr,cpu)

emu.addMemoryCallback(function()if armed then gridWrites=gridWrites+1 end end,emu.callbackType.write,s.enemy_head,s.enemy_head+191,cpu)
