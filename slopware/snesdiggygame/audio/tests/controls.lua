-- Mesen 2 inputPolled/setInput API, documented in the emulator's bundled Lua API.
local out=os.getenv('DEEP_AUDIO_OUTPUT')
local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua')
local spc=dofile(out..'/spc-symbols.lua')
local capture=dofile(os.getenv('DEEP_AUDIO_TESTS')..'/capture_screen.lua')
local frame,start,readyCycle,portWrites=0,nil,nil,0
local activeVramWrites=0
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function s16(a)return sr(a)+256*sr(a+1)end
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portWrites=portWrites+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not start or frame-start<5 then return end
  local st=emu.getState()
  if not st['ppu.forcedBlank'] and st['ppu.scanline']>0 and st['ppu.scanline']<225 then activeVramWrites=activeVramWrites+1 end
end,emu.callbackType.write,0x2118,0x2119,emu.cpuType.cpu,emu.memType.cpu)
emu.addEventCallback(function()
  local input={a=false,b=false,x=false,y=false,l=false,r=false,select=false,start=false,up=false,down=false,left=false,right=false}
  if start then
    local e=frame-start
    if (e>=10 and e<=12) or (e>=280 and e<=282) then input.select=true end
    if (e>=20 and e<=22) or (e>=240 and e<=242) or (e>=300 and e<=302) then input.a=true end
    if e>=50 and e<=52 then input.select=true;input.right=true end
    if e>=100 and e<=131 then input.select=true;input.up=true end
    if e>=160 and e<=175 then input.select=true;input.down=true end
    if e>=200 and e<=202 then input.select=true;input.left=true end
    if e>=340 and e<=342 then input.x=true end
    if (e>=365 and e<=367) or (e>=450 and e<=452) then input.select=true;input.r=true end
    if e>=500 and e<=502 then input.a=true end
    if (e>=520 and e<=522) or (e>=600 and e<=602) then input.r=true end
    if (e>=540 and e<=542) or (e>=580 and e<=582) then input.select=true;input.a=true end
    if e>=560 and e<=562 then input.up=true end
    if (e>=620 and e<=622) or (e>=880 and e<=882) then input.l=true end
    if e>=800 and e<=802 then input.select=true;input.l=true end
    if e>=820 and e<=822 then input.select=true;input.b=true end
    if e>=840 and e<=842 then input.b=true end
    if e>=860 and e<=862 then input.select=true;input.x=true end
    if (e>=900 and e<=902) or (e>=1025 and e<=1027) then input.y=true end
    if e>=940 and e<=942 then input.start=true end
  end
  emu.setInput(input,0)
end,emu.eventType.inputPolled)
local function finish(ok,message)
  ports:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..message);f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portWrites..'}\n');f:close()
  capture(out..'/screen')
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if emu.read(sym.debug+5,emu.memType.cpu)==1 then start=frame end
    if frame>600 then finish(false,'boot timeout')end
    return
  end
  local ok,err=pcall(function()
    local e=frame-start
    if e==40 then assert(sr(spc.context_song)==1,'Select tap did not select devhell1')end
    if e==80 then assert(s16(spc.depth_row)==600 and sr(spc.depth_state)>0,'Select+Right did not enter deep depth')end
    if e==145 then assert(s16(spc.depth_row)==592,'held ascent did not advance eight rows: '..s16(spc.depth_row))end
    if e==190 then assert(s16(spc.depth_row)==596,'held descent did not advance four rows')end
    if e==220 then assert(s16(spc.depth_row)==0,'Select+Left did not request surface')end
    if e==260 then assert(sr(spc.context_song)==1 and sr(spc.depth_state)==0,'depth chord changed song selection or direct play did not cancel depth')end
    if e==320 then assert(sr(spc.context_song)==2,'second Select tap did not select 7basement')end
    if e==360 then
      for s=0,5 do assert(emu.read(s*16,emu.memType.spcDspRegisters)==0 and emu.read(s*16+1,emu.memType.spcDspRegisters)==0,'X did not stop music')end
    end
    assert(sr(spc.errors)==0 and emu.read(sym.audio_timeouts,emu.memType.cpu)==0,'controller command failed')
    if e==400 then assert(emu.read(sym.debug+9,emu.memType.cpu)==1 and sr(spc.mute)==0,'Select+R did not open status without muting')end
    if e==430 then
      assert(emu.read(sym.audio_queries,emu.memType.cpu)>=12,'status chord did not start queries')
      capture(out..'/status-screen')
    end
    if e==480 then
      assert(emu.read(sym.debug+9,emu.memType.cpu)==0 and emu.getState()['spc.outputReg[3]']==1,'status chord did not restore normal ports')
    end
    if e==530 then assert(sr(spc.mute)==1,'slot mute control')end
    if e==550 then assert(sr(spc.mute)==62,'solo selected slot')end
    if e==570 then assert(sr(spc.mute)==61,'solo did not follow slot selection')end
    if e==590 then assert(sr(spc.mute)==1,'solo did not restore prior mutes')end
    if e==610 then assert(sr(spc.mute)==3,'mute after solo')end
    if e==640 or e==790 then assert(sr(spc.machine_flags)==1 and sr(spc.sfx_id+1)==8,'held drill was not refreshed')end
    if e==810 then assert(sr(spc.machine_flags)==3 and sr(spc.sfx_id+1)==9,'jet chord did not preserve drill state')end
    if e==845 then assert(sr(spc.priority+6)==50,'priority chord did not change trigger priority')end
    if e==875 then assert(sr(spc.machine_scene)==1 and sr(spc.machine_flags)==0 and sr(spc.music)==2,'scene chord did not reset machine without stopping music')end
    if e==890 then assert(sr(spc.machine_flags)==0,'drill started outside world')end
    if e==915 then assert(sr(spc.music)==0 and sr(spc.machine_flags)==0,'stop-all button')end
    if e==1020 then assert(emu.read(sym.debug+4,emu.memType.cpu)==0x55,'interactive self-test did not visibly pass')end
    if e==1040 then
      assert(activeVramWrites==0,'controls caused active-picture VRAM writes: '..activeVramWrites)
      for i=1,4 do assert(emu.read((0x7800+20*32+i)*2,emu.memType.snesVideoRam)==string.byte('PASS',i),'visible self-test PASS text')end
      finish(true,'interactive song selection and depth controls')
    end
  end)
  if not ok then finish(false,tostring(err))end
end,emu.eventType.endFrame)
