local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+r(a+1)*256 end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function g(n)return s.g+o[n]end
local function p(i,n)return g('p')+i*o.player_size+o['p_'..n]end
local inputs=dofile(root..'/build/feature-input.lua');local frame,phase,n=0,0,0;local vram={};local c1,c2=7*32+6,7*32+9
local function finish(message)local f=assert(io.open(root..'/build/feature-native-result.txt','w'));f:write(message..'\n');f:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)end
local function guard(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish('FAIL '..tostring(err))end end end
w(0x700000,0)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
local function setup(mode)
 for i=0,o.size-1 do w(s.g+i,0)end;for i=0,14 do w(g('settings')+i,r(s.default_settings+i))end
 word(s.g+14,123);w(g('scene'),1);w(g('mode'),mode);word(g('combo'),1);word(g('peak'),1);w(g('wave'),1);word(g('remaining'),1);w(g('intermission'),250)
 word(p(0,'x'),88);word(p(0,'y'),120);w(p(0,'dir'),2);w(p(0,'hp'),100);w(p(0,'inv'),255);word(p(1,'x'),168);word(p(1,'y'),120)
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_head,0);word(s.flow_tail,0);w(s.flow_dirty,1);w(s.crowd_stale,1);w(s.grid_stale,1);word(s.route_dirty,1);word(s.collision_revision,(u(s.collision_revision)+1)%65536)
 for _,name in ipairs({'pending_count','pending_head','pending_tail','shot_cursor','effect_cursor'})do word(s[name],0)end
 for i=0,31 do w(0x7f2a00+i,1)end;w(g('dirty'),1)
end
local pads={16,16,32,32,32,16,64,16};local weapons={1,6,1,0,9,0,1,0}
emu.addEventCallback(guard(function()
 frame=frame+1;assert(frame<1900,'feature timeout phase '..phase..' n '..n)
 if phase==1 and n>2 then
  local at=0xc000+7*128+6*4;local value=emu.read(at,emu.memType.snesVideoRam)+256*emu.read(at+1,emu.memType.snesVideoRam);value=value%1024
  if value==6 or value==130 or value==132 or value==134 or(value==0 and r(g('cells')+c1)==0)then vram[value]=true end
 end
end),emu.eventType.endFrame)
emu.addMemoryCallback(guard(function(a,v)
 if frame<180 then return end
 if v==10 then
  if phase==0 then setup(0);w(g('cells')+c1,3);w(g('health')+c1,16);phase=1 end
  w(g('intermission'),250);w(p(0,'inv'),255);word(inputs[1],0);word(inputs[2],0);word(s.g+16,0);word(s.g+18,0)
  if phase==1 then w(p(0,'cool'),0);word(inputs[1],0x4000)
  elseif phase==2 then word(inputs[1],pads[n+1]);if n==7 then for weapon=1,9 do word(p(0,'ammo')+weapon*2,0)end end
  elseif phase==3 then
   if n==0 or n==93 or n==111 then word(inputs[1],0x4000)end
   if n==91 then word(inputs[1],16)end;if n==92 then word(inputs[1],32)end
   if n==93 then word(p(0,'x'),136);w(p(0,'dir'),2)end
  end
 elseif v==14 and phase>0 then
  n=n+1
  if phase==1 and n==60 then
   for _,base in ipairs({6,130,132,134,0})do assert(vram[base],'wall damage stage missing in actual VRAM '..base)end
   setup(0);w(g('unlocked'),9);word(p(0,'ammo')+2,1);word(p(0,'ammo')+12,2);word(p(0,'ammo')+18,1);phase=2;n=0
  elseif phase==2 then
   assert(r(p(0,'weapon'))==weapons[n],'empty weapon cycle case '..n)
   if n==8 then setup(0);w(g('unlocked'),6);w(p(0,'weapon'),6);word(p(0,'ammo')+12,3);local e=g('e');word(e,104);word(e+2,120);w(e+4,255);w(e+9,255);phase=3;n=0 end
  elseif phase==3 then
   if n==90 then assert(r(g('cells')+c1)==4 and r(g('health')+c1)==2,'claymore detonated under standing zombie')end
   if n==95 then assert(r(g('cells')+c1)==4 and r(g('cells')+c2)==4,'switching back did not allow a second claymore')end
   if n==114 then assert(r(g('cells')+c1)==0 and r(g('cells')+c2)==0,'next use did not detonate both claymores');assert(u(p(0,'ammo')+12)==1,'detonating consumed ammo');setup(1);w(p(1,'cool'),240);w(p(1,'weapon'),1);word(p(1,'ammo')+2,13);phase=4;n=0 end
  elseif phase==4 then
   if n<240 then assert(r(p(1,'hp'))==0,'early auto respawn '..n)end
   if n==240 then assert(r(p(1,'hp'))==50 and r(p(1,'inv'))>0 and u(p(1,'ammo')+2)==13,'automatic partner respawn failed');finish('PASS actual VRAM shows all four wall damage states and destruction; 8 empty-weapon cycles; zombie contact leaves claymores intact, switch-back places another and next use triggers both; automatic partner respawn after 240 Normal-speed updates')end
  end
 end
end),emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
