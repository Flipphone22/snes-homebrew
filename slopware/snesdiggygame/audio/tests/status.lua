local out=os.getenv('DEEP_AUDIO_OUTPUT');local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua');local spc=dofile(out..'/spc-symbols.lua')
local capture=dofile(os.getenv('DEEP_AUDIO_TESTS')..'/capture_screen.lua')
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r(a)return emu.read(a,emu.memType.cpu)end
local function w(a,v)emu.write(a,v,emu.memType.cpu)end
local function s16(a)return sr(a)+256*sr(a+1)end
local function port(p)return emu.getState()['spc.outputReg['..p..']']end
local frame,start,readyCycle,portWrites=0,nil,nil,0
local baseFirst,baseLast,baseCount=nil,nil,0
local savedTick,savedConsumed,queriesBefore,heldLo,heldHi
local activeVramWrites=0
local displayLog=assert(io.open(out..'/display.txt','w'))
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'mailbox busy');w(sym.debug+1,op);w(sym.debug+2,a or 0);w(sym.debug+3,b or 0);w(sym.debug,1)
end
local function reply(selector,index,lo,hi)
  assert(r(sym.audio_reply_selector)==selector and r(sym.audio_reply_index)==index,'wrong query identity')
  assert(r(sym.audio_reply_lo)==lo and r(sym.audio_reply_hi)==hi,'wrong query bytes')
end
local function screen(x,y,value)
  for i=1,#value do
    assert(emu.read((0x7800+y*32+x+i-1)*2,emu.memType.snesVideoRam)==string.byte(value,i),'missing VRAM text '..value..' at '..x..','..y)
  end
end
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portWrites=portWrites+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
-- A query intentionally holds output port 2. Count the real base clock in RAM.
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local now=emu.getState()['spc.cycle'];baseFirst=baseFirst or now;baseLast=now;baseCount=baseCount+1
end,emu.callbackType.write,spc.tick,spc.tick,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if not start or frame-start<300 or frame-start>=430 then return end
  local st=emu.getState()
  if not st['ppu.forcedBlank'] and st['ppu.scanline']>0 and st['ppu.scanline']<225 then
    activeVramWrites=activeVramWrites+1
    if activeVramWrites<=20 then displayLog:write('active-write frame='..(frame-start)..' line='..st['ppu.scanline']..' address='..a..'\n')end
  end
end,emu.callbackType.write,0x2118,0x2119,emu.cpuType.cpu,emu.memType.cpu)
local function finish(ok,msg)
  ports:close();displayLog:write('active_vram_writes='..activeVramWrites..'\n');displayLog:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..msg);f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portWrites..'}\n');f:close()
  f=assert(io.open(out..'/status-state.txt','w'));f:write('queries='..r(sym.audio_queries)..'\nexpected_errors='..sr(spc.errors)..'\nexpected_timeouts='..r(sym.audio_timeouts)..'\nbase_count='..baseCount..'\nbase_cycles='..((baseLast or 0)-(baseFirst or 0))..'\nmax_pending_ticks='..s16(spc.max_pending_ticks)..'\nmax_elapsed='..sr(spc.max_elapsed)..'\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.debug+5)==1 then start=frame;cmd(10,1)end
    if frame>600 then finish(false,'boot timeout')end;return
  end
  local ok,err=pcall(function()
    local e=frame-start
    if e==30 then cmd(13,41,1)end -- row 297
    if e==60 then cmd(14,0)end
    if e==70 then reply(0,0,1,2)end
    if e==75 then cmd(14,1)end
    if e==76 then w(sym.debug+8,1);savedTick=sr(spc.tick)end
    if e==80 then heldLo=port(2);heldHi=port(3);assert(heldLo==41 and heldHi==1,'SPC did not latch depth reply')end
    if e>80 and e<115 then assert(port(2)==heldLo and port(3)==heldHi,'heartbeat overwrote query reply')end
    if e==115 then assert(sr(spc.tick)~=savedTick,'query stopped SPC clock');w(sym.debug+8,0)end
    if e==120 then reply(1,0,41,1);cmd(14,5,0)end
    if e==140 then reply(5,0,1,64)end
    if e==150 then w(sym.audio_fault_ack,128);queriesBefore=r(sym.audio_queries);cmd(14,9)end
    if e==160 then savedConsumed=sr(spc.consumed);heldLo=port(2);heldHi=port(3)end
    if e==190 then
      assert(r(sym.audio_ready)==0 and r(sym.audio_timeouts)==1,'query ACK timeout not bounded')
      assert(port(2)==heldLo and port(3)==heldHi,'late query reply changed')
      w(sym.audio_fault_ack,0);w(sym.debug,2)
    end
    if e==195 then
      assert(r(sym.audio_ready)==1 and r(sym.audio_queries)==(queriesBefore+1)%256,'query recovery lost or duplicated reply')
      assert(sr(spc.consumed)==savedConsumed,'query recovery replayed command');reply(9,0,heldLo,heldHi)
    end
    if e==200 then cmd(1)end
    if e==210 then assert(port(3)==1 and (sr(spc.tick)-port(2))%256<=1,'normal command did not restore heartbeat/version')end
    if e==220 then cmd(14,255)end
    if e==230 then assert(r(sym.audio_status)==2,'invalid selector accepted');cmd(14,4,2)end
    if e==240 then assert(r(sym.audio_status)==2,'invalid context accepted');cmd(14,5,6)end
    if e==250 then assert(r(sym.audio_status)==2,'invalid slot accepted');cmd(14,8)end
    if e==260 then reply(8,0,15,3)end
    if e==280 then queriesBefore=r(sym.audio_queries);w(sym.debug+9,1)end
    if e==430 then
      assert((r(sym.audio_queries)-queriesBefore)%256>=30 and r(sym.audio_queued)<=1,'status page did not service bounded queries')
      assert(r(sym.audio_ready)==1 and r(sym.audio_status)==0 and sr(spc.errors)==3,'status page command failure')
      screen(1,3,'SLOT SONG GAIN WAIT');screen(1,10,'STATE PAIR BANKS  DEBT')
      screen(10,23,'0150');screen(22,23,'0150');screen(17,24,'0129')
      -- At progress 336 the authored bridge has already silenced slot 0.
      screen(6,4,'01');screen(11,4,'00');screen(12,11,'0F');screen(5,12,'03')
      capture(out..'/status-screen')
      local st=emu.getState();displayLog:write('capture line='..st['ppu.scanline']..' blank='..tostring(st['ppu.forcedBlank'])..' brightness='..st['ppu.screenBrightness']..'\n')
      assert(activeVramWrites==0,'live display wrote VRAM during active picture')
    end
    if e==440 then w(sym.debug+9,0)end
    if e==450 then assert(port(3)==1 and (sr(spc.tick)-port(2))%256<=1,'closing status page did not restore heartbeat')end
    if e==460 then cmd(4)end
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'stack guard')end
    if e==480 then
      assert(math.abs((baseCount-1)-(baseLast-baseFirst)/8000)<1,'queries lost timer ticks')
      assert(sr(spc.max_elapsed)<12 and s16(spc.max_pending_ticks)<=16,'query timing budget')
      finish(true,'latched status queries delayed ACK recovery and live display')
    end
  end)
  if not ok then finish(false,tostring(err))end
end,emu.eventType.endFrame)
