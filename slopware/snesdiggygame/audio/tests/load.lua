local out=os.getenv('DEEP_AUDIO_OUTPUT');local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua');local spc=dofile(out..'/spc-symbols.lua')
local capture=dofile(os.getenv('DEEP_AUDIO_TESTS')..'/capture_screen.lua')
local function r(a)return emu.read(a,emu.memType.cpu)end
local function w(a,v)emu.write(a,v,emu.memType.cpu)end
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r16(a)return r(a)+256*r(a+1)end
local function s16(a)return sr(a)+256*sr(a+1)end
local frame,start,readyCycle=0,nil,nil
local portsCount,baseCount,activeVramWrites=0,0,0
local firstBase,lastBase,busyAt,busyMode,err,pausedBase,pausedServices
local busyMax,busyCount,dmaCount,serviceCount={0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}
local servicesBefore,queriesBefore,expiredBefore,checksumBefore
local drainAt,maxDrain,drainCount=nil,0,0
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'mailbox busy');w(sym.debug+1,op);w(sym.debug+2,a or 0);w(sym.debug+3,b or 0);w(sym.debug,1)
end
local function check(fn)local ok,msg=pcall(fn);if not ok and not err then err=tostring(msg)end end
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portsCount=portsCount+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local now=emu.getState()['spc.cycle'];firstBase=firstBase or now;lastBase=now;baseCount=baseCount+1
end,emu.callbackType.write,spc.tick,spc.tick,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  local now=emu.getState()['spc.cycle']
  if v==1 and sr(spc.depth_state)==3 then drainAt=now
  elseif v==0 and drainAt then maxDrain=math.max(maxDrain,now-drainAt);drainCount=drainCount+1;drainAt=nil end
end,emu.callbackType.write,spc.native_fade_busy,spc.native_fade_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if not start then return end
  local now=emu.getState().masterClock
  if v==1 then busyAt=now;busyMode=r(sym.host_load_mode)+1
  elseif busyAt then
    busyMax[busyMode]=math.max(busyMax[busyMode],now-busyAt);busyCount[busyMode]=busyCount[busyMode]+1;busyAt=nil
  end
end,emu.callbackType.write,sym.host_load_busy,sym.host_load_busy,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function(a,v)
  if not start or v~=2 then return end
  check(function()
    local mode=r(sym.host_load_mode);local n=r16(0x4315)
    assert(mode==2 or mode==3,'DMA outside load preset')
    assert(r(0x4310)==0 and r(0x4311)==0x80 and r(0x4314)==2 and r16(0x4312)==0x8000,'DMA source/mode')
    assert(n==(mode==2 and 8192 or 32768),'wrong DMA length')
    dmaCount[mode+1]=dmaCount[mode+1]+1
  end)
end,emu.callbackType.write,0x420b,0x420b,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if start then local i=r(sym.host_load_mode)+1;serviceCount[i]=serviceCount[i]+1 end
end,emu.callbackType.write,sym.host_service_calls,sym.host_service_calls,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not start or frame-start<5 then return end
  local st=emu.getState()
  if not st['ppu.forcedBlank'] and st['ppu.scanline']>0 and st['ppu.scanline']<225 then activeVramWrites=activeVramWrites+1 end
end,emu.callbackType.write,0x2118,0x2119,emu.cpuType.cpu,emu.memType.cpu)
emu.addEventCallback(function()
  local input={a=false,b=false,x=false,y=false,l=false,r=false,select=false,start=false,up=false,down=false,left=false,right=false}
  if start then
    local e=frame-start
    if (e>=90 and e<=99) or (e>=180 and e<=189) or (e>=270 and e<=279) or (e>=1070 and e<=1079) then input.select=true;input.start=true end
    if (e>=440 and e<=451) or (e>=820 and e<=831) then input.select=true;input.r=true end
    if e>=850 and e<=861 then input.start=true end
  end
  emu.setInput(input,0)
end,emu.eventType.inputPolled)
local function finish(ok,msg)
  ports:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..msg);f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portsCount..'}\n');f:close()
  f=assert(io.open(out..'/load-state.json','w'))
  f:write('{"busy_max_master_cycles":['..table.concat(busyMax,',')..'],"busy_counts":['..table.concat(busyCount,',')..'],"dma_counts":['..table.concat(dmaCount,',')..'],"service_counts":['..table.concat(serviceCount,',')..'],"active_vram_writes":'..activeVramWrites..',"base_count":'..baseCount..',"base_half_cycles":'..((lastBase or 0)-(firstBase or 0))..',"max_pending":'..s16(spc.max_pending_ticks)..',"max_elapsed":'..sr(spc.max_elapsed)..',"max_drain_half_cycles":'..maxDrain..',"drain_count":'..drainCount..'}\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.debug+5)==1 then
      start=frame;cmd(10,1)
      for a=0x7e3ff0,0x7e3fff do w(a,0xa5)end
      for a=0x7ec000,0x7ec00f do w(a,0x5a)end
    end
    if frame>600 then finish(false,'boot timeout')end;return
  end
  local ok,msg=pcall(function()
    assert(not err,err);local e=frame-start
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'SPC stack guard')end
    for a=0x7e3ff0,0x7e3fff do assert(r(a)==0xa5,'DMA underflow guard')end
    for a=0x7ec000,0x7ec00f do assert(r(a)==0x5a,'DMA overflow guard')end
    if e==30 then cmd(13,41,1)end
    if e==125 then assert(r(sym.host_load_mode)==1 and r16(sym.host_load_cpu_iterations)==64 and r16(sym.host_load_dma_bytes)==0,'CPU load chord');checksumBefore=r16(sym.host_load_checksum)end
    if e==170 then assert(r16(sym.host_load_checksum)~=checksumBefore,'CPU loop optimized away')end
    if e==230 then assert(r(sym.host_load_mode)==2 and r16(sym.host_load_dma_bytes)==8192 and r(sym.host_service_stride)==4,'medium load chord')end
    if e==330 then assert(r(sym.host_load_mode)==3 and r16(sym.host_load_dma_bytes)==32768 and r(sym.host_service_stride)==16,'heavy load chord')end
    if e==360 then
      assert(busyCount[2]>20 and busyCount[3]>20 and busyCount[4]>10,'load did not execute repeatedly')
      assert(busyMax[2]>0 and busyMax[3]>busyMax[2] and busyMax[4]>busyMax[3],'load presets did not increase actual CPU occupation')
      assert(dmaCount[3]>20 and dmaCount[4]>10,'DMA did not execute')
      for i=0,32767 do assert(r(0x7e4000+i)==r(0x028000+i),'DMA data mismatch at '..i)end
      assert(sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'load replaced native music with fixture')
    end
    if e==380 then cmd(5,0,50)end
    if e==430 then assert(sr(spc.sfx_started)>0,'SFX under heavy load');queriesBefore=r(sym.audio_queries)end
    if e==500 then assert(r(sym.debug+9)==1 and (r(sym.audio_queries)-queriesBefore)%256>=1,'live status under heavy load');cmd(15,3)end
    if e==600 then
      assert(sr(spc.machine_flags)==3,'machine under delayed service');expiredBefore=sr(spc.machine_expirations)
      w(sym.debug+8,1);pausedBase=baseCount;pausedServices=r16(sym.host_service_calls)
      capture(out..'/heavy-load-screen')
    end
    if e==620 then cmd(13,88,2)end -- queued row 600 while host service is paused
    if e==750 then
      assert(baseCount-pausedBase>600 and r16(sym.host_service_calls)==pausedServices,'SPC did not run independently of host service')
      assert(sr(spc.machine_expirations)==expiredBefore+1 and sr(spc.machine_flags)==0,'watchdog under CPU/DMA load')
      assert(s16(spc.depth_row)==297,'paused host unexpectedly delivered queued target');w(sym.debug+8,0)
    end
    if e==840 then
      assert(s16(spc.depth_row)==600,'queued target not delivered after load pause')
      assert(r(sym.debug+4)==0,'load chord triggered self-test')
    end
    if e==1060 then
      assert(r(sym.host_load_mode)==3 and r(sym.debug+4)==0x55,'self-test failed under heavy load')
      capture(out..'/heavy-selftest-screen')
    end
    if e==1120 then
      assert(r(sym.host_load_mode)==0 and r16(sym.host_load_cpu_iterations)==0 and r16(sym.host_load_dma_bytes)==0,'load chord did not return to off')
      assert(serviceCount[4]<busyCount[4]/4,'heavy load did not reduce host service frequency')
    end
    if e==1170 then cmd(4)end
    if e==1200 then
      assert(r(sym.audio_ready)==1 and r(sym.audio_timeouts)==0 and r(sym.audio_overflow)==0 and sr(spc.errors)==0,'load transport errors')
      assert(math.abs((baseCount-1)-(lastBase-firstBase)/8000)<1,'load lost SPC timer ticks')
      assert(s16(spc.max_pending_ticks)<=16 and sr(spc.max_elapsed)<12,'load SPC timing budget')
      assert(drainCount>=60,'load test did not exercise the complete music drain')
      assert(activeVramWrites==0,'load caused active-picture VRAM writes: '..activeVramWrites)
      capture(out..'/load-off-screen');finish(true,'host CPU DMA load delayed service and autonomous audio')
    end
  end)
  if not ok then finish(false,tostring(msg))end
end,emu.eventType.endFrame)
