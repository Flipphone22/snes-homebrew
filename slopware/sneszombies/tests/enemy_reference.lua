local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local f=assert(io.open(root..'/build/enemy-reference.bin','rb'));local data=f:read('*a');f:close()
local case,armed,frame,fastSeen=0,false,0,false;local openSeen=false;local vectorSeen=false
local function done(message)
 local out=assert(io.open(root..'/build/enemy-reference-result.txt','w'));out:write(message..'\n');out:close();emu.stop(0)
end
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()
 frame=frame+1
 if frame>3200 then done('FAIL fixture timeout at case '..case)end
end,emu.eventType.endFrame)
emu.addMemoryCallback(function(address,value)
 if frame<180 then return end
 if value==13 and not armed then
  case=case+1;if s.crowd_stale then emu.write(s.crowd_stale,1,cpu)end;if s.route_dirty then emu.write(s.route_dirty,1,cpu);emu.write(s.route_dirty+1,0,cpu)end;if s.grid_stale then emu.write(s.grid_stale,1,cpu)end;if s.collision_revision then local v=emu.read(s.collision_revision,cpu)+emu.read(s.collision_revision+1,cpu)*256;emu.write(s.collision_revision,(v+1)%256,cpu);emu.write(s.collision_revision+1,math.floor((v+1)%65536/256),cpu)end;local base=(case-1)*(o.size*2+768)
  if s.shot_cursor then emu.write(s.shot_cursor,0,cpu);emu.write(s.shot_cursor+1,0,cpu)end
  if s.effect_cursor then emu.write(s.effect_cursor,0,cpu);emu.write(s.effect_cursor+1,0,cpu)end
  for i=0,o.size-1 do emu.write(s.g+i,data:byte(base+i+1),cpu)end
  for i=0,767 do emu.write(s.flow+i,data:byte(base+o.size+i+1),cpu)end
  if s.route_epoch and (case==16 or case==17) then local v=case==16 and 65535 or 0;emu.write(s.route_epoch,v%256,cpu);emu.write(s.route_epoch+1,math.floor(v/256),cpu)end
  if s.knockback_open and case>=25 then
   local revision=emu.read(s.collision_revision,cpu)+256*emu.read(s.collision_revision+1,cpu)
   local function word(a,v)emu.write(a,v%256,cpu);emu.write(a+1,math.floor(v/256),cpu)end
   for cell=(case>=41 and 264 or 0),(case>=41 and 264 or 767)do
    local row,col=math.floor(cell/32),cell%32;local stone,props,bit=0,0,1
    for dy=-1,1 do for dx=-1,1 do
     local outside=row+dy<0 or row+dy>=24 or col+dx<0 or col+dx>=32
     local kind=outside and 1 or emu.read(s.g+36+(row+dy)*32+col+dx,cpu)
     if kind==1 then stone=stone+bit;props=props+bit elseif kind==2 or kind==3 then props=props+bit end;bit=bit*2
    end end
    word(0x7f8000+cell*2,revision);word(0x7f8600+cell*2,stone);word(0x7f8c00+cell*2,props)
   end
  end
  armed=true
 elseif value==14 and armed then
  local base=(case-1)*(o.size*2+768)+o.size+768
  for i=0,o.size-1 do
   local expected=data:byte(base+i+1);local actual=emu.read(s.g+i,cpu)
   if actual~=expected then done('FAIL case '..case..' Game offset '..i..' expected '..expected..' actual '..actual);return end
  end
  armed=false
  if case==872 then
   if s.native_vector_accept and not vectorSeen then done('FAIL vector movement was not exercised')
   elseif s.knockback_open and not openSeen then done('FAIL cached empty-neighborhood knockback was not exercised')
   elseif not fastSeen then done('FAIL native actor loop did not execute from FastROM')
   else done('PASS 872 native enemy fixtures match every Game byte against portable rules; native actor loop executes from FastROM with DBR/D zero')end
  end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.addMemoryCallback(function()
 if frame<180 then return end
 local st=emu.getState()
 if st['cpu.k']~=math.floor(s.knockback_open/65536)+128 or st['cpu.dbr']~=0 or st['cpu.d']~=0 then done('FAIL native actor bank='..st['cpu.k']..' DBR='..st['cpu.dbr']..' D='..st['cpu.d']..' PC='..st['cpu.pc']..' case='..case)else fastSeen=true end
end,emu.callbackType.write,s.sim_ptr,s.sim_ptr,cpu)

if s.knockback_open then emu.addMemoryCallback(function()openSeen=true end,emu.callbackType.exec,s.knockback_open+0x800000,s.knockback_open+0x800000,cpu)end


if s.native_vector_accept then emu.addMemoryCallback(function()
 local state=emu.getState();assert(state['cpu.k']==139 and state['cpu.dbr']==0 and state['cpu.d']==0,'vector move bank');vectorSeen=true
end,emu.callbackType.exec,s.native_vector_accept+0x800000,s.native_vector_accept+0x800000,cpu)end

-- Inject stale, self, dead, distant and live blocker hints after rebuilding.
emu.addMemoryCallback(function()
 if frame<180 then return end
 for i=0,95 do local a=case%5==0 and 65535 or s.g+1740+((i+case%5-1)%96)*11;local b=s.g+1740+((i+17)%96)*11;emu.write(0x7fda00+i*2,a%256,cpu);emu.write(0x7fda01+i*2,math.floor(a/256),cpu);emu.write(0x7fdac0+i*2,b%256,cpu);emu.write(0x7fdac1+i*2,math.floor(b/256),cpu)end
end,emu.callbackType.exec,s.native_enemy_simulate+0x7e0000,s.native_enemy_simulate+0x7e0000,cpu)
