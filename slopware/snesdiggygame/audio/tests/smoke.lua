local out=os.getenv('DEEP_AUDIO_OUTPUT')
local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua')
local spc=dofile(out..'/spc-symbols.lua')
local cpu=emu.memType.cpu
local frame=0
local wallFrame=0
local report={}
local function r(a)
  -- Mesen's side-effect-free CPU debug peek does not read APU port latches.
  -- Observe explicit SPC output latches; host C still uses real CPU reads.
  if a>=0x2140 and a<=0x2143 then return emu.getState()['spc.outputReg['..(a-0x2140)..']']end
  return emu.read(a,cpu)
end
local function w(a,v)emu.write(a,v,cpu)end
local function check(ok,s)
  if not ok then error(s) end
  report[#report+1]='PASS '..s
end
local function finish(ok,s)
  report[#report+1]=(ok and 'PASS ' or 'FAIL ')..s
  local f=assert(io.open(out..'/result.txt','w'))
  f:write('run='..run..'\n'..table.concat(report,'\n'));f:close()
  emu.stop(ok and 0 or 1)
end
local function cmd(op,a,b)
  if r(sym.debug)~=0 then error('mailbox still busy')end
  w(sym.debug+1,op);w(sym.debug+2,a or 0);w(sym.debug+3,b or 0);w(sym.debug,1)
end
local function env(v)return emu.getState()['spc.dsp.voices['..v..'].envVolume'] or -1 end
local tick,ack,totalTicks,lastTick=0,0,0,nil
local minimumStack=255
local startCycle
emu.addEventCallback(function()
  local ok,err=pcall(function()
    wallFrame=wallFrame+1
    if frame==119 and r(sym.debug+5)~=1 then
      if wallFrame>=900 then error('bounded boot deadline exceeded')end
      return
    end
    frame=frame+1
    if frame>=120 then
      if frame==120 then startCycle=emu.getState()['spc.cycle']end
      local now=r(0x2142)
      if lastTick then totalTicks=totalTicks+(now-lastTick)%256 end
      lastTick=now
      for a=0xf600,0xf61f do
        if emu.read(a,emu.memType.spcRam)~=0xa5 then error('stack guard corrupted at '..a)end
      end
      minimumStack=math.min(minimumStack,emu.getState()['spc.sp'])
    end
    if frame==120 then
      local f=assert(io.open(out..'/hardware.txt','w'))
      for k,v in pairs(emu.getState())do f:write(k..'='..tostring(v)..'\n')end
      for k,v in pairs(emu.memType)do f:write('memType.'..k..'='..tostring(v)..'\n')end
      f:close()
      check(r(sym.debug+5)==1 and r(sym.audio_ready)==1,'IPL upload across ROM banks and ready')
      check(r(0x2143)==1,'protocol version')
      tick=r(0x2142);ack=r(0x2140);cmd(2)
    elseif frame==150 then
      check(r(0x2142)~=tick,'autonomous changing heartbeat')
      check(r(0x2140)~=ack and r(sym.audio_completed)>0,'command consumed and ACK observed')
      for v=0,5 do check(env(v)>0,'music slot '..v..' produces DSP envelope')end
      cmd(5,2,10);ack=r(0x2140)
    elseif frame==153 then
      check(env(6)>0,'SFX runs alongside music');cmd(5,2,10)
    elseif frame==156 then
      check(r(0x2140)~=ack and env(7)>0,'identical SFX command retriggers second voice')
      cmd(5,1,1)
    elseif frame==159 then
      check(r(sym.audio_status)==3,'lower priority contention rejected')
      cmd(6,1)
    elseif frame==180 then
      check(env(7)>0,'machine loop active');cmd(3)
    elseif frame==190 then
      check(env(0)==0 and env(7)>0,'stop music preserves loop');cmd(6,0)
    elseif frame==200 then
      check(env(7)==0,'loop stop');cmd(6,2)
    elseif frame==210 then
      check(env(7)>0,'loop resume');cmd(4)
    elseif frame==220 then
      check(env(0)==0 and env(6)==0 and env(7)==0,'stop all silences music and SFX')
      cmd(2)
    elseif frame==230 then
      w(sym.debug+8,1);tick=r(0x2142)
    elseif frame==260 then
      check(r(0x2142)~=tick and env(0)>0,'SPC music advances during delayed CPU servicing')
      w(sym.debug+8,0);w(sym.debug,3)
    elseif frame==285 then
      check(r(sym.audio_overflow)==4,'bounded queue saturation rejects four excess commands')
      check(r(sym.audio_queued)==0,'queue drains');cmd(255)
    elseif frame==295 then
      check(r(sym.audio_status)==1,'unsupported opcode reports error');cmd(1)
    elseif frame==305 then
      check(r(sym.audio_status)==0 and r(sym.audio_timeouts)==0,'valid command recovers after command error')
      w(sym.audio_fault_ack,128);cmd(1)
    elseif frame==345 then
      check(r(sym.audio_timeouts)==1 and r(sym.audio_ready)==0,'lost ACK yields bounded host timeout')
      check(env(0)>0,'music survives host ACK timeout')
      w(sym.audio_fault_ack,0);w(sym.debug,2)
    elseif frame==350 then
      check(r(sym.audio_ready)==1 and r(sym.debug+7)==1,'late ACK recovery without reboot or replay')
      cmd(1)
    elseif frame>=354 and frame<=870 and frame%2==0 then
      cmd(1)
    elseif frame==880 then
      check(r(sym.audio_timeouts)==1 and r(sym.audio_ready)==1,'commands survive token wrap')
      local elapsedCycles=emu.getState()['spc.cycle']-startCycle
      local expected=math.floor(elapsedCycles/8000+0.5)
      check(math.abs(totalTicks-expected)<=2,'timer ticks '..totalTicks..' match SPC cycles '..elapsedCycles..' expected '..expected)
      check(true,'software stack guard intact throughout suite')
      local elapsed=emu.read(spc.max_elapsed,emu.memType.spcRam)
      check(elapsed<=2,'maximum unserviced timer ticks '..elapsed)
      check(minimumStack>=0x80,'SPC hardware stack stays within reservation: '..minimumStack)
      local f=assert(io.open(out..'/screen.png','wb'));f:write(emu.takeScreenshot());f:close()
      finish(true,'standalone diagnostic smoke suite')
    end
    if frame>1000 then error('bounded frame timeout')end
  end)
  if not ok then finish(false,tostring(err))end
end,emu.eventType.endFrame)
