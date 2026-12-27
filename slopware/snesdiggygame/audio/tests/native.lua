local out=os.getenv('DEEP_AUDIO_OUTPUT')
local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua')
local spc=dofile(out..'/spc-symbols.lua')
local cpu=emu.memType.cpu
local frame=0
local tracks={}
for id in string.gmatch(os.getenv('DEEP_AUDIO_TRACKS') or '3,2,1,0','[^,]+')do tracks[#tracks+1]=tonumber(id)end
local trackIndex=1
local track=tracks[trackIndex]
local previous=-1
local observed={}
local observedGains={}
local trace=assert(io.open(out..'/native-trace.csv','w'))
trace:write('track,tick,voice,period,pitch,vol_l,vol_r,instrument,envelope,fade,frame,vib_speed,keyons,order,row,subtick,global_volume\n')
local slots=assert(io.open(out..'/slot-trace.csv','w'))
slots:write('track,tick,slot,owner,pitch,vol_l,vol_r,instrument,keyons,music_gain,mute\n')
local tracePrevious={}
local dspAddress=0
local hardwareKeyons={}
local function r(a)return emu.read(a,cpu)end
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function s16(a)return sr(a)+sr(a+1)*256 end
local function cmd(op,a,b)
  emu.write(sym.debug+1,op,cpu);emu.write(sym.debug+2,a or 0,cpu)
  emu.write(sym.debug+3,b or 0,cpu);emu.write(sym.debug,1,cpu)
end
local startFrame,firstCycle,firstTick,lastTick
local traceError
local busyStart,maxTickCycles,totalTickCycles,profileTicks,minSP=nil,0,0,0,255
local profiles={}
local stagePrevious,stageCycle,stageTotals=0,nil,{}
if os.getenv('DEEP_AUDIO_PROFILE_STAGES')=='1' then
emu.addMemoryCallback(function(a,value)
  local cycle=emu.getState()['spc.cycle']
  if stageCycle and stagePrevious>0 then
    stageTotals[stagePrevious]=(stageTotals[stagePrevious] or 0)+cycle-stageCycle
  end
  stagePrevious=value;stageCycle=cycle
end,emu.callbackType.write,spc.native_stage,spc.native_stage,emu.cpuType.spc,emu.memType.spcRam)
end
-- Observe actual SPC writes to DSP KON, independently of engine debug counters.
emu.addMemoryCallback(function(address,value)
  if address==0xf2 then dspAddress=value%128
  elseif startFrame and dspAddress==0x4c then
    local song=3-sr(spc.native_song)
    local counts=hardwareKeyons[song] or {}
    for v=0,5 do
      if math.floor(value/(2^v))%2==1 then counts[v]=((counts[v] or 0)+1)%256 end
    end
    hardwareKeyons[song]=counts
  end
end,emu.callbackType.write,0xf2,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(address)
  if startFrame then minSP=math.min(minSP,address-0x100)end
end,emu.callbackType.write,0x100,0x1ff,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,value)
  local s=emu.getState()
  if value==1 then busyStart=s['spc.cycle']
  elseif busyStart then
    local elapsed=s['spc.cycle']-busyStart
    maxTickCycles=math.max(maxTickCycles,elapsed);totalTickCycles=totalTickCycles+elapsed
    profileTicks=profileTicks+1;busyStart=nil
    local song=3-sr(spc.native_song)
    local p=profiles[song] or {max=0,total=0,count=0}
    if elapsed>p.max then p.max_tick=s16(spc.native_ticks);p.max_order=sr(spc.native_order);p.max_row=sr(spc.native_row)end
    p.max=math.max(p.max,elapsed);p.total=p.total+elapsed;p.count=p.count+1;profiles[song]=p
  end
end,emu.callbackType.write,spc.native_busy,spc.native_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()
  if not startFrame then return end
  local ok,err=pcall(function()
    local song=3-sr(spc.native_song)
    local ticks=s16(spc.native_ticks)
    observedGains[song..':'..sr(spc.music_gain)]=true
    assert(ticks==(tracePrevious[song] or 0)+1,'missing/nonmonotonic atomic tracker tick')
    tracePrevious[song]=ticks
    for v=0,5 do
      local function dsp(reg)return emu.read(v*16+reg,emu.memType.spcDspRegisters)end
      local keys=(hardwareKeyons[song] or {})[v] or 0
      assert(keys==sr(spc.native_keyons+v),'DSP KON writes differ from native key-on counter')
      local owner=sr(spc.native_owner+v)
      if owner<8 and (dsp(0)>0 or dsp(1)>0) then observed[song..':'..owner]=true end
      slots:write(table.concat({song,ticks,v,owner,dsp(2)+256*dsp(3),dsp(0),dsp(1),dsp(4),keys,sr(spc.music_gain),sr(spc.mute)},',')..'\n')
    end
    for v=0,(song==0 and 7 or 5)do
      local inst=sr(spc.native_inst+v)
      trace:write(table.concat({song,ticks,v,s16(spc.native_period+v*2),s16(spc.native_output_pitch+v*2),
          sr(spc.native_left+v),sr(spc.native_right+v),inst,s16(spc.native_env_tick+v*2),s16(spc.native_fade+v*2),frame,
          sr(spc.native_manual_vib_speed+v),sr(spc.native_triggers+v),sr(spc.native_order),sr(spc.native_row),
          sr(spc.native_subtick),sr(spc.native_global_volume)},',')..'\n')
    end
  end)
  if not ok then traceError=tostring(err)end
end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
local function finish(ok,message)
  trace:close();slots:close()
  local f=assert(io.open(out..'/native-state.txt','w'))
  f:write('max_elapsed='..sr(spc.max_elapsed)..'\nlast_tick='..s16(spc.native_ticks)..'\nmax_tick_cycles='..maxTickCycles..
      '\naverage_tick_cycles='..(totalTickCycles/profileTicks)..'\nprofile_ticks='..profileTicks..'\nmin_sp='..minSP..'\n')
  for _,song in ipairs(tracks)do
    local p=profiles[song]
    if p then
    f:write('song'..song..'_max_tick_cycles='..p.max..'\nsong'..song..'_average_tick_cycles='..(p.total/p.count)..'\n')
    f:write('song'..song..'_worst_tick='..p.max_tick..'\nsong'..song..'_worst_order='..p.max_order..'\nsong'..song..'_worst_row='..p.max_row..'\n')
    end
  end
  for stage,total in pairs(stageTotals)do f:write('stage'..stage..'_total='..total..'\n')end
  f:close()

  local f=assert(io.open(out..'/result.txt','w'))
  f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..message);f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  local ok,err=pcall(function()
    frame=frame+1
    assert(not traceError,traceError)
    if not startFrame and frame>=120 and r(sym.debug+5)==1 then
      cmd(10,track);startFrame=frame
    end
    if not startFrame and frame>=900 then error('bounded boot deadline exceeded; host ready '..r(sym.debug+5)..' frame '..r(sym.debug+6))end
    if startFrame then
      local elapsed=frame-startFrame
      if elapsed==180 then cmd(5,2,10)end
      if elapsed==240 then cmd(6,1)end
      if elapsed==360 then cmd(6,0)end
      if elapsed==480 then cmd(7,24)end
      if elapsed==540 then cmd(7,127)end
      if elapsed==600 then cmd(7,0)end
      if elapsed==660 then cmd(7,48)end
      if elapsed==8000 then cmd(7,127)end
      if elapsed==10000 then cmd(7,48)end
    end
    if startFrame and frame>startFrame+2 then
      -- The frame boundary can interrupt the SPC between the two byte stores
      -- of its 16-bit counter. Use the count captured by the completion marker.
      local ticks=tracePrevious[track] or 0
      assert(frame<startFrame+300 or ticks>0,'resident sequencer did not start')
      if ticks~=previous then
        -- Several short ticks may legitimately catch up within one video frame.
        -- The completion callback above still requires every individual tick.
        if firstTick and ticks<=previous then error('nonmonotonic frame tick '..previous..' -> '..ticks)end
        if not firstTick then firstTick=ticks;firstCycle=emu.getState()['spc.cycle']end
        previous=ticks;lastTick=ticks
      end
      for a=0xf600,0xf61f do assert(sr(a)==0xa5,'stack guard')end
      assert(sr(spc.errors)==0,'SPC command errors')
      if sr(spc.native_loops)>0 and ticks>(track==0 and 10261 or track==3 and 1040 or 2320) then
        local expected=(emu.getState()['spc.cycle']-firstCycle)/2048000*({[3]=115,[2]=123,[1]=180,[0]=120})[track]/2.5
        assert(math.abs((lastTick-firstTick)-expected)<1.5,'song tempo drift observed '..(lastTick-firstTick)..' expected '..expected..' backlog '..sr(spc.max_elapsed))
        for v=0,(track==0 and 7 or track==3 and 4 or 5)do assert(observed[track..':'..v],'inaudible source part '..track..':'..v)end
        for _,gain in ipairs({0,24,48,127})do assert(observedGains[track..':'..gain],'missing gain exercise')end
        if trackIndex<#tracks then
          trackIndex=trackIndex+1;track=tracks[trackIndex];cmd(10,track);startFrame=frame;previous=-1;firstTick=nil
        else
          assert(maxTickCycles<40960,'single-song tick exceeds 20 ms budget')
          assert(sr(spc.max_elapsed)<8,'excessive SPC timer backlog')
          assert(minSP>=0x80,'hardware stack guard')
          finish(true,'requested resident songs cross complete loop boundaries')
        end
      end
    end
    if frame>24000 then error('native suite timeout')end
  end)
  if not ok then finish(false,tostring(err))end
end,emu.eventType.endFrame)
