local root=os.getenv('SNES_ZOMBIES_ROOT');local out=os.getenv('SNES_PACKS_OUT');local s=dofile(out..'/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local h=assert(io.open(out..'/fixtures.bin','rb'));local data=h:read('*a');h:close()
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local count=data:byte(1)+256*data:byte(2)+65536*data:byte(3)+16777216*data:byte(4)
local stateBytes=o.size+3708;local stride=stateBytes*2+4;assert(#data==4+count*stride)
local frame,case,armed,finished,retSp=0,0,false,false,0;local hooks={}
local function finish(message)if finished then return end;finished=true;local f=assert(io.open(out..'/result.txt','w'));f:write(message..'\n');f:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)end
local function checked(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish('FAIL '..tostring(err))end end end
local globals={s.round_elapsed,s.round_elapsed+1,s.run_round,s.shake_ticks,s.devil_source,s.pack_entities,s.pack_motion_mask,s.pack_hit_member,s.pack_defer_split,s.pack_cursor,s.population_alive,s.population_alive+1}
local function transfer(base,check)
 local at=base
 local function block(address,n,label,skip)
  for i=0,n-1 do local expected=data:byte(at+i+1);if check then if not skip or not skip(i)then assert(r(address+i)==expected,'case '..case..' '..label..' byte '..i..' expected '..expected..' actual '..r(address+i))end else w(address+i,expected)end end;at=at+n
 end
 block(s.g,o.size,'Game');block(0x7f6400,384,'member HP');block(0x7f6600,2304,'rail members');block(0x7f6f60,48,'rail state')
 block(0x7fd900,192,'pack timestamps',function(i)local id=math.floor(i/2);return r(s.g+o.e+id*o.enemy_size+o.e_type)<16 end)
 for _,address in ipairs(globals)do local v=data:byte(at+1);if check then assert(r(address)==v,'case '..case..' global '..address..' expected '..v..' actual '..r(address))else w(address,v)end;at=at+1 end
 block(0x7fd000,768,'reservations');assert(at==base+stateBytes)
 if not check then
  for c=0,767 do w(0x7fd300+c,255);w(0x7fd600+c,255)end
  for i=0,95 do local e=s.g+o.e+i*o.enemy_size;local mask=math.floor(r(e+5)/16)
   if r(e+4)>0 then for m=0,(mask==0 and 0 or 3)do if mask==0 or math.floor(mask/2^m)%2==1 then local x=u(e)+(mask==0 and 0 or m%2==0 and -8 or 8);local y=u(e+2)+(mask==0 and 0 or m<2 and -8 or 8);if x>=0 and x<512 and y>=0 and y<384 then local c=math.floor(y/16)*32+math.floor(x/16);w(0x7fd300+c,x);w(0x7fd600+c,y)end end end end
  end
 end
end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(checked(function()frame=frame+1;assert(frame<16000,'pack fixture timeout '..case)end),emu.eventType.endFrame)
local function compare()
 if finished or not armed or emu.getState()['cpu.sp']~=retSp then return end
 transfer(4+(case-1)*stride+stateBytes+4,true);armed=false
 if case==count then finish('PASS '..count..' complete native pack updates match portable Game, member HP, rail masks, population and tile reservations; includes 384 real zombies')end
end
emu.addMemoryCallback(checked(function()
 if frame<240 or armed or finished then return end;case=case+1;assert(case<=count);local base=4+(case-1)*stride;transfer(base,false)
 for i=0,1 do w(s.test_pad0+i,data:byte(base+stateBytes+i+1));w(s.test_pad1+i,data:byte(base+stateBytes+2+i+1))end
 for _,name in ipairs({'pending_count','pending_head','pending_tail','flow_head','flow_tail','shot_cursor','effect_cursor','route_epoch'})do if s[name]then word(s[name],0)end end
 w(s.crowd_stale,0);w(s.grid_stale,1);word(s.route_dirty,1);word(s.collision_revision,(u(s.collision_revision)+1)%65536);w(s.flow_dirty,1);word(s.flow_targets,65535);word(s.flow_targets+2,65535)
 for i=0,767 do w(s.flow+i,255)end
 local n=0;for i=0,95 do if r(s.g+o.e+i*o.enemy_size+4)>0 then n=n+1 end end;w(s.render_alive,n)
 armed=true;local st=emu.getState();local sp=st['cpu.sp'];retSp=sp+2;local ret=st['cpu.k']*65536+(r(sp+1)+r(sp+2)*256+1)%65536
 if not hooks[ret]then hooks[ret]=true;emu.addMemoryCallback(checked(compare),emu.callbackType.exec,ret,ret,cpu)end
end),emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
