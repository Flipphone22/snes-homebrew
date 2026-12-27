local root=os.getenv('SNES_ZOMBIES_ROOT');local out=os.getenv('SNES_HORDE_OUT')
local s=dofile(out..'/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local frame,stage,presents,finished=0,0,0,false
local records={};local maxMembers,maxVisible=0,0;local pendingSetup=false
local function finish(message)
 if finished then return end;finished=true
 local f=assert(io.open(out..'/result.txt','w'));f:write(table.concat(records,'\n')..'\n'..message..'\n');f:close()
 emu.stop(message:sub(1,4)=='PASS'and 0 or 1)
end
local function checked(fn)return function(...)local ok,err=pcall(fn,...);if not ok then finish('FAIL '..tostring(err))end end end
local function setup()
 local defaults={};for i=0,14 do defaults[i]=r(s.default_settings+i)end
 for i=0,o.size-1 do w(s.g+i,0)end
 for i=0,14 do w(s.g+o.settings+i,defaults[i])end
 w(s.g+o.scene,1);w(s.g+o.mode,0);w(s.g+o.wave,100);w(s.g+o.intermission,250)
 word(s.g+o.remaining,2000);word(s.g+o.combo,1);word(s.g+o.peak,1);word(s.g+14,123)
 local p=s.g+o.p;word(p+o.p_x,256);word(p+o.p_y,192);w(p+o.p_hp,100);w(p+o.p_inv,255)
 word(s.g+o.camera_x,128);word(s.g+o.camera_y,104);w(s.g+o.dirty,1)
 for i=0,95 do
  local e=s.g+o.e+i*o.enemy_size;word(e,32+i%10*32);word(e+2,32+math.floor(i/10)*32)
  w(e+4,200);w(e+5,240);w(e+9,255)
  for m=0,3 do w(0x7f6400+i*4+m,200)end
 end
 if stage==2 then
  -- One missing body must never be rendered as an intact four-body sprite.
  local e=s.g+o.e+44*o.enemy_size;w(e+5,224);w(0x7f6400+44*4,0)
 end
 w(s.pack_entities,96);word(s.population_alive,stage==2 and 383 or 384);w(s.pack_cursor,0)
 w(s.pack_hit_member,255);w(s.pack_defer_split,0);w(s.crowd_stale,1);w(s.grid_stale,1)
 for _,name in ipairs({'pending_count','pending_head','pending_tail','flow_head','flow_tail','route_epoch','shot_cursor','effect_cursor'})do if s[name]then word(s[name],0)end end
 for i=0,767 do w(s.flow+i,255)end;word(s.flow_targets,65535);word(s.flow_targets+2,65535)
 word(s.collision_revision,(u(s.collision_revision)+1)%65536);word(s.route_dirty,1)
 for i=0,31 do w(0x7f2a00+i,1)end
 w(s.render_alive,96);presents=0;maxMembers=0;maxVisible=0
end
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addMemoryCallback(checked(function()
 if frame<240 or finished then return end
 if stage==0 then stage=1;setup()elseif pendingSetup then stage=2;setup();pendingSetup=false end
 w(s.g+o.p+o.p_inv,255);w(s.g+o.intermission,250)
 for i=0,95 do w(s.g+o.e+i*o.enemy_size+9,255)end
end),emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
local function inspect()
 if stage==0 or finished or pendingSetup then return end
 local full,small,visible=0,0,0
 for i=0,r(s.sprites)-1 do
  local high=math.floor(r(s.oam+512+math.floor(i/4))/2^((i%4)*2))%4
  local tile=r(s.oam+i*4+2)
  local x=r(s.oam+i*4);if high%2==1 then x=x-256 end;local y=r(s.oam+i*4+1)
  if high>=2 and (tile==68 or tile==108)then
   full=full+1
   for m=0,3 do local px=x+(m%2)*16;local py=y+math.floor(m/2)*16;if px>=0 and px+16<=256 and py>=32 and py+16<=208 then visible=visible+1 end end
  else
   small=small+1;local pal=math.floor(r(s.oam+i*4+3)/2)%8
   if (pal==2 or pal==4)and(tile==72 or tile==74 or tile==104 or tile==106)and x>=0 and x+16<=256 and y>=32 and y+16<=208 then visible=visible+1 end
  end
 end
 local members=u(s.render_pack_members);assert(members>=full*4,'pack member accounting')
 assert(r(s.sprites)<=128,'OAM overflow');assert(full>0,'no intact pack sprites')
 if members>maxMembers then maxMembers=members end;if visible>maxVisible then maxVisible=visible end
 presents=presents+1
 if presents==12 then
  assert(u(s.population_alive)==(stage==2 and 383 or 384),'physical body count truncated')
  assert(maxVisible>96,'renderer never placed more than 96 complete bodies in the playfield: '..maxVisible)
  if stage==2 then
   -- Target pack is at world (160,160); an intact 32x32 sprite there is a ghost body.
   for i=0,r(s.sprites)-1 do
    local high=math.floor(r(s.oam+512+math.floor(i/4))/2^((i%4)*2))%4
    assert(not(high>=2 and r(s.oam+i*4)==16 and r(s.oam+i*4+1)==72),'dead member retained in intact sprite')
   end
  end
  records[#records+1]='PASS stage '..stage..' population='..u(s.population_alive)..' maximum submitted pack bodies='..maxMembers..' fully inside playfield='..maxVisible..' OAM='..r(s.sprites)
 end
end
local returns={}
emu.addMemoryCallback(checked(function()
 if stage==0 or pendingSetup or finished then return end
 local st=emu.getState();local sp=st['cpu.sp'];local ret=st['cpu.k']*65536+(u(sp+1)+1)%65536
 if not returns[ret]then
  local target=sp+2;returns[ret]=true
  emu.addMemoryCallback(checked(function()if emu.getState()['cpu.sp']==target then inspect()end end),emu.callbackType.exec,ret,ret,cpu)
 end
end),emu.callbackType.exec,s.native_pack_draw+0x800000,s.native_pack_draw+0x800000,cpu)
emu.addEventCallback(checked(function()
 frame=frame+1;assert(frame<3000,'horde presentation timeout')
 if presents>=12 then
  local f=assert(io.open(out..'/horde-'..stage..'.png','wb'));f:write(emu.takeScreenshot());f:close()
  if stage==2 then finish('PASS 384-body presentation, more than 96 complete bodies inside the playfield, OAM bounds and wounded-pack rendering')
  else presents=0;pendingSetup=true end
 end
end),emu.eventType.endFrame)
