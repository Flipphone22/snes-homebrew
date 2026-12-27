local root=os.getenv('SNES_ZOMBIES_ROOT')
local function checked(fn)return function(...)local ok,err=pcall(fn,...);if not ok then local f=assert(io.open(root..'/build/survival-perf-result.txt','w'));f:write('FAIL '..tostring(err));f:close();emu.stop(1)end end end
local addMemory,addEvent=emu.addMemoryCallback,emu.addEventCallback
emu.addMemoryCallback=function(fn,...)return addMemory(checked(fn),...)end
emu.addEventCallback=function(fn,...)return addEvent(checked(fn),...)end
local s=dofile(root..'/build/survival-symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+r(a+1)*256 end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function g(n)return s.g+o[n]end
local function p(n)return g('p')+o['p_'..n]end
local function e(i,n)return g('e')+i*o.enemy_size+o['e_'..n]end
local frame,start,case,stats,lines=0,0,0,{},{}
local counts={96,96}
local weapons={1,7};local weaponFlags={8194,12288};local partnerWeapons={2,9};local partnerFlags={8704,8256}
local mapsFile=assert(io.open(root..'/assets/maps.bin','rb'));local maps=mapsFile:read('*a');mapsFile:close()
local maxBullets,maxAlive,killsAtStart=0,0,0;local minAlive=96;local spawn_x,spawn_y={},{}
local clocks,lastStage,lastClock,caseClock={},0,0,0
local presentations,catchupStart,resyncStart=0,0,0
local function counter(name)return s[name]and u(s[name])or 0 end
if s.presented_frames then emu.addMemoryCallback(function()if frame>=200 and case>0 then presentations=presentations+1 end end,emu.callbackType.write,s.presented_frames,s.presented_frames,cpu)end
emu.addMemoryCallback(function(address,value)
 if value==8 and not s.presented_frames and frame>=200 and case>0 then presentations=presentations+1 end
 local now=emu.getState()['masterClock']
 if frame>=200 and case>0 and lastClock>0 then clocks[lastStage]=(clocks[lastStage]or 0)+now-lastClock end
 lastStage=value;lastClock=now
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.write(0x700000,0,cpu)
local inputMode=nil
local moved2=0
local function pad(state)local result={};for _,key in ipairs({'up','down','left','right','a','b','x','y','l','r','start','select'})do result[key]=state[key]or false end;return result end
emu.addEventCallback(function()
 if inputMode==nil then
  emu.setInput({left=true},1,0);inputMode=emu.getInput(1).left and 'normal'or 'workaround'
  if inputMode=='workaround'then emu.setInput({left=true},0,1);assert(emu.getInput(1).left,'Mesen cannot inject port two')end
 end
 local state={start=frame>=120 and frame<160,y=frame>=200,b=frame>=200}
 if case>=1 then local dirs={'right','down','left','up'};state[dirs[math.floor((frame-200)%240/60)+1]]=true end
 emu.setInput(pad(state),0,0);emu.setInput(pad(frame>=200 and state or{}),inputMode=='normal'and 1 or 0,inputMode=='normal'and 0 or 1)
end,emu.eventType.inputPolled)
local function setup(count)
 if s.crowd_stale then w(s.crowd_stale,1)end
 if s.world_cell then for row=0,31 do w(0x7f2a00+row,1)end end
 if s.collision_revision then word(s.collision_revision,(u(s.collision_revision)+1)%65536)end
 moved2=0;word(g('tick'),0);word(g('score'),0);word(g('score')+2,0);word(g('combo'),1);word(g('peak'),125);word(g('combo_time'),0);w(g('notice_timer'),0);w(g('multikill'),0);minAlive=96;maxBullets=0;maxAlive=0;killsAtStart=u(g('kills'));word(s.g+14,0x4b1d);word(g('kills'),0);w(g('wave'),20);w(g('settings')+o.s_speed,1);w(g('settings')+o.s_friendly,1);w(g('settings')+o.s_devils,1);w(p('cool'),0)
 if s.shot_cursor then word(s.shot_cursor,0)end
 if s.effect_cursor then word(s.effect_cursor,0)end
 for i=0,23 do w(g('fx')+i*o.fx_size+6,0)end
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_head,0);word(s.flow_tail,0);w(s.flow_dirty,1)
 w(g('mode'),1);w(g('scene'),1);w(g('unlocked'),9);w(p('weapon'),weapons[case]);word(p('x'),256);word(p('y'),232);w(p('dir'),0);w(p('hp'),100)
 w(g('map'),7)
 for i=0,o.cells_count-1 do local kind=maps:byte(7*768+i+1);w(g('cells')+i,kind);w(g('health')+i,kind==2 and 2 or kind==3 and 16 or 0)end
 for j=0,1 do local at=g('p')+j*o.player_size;word(at+o.p_x,232+j*40);word(at+o.p_y,232);w(at+o.p_hp,100);w(at+o.p_dir,j==0 and 6 or 2);w(at+o.p_weapon,j==0 and weapons[case]or partnerWeapons[case]);w(at+o.p_cool,0);w(at+o.p_inv,90)
  for weapon=0,9 do word(at+o.p_ammo+weapon*2,600);word(g('flags')+weapon*2,8192)end
  for dy=-1,1 do for dx=-1,1 do local cell=(14+dy)*32+14+j*2+dx;w(g('cells')+cell,0)end end
 end
 word(g('flags')+weapons[case]*2,weaponFlags[case]);word(g('flags')+partnerWeapons[case]*2,partnerFlags[case]);w(g('upgrade_cursor'),58)
 for i=0,95 do w(g('blood')+i,0)end;for i=0,191 do w(g('blood_more')+i,0)end
 for i=0,95 do word(e(i,'x'),80+(i%12)*28);word(e(i,'y'),64+math.floor(i/12)*36);w(e(i,'hp'),i<count and (i%8==0 and 12 or 4)or 0);w(e(i,'type'),i%8==0 and 1 or 0);w(e(i,'stun'),0);w(e(i,'flash'),0);if s.enemy_visual_dirty then w(s.enemy_visual_dirty+i,1)end end
 for i=0,23 do w(g('b')+i*o.bullet_size+6,0)end
 local occupied={}
 for i=0,95 do
  local cell=math.floor(u(e(i,'y'))/16)*32+math.floor(u(e(i,'x'))/16)
  while occupied[cell] or r(g('cells')+cell)~=0 or cell%32==0 or cell%32==31 or cell<32 or cell>=736 do cell=(cell+1)%768 end
  occupied[cell]=true;spawn_x[i+1]=(cell%32)*16+8;spawn_y[i+1]=math.floor(cell/32)*16+8;word(e(i,'x'),spawn_x[i+1]);word(e(i,'y'),spawn_y[i+1])
 end
 w(g('intermission'),0);word(g('remaining'),2000);w(g('dirty'),1);start=u(g('tick'));presentations=0;catchupStart=counter('simulation_catchups');resyncStart=counter('simulation_resyncs');stats={};clocks={};lastClock=emu.getState()['masterClock'];caseClock=lastClock
end
emu.addEventCallback(function()
 frame=frame+1
 if frame==200 then case=1;setup(counts[case])end
 if frame>=200 then
  local at=g('p')+o.player_size;moved2=math.max(moved2,math.abs(u(at+o.p_x)-272)+math.abs(u(at+o.p_y)-232))
  for j=0,1 do w(g('p')+j*o.player_size+o.p_inv,90)end
  local active=0;for i=0,23 do if r(g('b')+i*o.bullet_size+6)>0 then active=active+1 end end;maxBullets=math.max(maxBullets,active)
  local alive=0;for i=0,95 do if r(e(i,'hp'))>0 then alive=alive+1 end end;maxAlive=math.max(maxAlive,alive);minAlive=math.min(minAlive,alive)
  local stage=r(s.perf_stage);stats[stage]=(stats[stage]or 0)+1
  if (frame-200)%1200==1199 then
   local finishClock=emu.getState()['masterClock'];clocks[lastStage]=(clocks[lastStage]or 0)+finishClock-lastClock;lastClock=finishClock
   local accounted=0;for k,v in pairs(clocks)do accounted=accounted+v end;assert(accounted==finishClock-caseClock,'profiling clock accounting')
   local parts={};for i=1,14 do parts[#parts+1]=i..'='..(stats[i]or 0)end
   local timing={};for i=1,14 do timing[#timing+1]=i..'='..(clocks[i]or 0)end
   assert(moved2>4,'port two never moved');local at=g('p')+o.player_size;local partnerWeapon=r(at+o.p_weapon);local ammo=u(at+o.p_ammo+partnerWeapon*2);assert(partnerWeapon==0 or ammo<600,'port two never fired')
   lines[#lines+1]='p2_motion='..moved2..' p2_weapon='..partnerWeapon..' p2_ammo='..ammo..' presentations='..presentations..' catchup_updates='..((counter('simulation_catchups')-catchupStart)%65536)..' clock_resyncs='..((counter('simulation_resyncs')-resyncStart)%65536)..' input='..inputMode..' weapon='..weapons[case]..' max_bullets='..maxBullets..' max_alive='..maxAlive..' min_alive='..minAlive..' kills='..u(g('kills'))..'; '..counts[case]..' enemies, firing: '..((u(g('tick'))-start)%65536)..' ticks/1200 frames'..(case>=1 and ' moving' or ' stationary')..'; '..table.concat(parts,',')..'; master_clocks='..table.concat(timing,',')..'; elapsed_master_clocks='..(finishClock-caseClock)
   if case==#counts then local f=io.open(root..'/build/survival-perf-result.txt','w');f:write(table.concat(lines,'\n'));f:close();emu.stop(0)else case=case+1;setup(counts[case])end
  end
 end
end,emu.eventType.endFrame)
