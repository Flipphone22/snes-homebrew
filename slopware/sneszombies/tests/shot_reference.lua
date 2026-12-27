local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/shot-reference-symbols.lua');local cpu=emu.memType.cpu
local h=assert(io.open(root..'/build/shot-reference.bin','rb'));local data=h:read('*a');h:close();local frame,case,armed=0,0,false;local stride=7580
local function finish(msg)local f=assert(io.open(root..'/build/shot-reference-result.txt','w'));f:write(msg);f:close();emu.stop(msg:sub(1,4)=='PASS' and 0 or 1)end
local function w(a,v)emu.write(a,v,cpu)end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160,y=frame>=180},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>=180 then w(s.g+1675,0)end;if frame>6000 then finish('FAIL shot timeout '..case)end end,emu.eventType.endFrame)
local function inject()
 if frame<180 or armed then return end
 case=case+1;if s.devil_source then w(s.devil_source,(case-1)%96)end;local base=(case-1)*stride
 if s.shot_cursor then emu.write(s.shot_cursor,0,cpu);emu.write(s.shot_cursor+1,0,cpu)end
 for i=0,3785 do w(s.g+i,data:byte(base+i+1))end
 for i=0,1 do w(s.shot_x+i,data:byte(base+3786+i+1));w(s.shot_y+i,data:byte(base+3788+i+1))end
 w(s.shot_dir,data:byte(base+3791));w(s.shot_kind,data:byte(base+3792));w(s.shot_owner,data:byte(base+3793));armed=true
end
local function check()
 if not armed then return end
 local base=(case-1)*stride+3793
 for i=0,3785 do local actual=emu.read(s.g+i,cpu);local expected=data:byte(base+i+1);if actual~=expected then finish('FAIL shot '..case..' byte '..i..' actual '..actual..' expected '..expected);return end end
 local result=emu.getState()['cpu.a']%256;if result~=data:byte(base+3787)then finish('FAIL shot return '..case);return end
 armed=false;if case==192 then finish('PASS 192 allocations match every Game byte and return value: all projectile kinds, vectors, upgrades, pool exhaustion and rail-mask clearing')end
end
for _,bank in ipairs({0x800000,0x7e0000})do emu.addMemoryCallback(inject,emu.callbackType.exec,s.native_shot+bank,s.native_shot+bank,cpu);emu.addMemoryCallback(check,emu.callbackType.exec,s.native_shot+bank+4,s.native_shot+bank+4,cpu)end
