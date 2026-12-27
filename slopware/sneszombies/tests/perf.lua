local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/symbols.lua')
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
local counts={0,10,24,48,96,24,96}
local clocks,lastStage,lastClock,caseClock={},0,0,0
emu.addMemoryCallback(function(address,value)
 local now=emu.getState()['masterClock']
 if frame>=200 and case>0 and lastClock>0 then clocks[lastStage]=(clocks[lastStage]or 0)+now-lastClock end
 lastStage=value;lastClock=now
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()
 local pad={start=frame>=120 and frame<160,y=frame>=200};if case>=6 then local dirs={'right','down','left','up'};pad[dirs[math.floor((frame-200)%240/60)+1]]=true end;emu.setInput(pad,0,0)
end,emu.eventType.inputPolled)
local function setup(count)
 if s.crowd_stale then w(s.crowd_stale,1)end
 if s.world_cell then for row=0,31 do w(0x7f2a00+row,1)end end
 if s.collision_revision then word(s.collision_revision,(u(s.collision_revision)+1)%65536)end
 word(g('tick'),0);word(s.g+14,0x4b1d);word(g('kills'),0);w(g('wave'),1);w(g('settings')+o.s_speed,1);w(p('cool'),0)
 for i=0,23 do w(g('fx')+i*o.fx_size+6,0)end
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_head,0);word(s.flow_tail,0);w(s.flow_dirty,1)
 w(g('mode'),0);w(g('scene'),1);w(g('unlocked'),0);w(p('weapon'),0);word(p('x'),256);word(p('y'),232);w(p('dir'),0);w(p('hp'),100)
 for i=0,o.cells_count-1 do w(g('cells')+i,0);w(g('health')+i,0)end
 for i=0,95 do w(g('blood')+i,0)end;for i=0,191 do w(g('blood_more')+i,0)end
 for i=0,95 do word(e(i,'x'),152+(i%12)*18);word(e(i,'y'),144+math.floor(i/12)*9);w(e(i,'hp'),i<count and 120 or 0);w(e(i,'type'),0);w(e(i,'stun'),0);w(e(i,'flash'),0);if s.enemy_visual_dirty then w(s.enemy_visual_dirty+i,1)end end
 for i=0,23 do w(g('b')+i*o.bullet_size+6,0)end
 w(g('intermission'),250);word(g('remaining'),1);w(g('dirty'),1);start=u(g('tick'));stats={};clocks={};lastClock=emu.getState()['masterClock'];caseClock=lastClock
end
emu.addEventCallback(function()
 frame=frame+1
 if frame==200 then case=1;setup(counts[case])end
 if frame>=200 then
  w(p('inv'),90);w(g('intermission'),250)
  local stage=r(s.perf_stage);stats[stage]=(stats[stage]or 0)+1
  if (frame-200)%600==599 then
   local finishClock=emu.getState()['masterClock'];clocks[lastStage]=(clocks[lastStage]or 0)+finishClock-lastClock;lastClock=finishClock
   local accounted=0;for k,v in pairs(clocks)do accounted=accounted+v end;assert(accounted==finishClock-caseClock,'profiling clock accounting')
   local parts={};for i=1,14 do parts[#parts+1]=i..'='..(stats[i]or 0)end
   local timing={};for i=1,14 do timing[#timing+1]=i..'='..(clocks[i]or 0)end
   lines[#lines+1]=counts[case]..' enemies, firing: '..((u(g('tick'))-start)%65536)..' ticks/600 frames'..(case>=6 and ' moving' or ' stationary')..'; '..table.concat(parts,',')..'; master_clocks='..table.concat(timing,',')..'; elapsed_master_clocks='..(finishClock-caseClock)
   if case==#counts then local f=io.open(root..'/build/perf-result.txt','w');f:write(table.concat(lines,'\n'));f:close();emu.stop(0)else case=case+1;setup(counts[case])end
  end
 end
end,emu.eventType.endFrame)
