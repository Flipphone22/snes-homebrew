local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/native-trial-symbols.lua');local cpu=emu.memType.cpu
local active=false;local control,hdma=0,0;local calls,restored,minSoft,minHard=0,0,0x1800,0x1fff;local saved,entrySp={},0
local function r(a)return emu.read(a,cpu)end
local function u(a)return r(a)+r(a+1)*256 end
local function fail(msg)local f=assert(io.open(root..'/build/native-contract-proof.json','w'));f:write('FAIL '..msg);f:close();emu.stop(1)end
local function check(ok,msg)if not ok then fail(msg);error(msg)end end
emu.addMemoryCallback(function(a,v)if active then fail('native C wrote interrupt control')end;control=v end,emu.callbackType.write,0x4200,0x4200,cpu)
emu.addMemoryCallback(function(a,v)if active then fail('native C enabled HDMA')end;hdma=v end,emu.callbackType.write,0x420c,0x420c,cpu)
emu.addMemoryCallback(function()if active then fail('DMA during native C')end end,emu.callbackType.write,0x420b,0x420b,cpu)
emu.addMemoryCallback(function()if active then fail('NMI during native C')end end,emu.callbackType.exec,s.NMI,s.NMI,cpu)
emu.addMemoryCallback(function()if active then fail('PPU write during native C')end end,emu.callbackType.write,0x2100,0x2133,cpu)
emu.addMemoryCallback(function()
 for i=0,255 do saved[i]=r(i)end
end,emu.callbackType.exec,s.worker_native_worker_bridge,s.worker_native_worker_bridge,cpu)
emu.addMemoryCallback(function()
 active=true;calls=calls+1;local st=emu.getState();entrySp=st['cpu.sp'];minHard=math.min(minHard,entrySp)
 check(st['cpu.k']==0x8a and st['cpu.d']==0 and st['cpu.dbr']==0,'native entry bank/D/DBR')
 check(control==1 and hdma==0,'native entry interrupt/HDMA ownership')
 check(u(0x40)==0x1800,'native software stack entry '..u(0x40));check(entrySp>=0x1f00,'hardware stack entry')
end,emu.callbackType.exec,s.worker_c_begin,s.worker_c_begin,cpu)
emu.addMemoryCallback(function()
 if not active then return end
 local soft=u(0x40);minSoft=math.min(minSoft,soft);check(soft>=0x1624 and soft<=0x1800,'software stack escaped reservation '..soft)
end,emu.callbackType.write,0x41,0x41,cpu)
emu.addMemoryCallback(function()
 if not active then return end;local sp=emu.getState()['cpu.sp'];minHard=math.min(minHard,sp);check(sp>=0x1f00,'hardware stack escaped reservation '..sp)
end,emu.callbackType.write,0x1d00,0x1fff,cpu)
emu.addMemoryCallback(function()
 local st=emu.getState();check(active,'native return without entry');check(st['cpu.d']==0 and st['cpu.dbr']==0,'native return D/DBR');check(st['cpu.sp']==entrySp and u(0x40)==0x1800,'unbalanced native stacks');active=false
 local f=assert(io.open(root..'/build/native-contract-proof.json','w'));f:write('{"status":"passed","calls":'..calls..',"restored_dp":'..restored..',"minimum_software_stack":'..minSoft..',"minimum_hardware_stack":'..minHard..',"nmi_during_native_c":0,"dma_during_native_c":0}');f:close()
end,emu.callbackType.exec,s.worker_c_end,s.worker_c_end,cpu)
for _,bank in ipairs({0x800000,0x7e0000})do local at=s.native_enemy_simulate+bank+4
 emu.addMemoryCallback(function()
  for i=0,255 do check(saved[i]==r(i),'frontend direct page changed at '..i)end;restored=restored+1
 end,emu.callbackType.exec,at,at,cpu)
end

local debugFrame=0
emu.addEventCallback(function()
 debugFrame=debugFrame+1
 if debugFrame%60==0 then local st=emu.getState();local f=assert(io.open(root..'/build/native-debug.json','w'));f:write('{"frame":'..debugFrame..',"calls":'..calls..',"scene":'..r(s.g+20)..',"tick":'..u(s.g+4)..',"pc":'..st['cpu.pc']..',"k":'..st['cpu.k']..',"sp":'..st['cpu.sp']..',"control":'..control..'}');f:close()end
 if debugFrame==500 and calls==0 then fail('native entry never reached; see native-debug.json')end
end,emu.eventType.endFrame)
dofile(root..'/build/native-trial-base.lua')
