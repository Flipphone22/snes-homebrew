-- Fixed simulation workload: identical state after 480 complete updates.
local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/matched-symbols.lua')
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
 emu.setInput(pad(state),0,0);emu.setInput(pad(frame>=200 and state or{}),inputMode=='normal'and 1 or 0,inputMode=='normal'and 0 or 1)
end,emu.eventType.inputPolled)
local function setup(count)
 if s.round_elapsed then word(s.round_elapsed,0)end;if s.run_round then w(s.run_round,1)end;if s.shake_ticks then w(s.shake_ticks,0)end;if s.devil_source then w(s.devil_source,255)end
 if s.crowd_stale then w(s.crowd_stale,1)end
 local defaults={};for i=0,14 do defaults[i]=r(s.default_settings+i)end
 for i=0,o.size-1 do w(s.g+i,0)end
 for i=0,14 do w(g('settings')+i,defaults[i])end
 for _,name in ipairs({'pending_count','pending_head','pending_tail'})do assert(s[name],name);word(s[name],0)end
 if s.route_epoch then word(s.route_epoch,0)end
 if s.world_cell then for row=0,31 do w(0x7f2a00+row,1)end end
 if s.collision_revision then word(s.collision_revision,(u(s.collision_revision)+1)%65536)end
 moved2=0;word(g('tick'),0);word(g('score'),0);word(g('score')+2,0);word(g('combo'),1);word(g('peak'),125);word(g('combo_time'),0);w(g('notice_timer'),0);w(g('multikill'),0);minAlive=96;maxBullets=0;maxAlive=0;killsAtStart=u(g('kills'));word(s.g+14,0x4b1d);word(g('kills'),0);w(g('wave'),20);w(g('settings')+o.s_speed,1);w(g('settings')+o.s_friendly,1);w(g('settings')+o.s_devils,1);w(p('cool'),0)
 if s.shot_cursor then word(s.shot_cursor,0)end
 if s.effect_cursor then word(s.effect_cursor,0)end
 for i=0,23 do w(g('fx')+i*o.fx_size+6,0)end
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_head,0);word(s.flow_tail,0);assert(s.flow_targets);word(s.flow_targets,65535);word(s.flow_targets+2,65535) -- invalidate by target values; LTO may invert the private dirty boolean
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
 w(g('intermission'),0);word(g('remaining'),2000);w(g('dirty'),1);start=u(g('tick'));stats={};clocks={};lastClock=emu.getState()['masterClock'];caseClock=lastClock
end
local beginFrame,beginClock=0,0;local records,states,initials,renderLogs={},{},{},{}
local rendered,pending,flags=true,false,{};local startPresents,startCatchups,startResyncs=0,0,0
local function counter(name)return s[name]and u(s[name])or 0 end
local function begin_case()
 setup(96);beginFrame=frame;beginClock=emu.getState().masterClock;rendered=true;pending=false;flags={}
 startPresents=counter('presented_frames');startCatchups=counter('simulation_catchups');startResyncs=counter('simulation_resyncs')
 local initial={};for i=0,o.size-1 do initial[#initial+1]=string.char(r(s.g+i))end;initials[#initials+1]=table.concat(initial)
end
local function finish_case()
 assert(u(g('tick'))==480,'tick count');assert(#flags==480,'update/render log '..#flags)
 local state={};for i=0,o.size-1 do state[#state+1]=string.char(r(s.g+i))end;states[#states+1]=table.concat(state);renderLogs[#renderLogs+1]=table.concat(flags)
 local presents=s.presented_frames and (counter('presented_frames')-startPresents)%65536 or 480
 records[#records+1]='{"ticks":480,"video_frames":'..(frame-beginFrame)..',"presentations":'..presents..',"catchup_updates":'..((counter('simulation_catchups')-startCatchups)%65536)..',"clock_resyncs":'..((counter('simulation_resyncs')-startResyncs)%65536)..',"master_clocks":'..(emu.getState().masterClock-beginClock)..',"kills":'..u(g('kills'))..',"p1_weapon":'..r(p('weapon'))..',"p2_weapon":'..r(g('p')+o.player_size+o.p_weapon)..'}'
 pending=true
 if case==2 then
  for _,output in ipairs({{'matched-result.json','['..table.concat(records,',')..']'},{'matched-states.bin',table.concat(states)},{'matched-initial.bin',table.concat(initials)},{'matched-renders.bin',table.concat(renderLogs)}})do
   local f=assert(io.open(root..'/build/'..output[1],'wb'));f:write(output[2]);f:close()
  end
  emu.stop(0)
 end
end
emu.addEventCallback(function()frame=frame+1;assert(frame<5000,'matched benchmark timeout')end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 if frame<200 then return end
 if v==1 then
  rendered=true
  if case==0 then case=1;begin_case()elseif pending then case=case+1;begin_case()end
 elseif v==10 and case>0 and not pending then
  for j=0,1 do w(g('p')+j*o.player_size+o.p_inv,90)end
  flags[#flags+1]=rendered and string.char(1)or string.char(0);rendered=false
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
-- Stop at the same completed C update on both scheduling implementations.
-- A render-boundary stop can skip tick 480 when the engine catches up.
local returnHooks={}
local updateReturnSp=0
local moving=os.getenv('SNES_BENCH_MOVING')=='1'
local traceEnabled=os.getenv('SNES_BENCH_TRACE')=='1';local traceStates={};local traceLast=0
emu.addMemoryCallback(function()
 if frame<200 or case==0 or pending then return end
 if moving then local dirs={0x0100,0x0400,0x0200,0x0800};local pad=0xc000+dirs[math.floor(u(g('tick'))/120)%4+1];word(s.test_pad0,pad);word(s.test_pad1,pad)end
 local sp=emu.getState()['cpu.sp'];updateReturnSp=sp+2;local ret=0x7e0000+(r(sp+1)+r(sp+2)*256+1)%65536
 if not returnHooks[ret]then
  returnHooks[ret]=true
  emu.addMemoryCallback(function()
   if not pending and case>0 and emu.getState()['cpu.sp']==updateReturnSp then
    local t=u(g('tick'));if traceEnabled and case==2 and t>traceLast then local state={};for i=0,o.size-1 do state[#state+1]=string.char(r(s.g+i))end;traceStates[#traceStates+1]=table.concat(state);traceLast=t;if t==480 then local h=assert(io.open(root..'/build/matched-trace.bin','wb'));h:write(table.concat(traceStates));h:close()end end
    if t==480 then finish_case()end
   end
  end,emu.callbackType.exec,ret,ret,cpu)
 end
end,emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
