local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/multicart/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local h=assert(io.open(root..'/build/laundry-native.bin','rb'));local data=h:read('*a');h:close()
local count=data:byte(1)+256*data:byte(2)+65536*data:byte(3)+16777216*data:byte(4)
local stride=2*(o.size+5)+4;assert(#data==4+count*stride)
local frame,case,armed,finished=0,0,false,false;local hooks={};local returnSp=0
local startsChecked,startActive,startSp=0,false,0;local startHooks={}
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function u(a)return r(a)+256*r(a+1)end
local function finish(message)
 if finished then return end;finished=true
 local f=assert(io.open(root..'/build/multicart/laundry-native-result.txt','w'));f:write(message..'\n');f:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)
end
local function globals(base,check)
 local addresses={s.round_elapsed,s.round_elapsed+1,s.run_round,s.shake_ticks,s.devil_source}
 for i,a in ipairs(addresses)do local v=data:byte(base+i);if check then assert(r(a)==v,'case '..case..' external '..i..' expected '..v..' actual '..r(a))else w(a,v)end end
end
local function checked(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish('FAIL '..tostring(err))end end end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()local n=frame-120;emu.setInput({a=frame>=20 and frame<25,start=n>=0 and n<65 and n%20<5},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(checked(function()frame=frame+1;assert(frame<16000,'fixture timeout at '..case);if frame>=220 and frame<260 then assert(startsChecked==4,'four actual difficulty starts were not exercised');for i=0,95 do assert(r(s.g+o.e+i*o.enemy_size+o.e_type)==0,'devil in actual opening round after a higher-difficulty start')end end end),emu.eventType.endFrame)
emu.addMemoryCallback(checked(function()
 assert(startsChecked<4,'unexpected start');w(s.g+o.settings+o.s_difficulty,startsChecked);w(s.run_round,200);word(s.round_elapsed,60000);w(s.shake_ticks,255);w(s.devil_source,99)
 local sp=emu.getState()['cpu.sp'];startSp=sp+2;startActive=true;local ret=0x7e0000+(r(sp+1)+r(sp+2)*256+1)%65536
 if not startHooks[ret]then startHooks[ret]=true;emu.addMemoryCallback(checked(function()
  if not startActive or emu.getState()['cpu.sp']~=startSp then return end
  assert(r(s.run_round)==0 and u(s.round_elapsed)==0 and r(s.shake_ticks)==0 and r(s.devil_source)==255,'new run retained an old devil-unlock or timer state')
  assert(r(s.g+o.wave)==({0,9,19,34})[startsChecked+1],'difficulty start did not run');startsChecked=startsChecked+1;startActive=false
  if startsChecked<4 then w(s.g+o.scene,0);w(s.g+o.dirty,1)end
 end),emu.callbackType.exec,ret,ret,cpu)end
end),emu.callbackType.exec,s.game_start_impl+0x7e0000,s.game_start_impl+0x7e0000,cpu)
local function compare()
 if not armed then return end
 if emu.getState()['cpu.sp']~=returnSp then return end
 local base=4+(case-1)*stride+o.size+9
 for i=0,o.size-1 do local expected=data:byte(base+i+1);assert(r(s.g+i)==expected,'case '..case..' Game byte '..i..' expected '..expected..' actual '..r(s.g+i))end
 globals(base+o.size,true);armed=false
 if case==count then finish('PASS '..count..' actual dual-ROM updates match portable rules byte for byte: first five run rounds at all four difficulties; 18-map entrances; timed/threshold rounds; crowd-blocked props; bouncing/settling grenades; capped rockets; explosion shake; scaled contact; 360-degree launch and fixed trajectories; devil friendly fire; round-scaled recoil')end
end
emu.addMemoryCallback(checked(function()
 if frame<260 or armed or finished then return end
 assert(startsChecked==4,'actual saved-difficulty starts missing')
 case=case+1;assert(case<=count);local base=4+(case-1)*stride
 for i=0,o.size-1 do w(s.g+i,data:byte(base+i+1))end
 globals(base+o.size,false)
 -- LTO splits menu_pad; resolve its halves explicitly in the generated symbols.
 for i=0,1 do w(s.test_pad0+i,data:byte(base+o.size+5+i+1));w(s.test_pad1+i,data:byte(base+o.size+7+i+1))end
 for _,name in ipairs({'pending_count','pending_head','pending_tail','flow_head','flow_tail','shot_cursor','effect_cursor','route_epoch'})do if s[name]then word(s[name],0)end end
 w(s.crowd_stale,1);w(s.grid_stale,1);w(s.flow_dirty,1);word(s.route_dirty,1);word(s.collision_revision,(u(s.collision_revision)+1)%65536)
 local alive=0;for i=0,95 do if r(s.g+o.e+i*o.enemy_size+o.e_hp)>0 then alive=alive+1 end end;w(s.render_alive,alive)
 for i=0,767 do w(s.flow+i,255)end
 armed=true
 local state=emu.getState();local sp=state['cpu.sp'];returnSp=sp+2;local ret=0x7e0000+(r(sp+1)+r(sp+2)*256+1)%65536
 if not hooks[ret]then hooks[ret]=true;emu.addMemoryCallback(checked(compare),emu.callbackType.exec,ret,ret,cpu)end
end),emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
