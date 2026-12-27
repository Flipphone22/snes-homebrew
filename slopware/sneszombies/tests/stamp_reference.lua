local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/stamp-symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local frame,ready,case,active=0,false,0,false
local results={}
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function done(message)
 local f=assert(io.open(root..'/build/stamp-reference-result.txt','w'));f:write(message..'\n');f:close();emu.stop(0)
end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>1500 then done('FAIL stamp fixture timeout at '..case)end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(address,value)
 if value~=1 or frame<180 then return end
 if not ready then
  w(s.g+o.scene,1);w(s.g+o.mode,2);w(s.g+o.intermission,250);word(s.g+o.remaining,1)
  for i=0,767 do w(s.g+o.cells+i,0);w(s.g+o.health+i,0)end
  for i=0,1 do local p=s.g+o.p+i*o.player_size;word(p,232+i*48);word(p+2,200);w(p+5,100)end
  for i=0,95 do
   local a=s.g+o.e+i*o.enemy_size;local group=math.floor(i/16)*4+i%4;local member=math.floor((i%16)/4)
   word(a,144+(group%4)*40+member*4);word(a+2,144+math.floor(group/4)*64+member*4)
   w(a+4,i<48 and 120 or 0);w(a+5,0);w(a+9,0);w(a+10,0);w(s.enemy_visual_dirty+i,1)
  end
  w(s.g+o.dirty,1);ready=true
 end
 for slot=0,7 do w(s.clusters+slot*14+13,0)end
end,emu.callbackType.write,s.perf_stage,s.perf_stage)
emu.addMemoryCallback(function()
 if not ready or case>=256 then return end
 word(s.compose_src,math.floor(case/8));word(s.compose_at,(case%8)*2)
 for i=0,511 do w(0x7f4000+i,255)end
 active=true
end,emu.callbackType.exec,s.stamp_entry,s.stamp_entry)
emu.addMemoryCallback(function()
 if not active then return end
 local bytes={};for i=0,511 do bytes[#bytes+1]=string.char(r(0x7f4000+i))end
 results[#results+1]=table.concat(bytes);case=case+1;active=false
 if case==256 then
  local f=assert(io.open(root..'/build/stamp-reference.bin','wb'));f:write(table.concat(results));f:close();done('PASS all 256 compiled stamp routines executed')
 end
end,emu.callbackType.exec,s.stamp_done,s.stamp_done)
