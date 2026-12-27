local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/collision-symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local f=assert(io.open(root..'/build/collision-queries.bin','rb'));local queries=f:read('*a');f:close()
f=assert(io.open(root..'/build/collision-maps.bin','rb'));local maps=f:read('*a');f:close()
local frame,ready,case,active,version=0,false,0,false,-1
local results={}
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function done(message)
 local h=assert(io.open(root..'/build/collision-reference-result.txt','w'));h:write(message..'\n');h:close();emu.stop(0)
end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>1800 then done('FAIL collision fixture timeout at '..case)end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(address,value)
 if value~=1 or frame<180 then return end
 if not ready then
  w(s.g+o.scene,1);w(s.g+o.mode,0);w(s.g+o.intermission,250);word(s.g+o.remaining,1)
  word(s.g+o.p,232);word(s.g+o.p+2,200);w(s.g+o.p+5,100);w(s.g+o.p+o.player_size+5,0);ready=true
 end
 w(s.g+o.p+8,90)
 for i=0,95 do local a=s.g+o.e+i*o.enemy_size;word(a,304+(i%8)*4);word(a+2,200+math.floor(i/8)*4);w(a+4,120);w(a+5,0);w(a+9,0);w(a+10,0);w(s.enemy_visual_dirty+i,1)end
end,emu.callbackType.write,s.perf_stage,s.perf_stage)
emu.addMemoryCallback(function()
 if not ready or case>=#queries/5 then return end
 local base=case*5;local flags=queries:byte(base+5);local nextVersion=math.floor(flags/2)
 if nextVersion~=version then
  for i=0,767 do w(s.g+o.cells+i,maps:byte(nextVersion*768+i+1));w(s.g+o.health+i,127)end
  word(s.collision_revision,(r(s.collision_revision)+r(s.collision_revision+1)*256+1)%65536)
  w(s.g+o.dirty,1);version=nextVersion
 end
 word(s.collision_x,queries:byte(base+1)+queries:byte(base+2)*256)
 word(s.collision_y,queries:byte(base+3)+queries:byte(base+4)*256)
 w(s.collision_props,flags%2);active=true
end,emu.callbackType.exec,s.collision_entry,s.collision_entry)
local function capture()
 if not active then return end
 results[#results+1]=string.char(emu.getState()['cpu.a']%256);case=case+1;active=false
 if case==#queries/5 then
  local h=assert(io.open(root..'/build/collision-reference.bin','wb'));h:write(table.concat(results));h:close();done('PASS all collision queries executed')
 end
end
emu.addMemoryCallback(capture,emu.callbackType.exec,s.collision_yes,s.collision_yes)
emu.addMemoryCallback(capture,emu.callbackType.exec,s.collision_no,s.collision_no)
