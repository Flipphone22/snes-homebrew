local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/async-symbols.lua');local cpu=emu.memType.cpu
local frame,forced,gameActive=0,true,false;local uploads,overlaps,completed,maxBytes=0,0,0,0;local frameBytes=0;local hooks={};local xlow,ylow=nil,nil;local scrollX,scrollY=0,0
local function r(a)return emu.read(a,cpu)end;local function u(a)return r(a)+r(a+1)*256 end
local function fail(msg)local f=assert(io.open(root..'/build/async-proof.json','w'));f:write('FAIL '..msg);f:close();emu.stop(1)end
local nmiActive,nmiWork=false,false;local savedChannel,savedRegisters={},{}
emu.addMemoryCallback(function()
 nmiActive=true;nmiWork=r(s.async_pending)~=0
 for i=0,6 do savedChannel[i]=r(0x4300+i)end
 for i=0,31 do savedRegisters[i]=r(i)end
end,emu.callbackType.exec,s.NMI,s.NMI,cpu)
emu.addMemoryCallback(function()
 if frame>=200 then
  if nmiWork and r(0x4212)<128 then fail('NMI upload completed outside VBlank');return end
  for i=0,6 do if savedChannel[i]~=r(0x4300+i)then fail('NMI changed DMA channel 0');return end end
  for i=0,31 do if savedRegisters[i]~=r(i)then fail('NMI changed compiler register '..i);return end end
 end
 nmiActive=false
end,emu.callbackType.exec,s.IRQ-1,s.IRQ-1,cpu)
emu.addMemoryCallback(function()if nmiActive then fail('NMI clobbered hardware arithmetic')end end,emu.callbackType.write,0x4202,0x4206,cpu)
emu.addMemoryCallback(function()if nmiActive then fail('NMI clobbered WRAM port setup')end end,emu.callbackType.write,0x2180,0x2183,cpu)
emu.addEventCallback(function()
 frame=frame+1;maxBytes=math.max(maxBytes,frameBytes);frameBytes=0
end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 forced=v>=128;if frame>=200 and not forced and r(0x4212)<128 then fail('display enable outside VBlank')end
end,emu.callbackType.write,0x2100,0x2100,cpu)
emu.addMemoryCallback(function(a,v)
 local base=v>=128 and 0x4370 or 0x4300;local port=r(base+1)
 if frame>=200 and (port==0x18 or port==4 or port==0x22)then
  if not forced and r(0x4212)<128 then fail('DMA outside VBlank channel '..(v>=128 and 7 or 0));return end
  if v>=128 then uploads=uploads+1;frameBytes=frameBytes+u(base+5);if gameActive then overlaps=overlaps+1 end end
 end
end,emu.callbackType.write,0x420b,0x420b,cpu)
emu.addMemoryCallback(function(a,v)
 if frame>=200 and not forced and r(0x4212)<128 then fail('scroll outside VBlank');return end
 if a==0x210d then if xlow==nil then xlow=v else scrollX=(xlow+v*256)%512;xlow=nil end
 else if ylow==nil then ylow=v else scrollY=(ylow+v*256)%512;ylow=nil end end
end,emu.callbackType.write,0x210d,0x210e,cpu)
emu.addMemoryCallback(function(a,v)
 if frame>=200 and v==0 then
  completed=completed+1
  assert(scrollX==u(s.display_camera_x)%512 and scrollY==(u(s.display_camera_y)-33)%512,'display scroll snapshot mismatch')
 end
end,emu.callbackType.write,s.async_pending,s.async_pending,cpu)
emu.addMemoryCallback(function()
 if frame<200 then return end;gameActive=true
 local sp=emu.getState()['cpu.sp'];local ret=0x7e0000+(r(sp+1)+r(sp+2)*256+1)%65536
 if not hooks[ret]then hooks[ret]=true;emu.addMemoryCallback(function()gameActive=false end,emu.callbackType.exec,ret,ret,cpu)end
end,emu.callbackType.exec,s.game_step_impl+0x7e0000,s.game_step_impl+0x7e0000,cpu)
-- The matched fixture stops at update 480. Capture proof immediately before its
-- completion callback can stop the emulator, on every completed update.
emu.addMemoryCallback(function(a,v)
 if frame>=200 and v==14 then
  local f=assert(io.open(root..'/build/async-proof.json','w'))
  f:write('{"uploads":'..uploads..',"uploads_during_simulation":'..overlaps..',"presentations":'..completed..',"max_dma_bytes_per_video_frame":'..maxBytes..'}');f:close()
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
dofile(root..'/build/async-base.lua')
