local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/flow-reference-symbols.lua');local cpu=emu.memType.cpu
local h=assert(io.open(root..'/build/flow-reference.bin','rb'));local data=h:read('*a');h:close()
local frame,case,armed=0,0,false;local resetActive,resetProof=false,false;local beforeGuard,afterGuard=0,0;local stride=8402
local function w(a,v)emu.write(a,v,cpu)end
local function done(message)local f=assert(io.open(root..'/build/flow-reference-result.txt','w'));f:write(message);f:close();emu.stop(message:sub(1,4)=='PASS' and 0 or 1)end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>=180 and not armed then w(s.flow_head,0);w(s.flow_head+1,0);w(s.flow_tail,1);w(s.flow_tail+1,0)end;if frame>1800 then done('FAIL flow fixture timeout')end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 if frame<180 or armed or v~=32 then return end
 case=case+1;local base=(case-1)*stride
 for i=0,3785 do w(s.g+i,data:byte(base+i+1))end
 for i=0,767 do w(s.flow+i,data:byte(base+3786+i+1))end
 for i=0,1535 do w(0x7f1800+i,data:byte(base+4554+i+1))end
 for i=0,1 do w(s.flow_head+i,data:byte(base+6090+i+1));w(s.flow_tail+i,data:byte(base+6092+i+1))end
 armed=true
end,emu.callbackType.write,s.flow_budget,s.flow_budget,cpu)
emu.addMemoryCallback(function(a,v)
 if v~=13 or not armed then return end
 local base=(case-1)*stride+6094
 local function check(a,i)local actual=emu.read(a,cpu);local expected=data:byte(base+i+1);if actual~=expected then done('FAIL case '..case..' offset '..i..' expected '..expected..' actual '..actual);return false end;return true end
 for i=0,767 do if not check(s.flow+i,i)then return end end
 for i=0,1535 do if not check(0x7f1800+i,768+i)then return end end
 for i=0,1 do if not check(s.flow_head+i,2304+i)or not check(s.flow_tail+i,2306+i)then return end end
 armed=false;if case==32 then if not resetProof then done('FAIL native flow clear was not exercised');return end;done('PASS exact 768-byte native clear with intact guards; 32 partial-BFS fixtures match every distance, queue byte, head and tail against portable rules')end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)

emu.addMemoryCallback(function()
 if resetProof then return end
 beforeGuard=emu.read(s.flow-1,cpu);afterGuard=emu.read(s.flow+768,cpu)
 for i=0,767 do w(s.flow+i,165)end;w(s.flow-1,18);w(s.flow+768,52);resetActive=true
end,emu.callbackType.exec,s.reset_entry,s.reset_entry,cpu)
emu.addMemoryCallback(function()
 if not resetActive then return end
 for i=0,767 do if emu.read(s.flow+i,cpu)~=255 then done('FAIL native clear at byte '..i);return end end
 if emu.read(s.flow-1,cpu)~=18 or emu.read(s.flow+768,cpu)~=52 then done('FAIL native clear crossed its array bounds');return end
 w(s.flow-1,beforeGuard);w(s.flow+768,afterGuard);resetActive=false;resetProof=true
end,emu.callbackType.exec,s.reset_done,s.reset_done,cpu)
