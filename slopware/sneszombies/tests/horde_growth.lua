local root=os.getenv('SNES_ZOMBIES_ROOT');local out=os.getenv('SNES_HORDE_OUT')
local s=dofile(out..'/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local f=assert(io.open(out..'/fixtures.bin','rb'));local data=f:read('*a');f:close()
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local count=data:byte(1)+256*data:byte(2)+65536*data:byte(3)+16777216*data:byte(4)
local stride=o.size+384+768+192;assert(#data==4+o.size+count*stride)
local frame,updates,peak,started,armed,finished,retSp,clock=0,0,0,false,false,false,0,0
local hooks={};local startPresents=0
local function finish(ok,message)
 if finished then return end;finished=true;local f=assert(io.open(out..'/result.txt','w'));f:write((ok and'PASS 'or'FAIL ')..message..'\n');f:close();emu.stop(ok and 0 or 1)
end
local function checked(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish(false,tostring(err))end end end
local function compare()
 if not armed or finished or emu.getState()['cpu.sp']~=retSp then return end
 local at=4+o.size+updates*stride
 local function block(address,n,label,skip)
  for i=0,n-1 do if not skip or not skip(i)then local expected=data:byte(at+i+1);assert(r(address+i)==expected,'update '..updates..' '..label..' byte '..i..' expected '..expected..' actual '..r(address+i))end end;at=at+n
 end
 block(s.g,o.size,'Game');block(0x7f6400,384,'HP');block(0x7fd000,768,'reservations')
 block(0x7fd900,192,'timestamps',function(i)return r(s.g+o.e+math.floor(i/2)*o.enemy_size+5)<16 end)
 local population=0;local bits={0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4}
 for i=0,95 do local e=s.g+o.e+i*o.enemy_size;if r(e+4)>0 then local mask=math.floor(r(e+5)/16);population=population+(mask==0 and 1 or bits[mask+1])end end
 if population>peak then peak=population end;updates=updates+1;armed=false
 if updates%120==0 then local f=assert(io.open(out..'/progress.txt','w'));f:write('updates='..updates..' population='..population..' peak='..peak);f:close()end
 if updates==count then
  assert(peak>96,'natural spawning remained capped at 96')
  local clocks=emu.getState().masterClock-clock
  finish(true,updates..' natural horde updates match every Game/HP/reservation byte; peak='..peak..' master_clocks='..clocks..' presentations='..((u(s.presented_frames)-startPresents)%65536))
 end
end
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(checked(function()frame=frame+1;assert(frame<20000,'horde growth timeout '..updates)end),emu.eventType.endFrame)
emu.addMemoryCallback(checked(function()
 if frame<240 or finished or armed then return end
 if not started then
  for i=0,o.size-1 do w(s.g+i,data:byte(5+i))end
  for i=0,383 do w(0x7f6400+i,0)end
  for i=0,191 do w(0x7fd900+i,0)end
  w(s.pack_entities,0);w(s.pack_cursor,0);w(s.pack_hit_member,255);w(s.pack_defer_split,0);w(s.pack_motion_mask,0)
  word(s.population_alive,0);word(s.round_elapsed,0);w(s.run_round,100);w(s.devil_source,255);w(s.shake_ticks,0)
  w(s.crowd_stale,1);w(s.grid_stale,1);w(s.render_alive,0)
  for _,name in ipairs({'pending_count','pending_head','pending_tail','flow_head','flow_tail','route_epoch','shot_cursor','effect_cursor'})do if s[name]then word(s[name],0)end end
  for i=0,767 do w(s.flow+i,255)end;word(s.flow_targets,65535);word(s.flow_targets+2,65535);w(s.flow_dirty,1)
  word(s.collision_revision,(u(s.collision_revision)+1)%65536);word(s.route_dirty,1)
  for i=0,31 do w(0x7f2a00+i,1)end
  started=true;clock=emu.getState().masterClock;startPresents=u(s.presented_frames)
 end
 local p=s.g+o.p;w(p+o.p_inv,255);word(p+o.p_x,math.floor(updates/180)%2==1 and 384 or 128);word(p+o.p_y,math.floor(updates/360)%2==1 and 288 or 96)
 w(s.g+o.dirty,0);word(s.test_pad0,0);word(s.test_pad1,0)
 armed=true;local st=emu.getState();local sp=st['cpu.sp'];retSp=sp+2;local ret=st['cpu.k']*65536+(u(sp+1)+1)%65536
 if not hooks[ret]then hooks[ret]=true;emu.addMemoryCallback(checked(compare),emu.callbackType.exec,ret,ret,cpu)end
end),emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
