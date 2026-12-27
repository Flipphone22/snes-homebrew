local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function g(n)return s.g+o[n]end
local function e(i,n)return g('e')+i*o.enemy_size+o['e_'..n]end
local frame,updates,started,launches,tracked,checks=0,0,false,0,{},0
local before={}
local cacheHits=0
local function finish(message)local f=assert(io.open(root..'/build/enemy-rules-result.txt','w'));f:write(message..'\n');f:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)end
local function guard(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish('FAIL '..tostring(err))end end end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(guard(function()frame=frame+1;assert(frame<2200,'timeout at '..updates)end),emu.eventType.endFrame)
local function setup()
 for i=0,o.size-1 do w(s.g+i,0)end
 for i=0,14 do w(g('settings')+i,r(s.default_settings+i))end
 w(g('scene'),1);w(g('wave'),20);word(g('combo'),1);word(g('peak'),1);word(s.g+14,123);w(g('intermission'),250);word(g('remaining'),2000)
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_head,0);word(s.flow_tail,0);w(s.flow_dirty,1)
 word(g('p')+o.p_x,256);word(g('p')+o.p_y,192);w(g('p')+o.p_hp,100)
 for i=0,95 do word(e(i,'x'),40+i%12*32);word(e(i,'y'),40+math.floor(i/12)*32);w(e(i,'hp'),255);w(s.enemy_visual_dirty+i,1)end
 w(s.crowd_stale,1);w(s.grid_stale,1);word(s.route_dirty,1);word(s.collision_revision,(u(s.collision_revision)+1)%65536)
 for i=0,31 do w(0x7f2a00+i,1)end
end
emu.addMemoryCallback(guard(function(a,v)
 if frame<180 then return end
 if v==13 and not started then setup();started=true end
 if not started then return end
 if v==13 then before={};for i=0,95 do before[i]={u(e(i,'x')),u(e(i,'y')),r(s.enemy_visual_dirty+i),r(e(i,'flash'))}end end
 if v==9 then
  for i=0,23 do local b=g('b')+i*o.bullet_size
   if r(b+6)>0 and r(b+8)==2 then
    assert(updates>=120,'ordinary zombie fired');assert(r(b+7)==10,'devil shot kind');local age=r(b+9);local old=tracked[i]
    if old and age>old.age then assert(r(b+4)==old.dx and r(b+5)==old.dy,'fireball changed direction');checks=checks+1 end
    tracked[i]={age=age,dx=r(b+4),dy=r(b+5)}
   else tracked[i]=nil end
  end
 end
 if v==14 then
  updates=updates+1;local cells={};local actors={}
  for i=0,95 do if r(e(i,'hp'))>0 then
   local x,y=u(e(i,'x')),u(e(i,'y'));local old=before[i];if old and old[3]==0 and old[4]==0 and r(e(i,'flash'))==0 and old[1]==x and old[2]==y and r(e(i,'type'))==0 then assert(r(s.enemy_visual_dirty+i)==0,'blocked actor dirtied cached pixels without movement or flash')end;local cell=math.floor(y/16)*32+math.floor(x/16)
   assert(not cells[cell],'shared tile '..cell);cells[cell]=i;assert(r(0x7fd000+cell)==i,'reservation mismatch for '..i)
   for _,a in ipairs(actors)do assert(math.abs(x-a[1])>=12 or math.abs(y-a[2])>=12,'overlapping bodies')end
   actors[#actors+1]={x,y}
  end end
  w(g('p')+o.p_inv,90);word(g('p')+o.p_x,updates%160<80 and 440 or 72);word(g('p')+o.p_y,updates%100<50 and 328 or 56);w(g('intermission'),250)
  if updates==120 then for i=0,3 do w(e(i,'type'),1);w(e(i,'cool'),0);w(s.enemy_visual_dirty+i,1)end end
  if updates==600 then assert(cacheHits>10,'negative cache not exercised '..cacheHits);assert(launches>=8,'too few actual devil launches '..launches);assert(checks>=30,'too few fireball trajectory samples '..checks);finish('PASS 600 native crowd updates, unique tiles and body clearance; only devils launch shots ('..launches..'); '..checks..' moving-target samples keep launch velocities; '..cacheHits..' live blocker shortcuts')end
 end
end),emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
local function shot()
 if not started or r(s.shot_owner)~=2 then return end
 assert(updates>=120,'normal zombie launched shot');local actor=u(s.enemy_event_actor)
 assert(r(actor+5)==1,'non-devil launched shot');assert(u(s.shot_x)==u(actor) and u(s.shot_y)==u(actor+2),'shot did not start at devil');launches=launches+1
end
emu.addMemoryCallback(guard(shot),emu.callbackType.exec,s.native_shot+0x800000,s.native_shot+0x800000,cpu)
emu.addMemoryCallback(guard(shot),emu.callbackType.exec,s.native_shot+0x7e0000,s.native_shot+0x7e0000,cpu)

if s.native_crowd_cache_hit then emu.addMemoryCallback(function()if started then cacheHits=cacheHits+1 end end,emu.callbackType.exec,s.native_crowd_cache_hit+0x800000,s.native_crowd_cache_hit+0x800000,cpu)end
