local out=os.getenv('DEEP_AUDIO_OUTPUT')
local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua')
local spc=dofile(out..'/spc-symbols.lua')
local from=tonumber(os.getenv('DEEP_AUDIO_FROM') or '3')
local to=tonumber(os.getenv('DEEP_AUDIO_TO') or '2')
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r(a)return emu.read(a,emu.memType.cpu)end
local function s16(a)return sr(a)+sr(a+1)*256 end
local function dsp(s,r)return emu.read(s*16+r,emu.memType.spcDspRegisters)end
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'host mailbox occupied')
  emu.write(sym.debug+1,op,emu.memType.cpu);emu.write(sym.debug+2,a or 0,emu.memType.cpu)
  emu.write(sym.debug+3,b or 0,emu.memType.cpu);emu.write(sym.debug,1,emu.memType.cpu)
end
local frame,start,readyFrame=0,nil,nil
local err,first,last,count,firstTick,lastTick=nil,{},{},{},{},{}
local owners={0,0,0,0,0,0}
local lastSwitch,waiting,changes,ramps={},{},0,0
local gains={64,64,64,64,64,64}
local bothAudible=false
local maxTick,totalTick,tickCount,busy=0,0,0,nil
local costs={}
local hardwareChecks=0
local readyCycle,portWrites=nil,0
local ports=assert(io.open(out..'/host-ports.csv','w'))
ports:write('half_cycle,port,value\n')
emu.addMemoryCallback(function(a,value)
  if value==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,value)
  if not readyCycle then return end
  ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,value},',')..'\n')
  portWrites=portWrites+1
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
local baseFirst,baseLast,baseCount=nil,nil,0
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local cycle=emu.getState()['spc.cycle']
  if not baseFirst then baseFirst=cycle end
  baseLast=cycle;baseCount=baseCount+1
end,emu.callbackType.write,0xf6,0xf6,emu.cpuType.spc,emu.memType.spcRam)
local profile={}
for _,name in ipairs({'native_switch_busy','native_fade_busy'})do
  local stamp
  profile[name]={count=0,total=0,max=0}
  emu.addMemoryCallback(function(a,value)
    local cycle=emu.getState()['spc.cycle']
    if value==1 then stamp=cycle
    elseif stamp then local elapsed=cycle-stamp;local p=profile[name];p.count=p.count+1;p.total=p.total+elapsed;p.max=math.max(p.max,elapsed);stamp=nil end
  end,emu.callbackType.write,spc[name],spc[name],emu.cpuType.spc,emu.memType.spcRam)
end
local trace=assert(io.open(out..'/native-trace.csv','w'))
local debt=assert(io.open(out..'/debt.csv','w'))
debt:write('frame,cycle,debt,context,order,row,subtick\n')
emu.addMemoryCallback(function(a,value)
  if not start then return end
  debt:write(table.concat({frame,emu.getState()['spc.cycle'],value,sr(spc.native_context),sr(spc.native_order),sr(spc.native_row),sr(spc.native_subtick)},',')..'\n')
end,emu.callbackType.write,spc.max_pending_ticks,spc.max_pending_ticks,emu.cpuType.spc,emu.memType.spcRam)
trace:write('track,tick,voice,period,pitch,vol_l,vol_r,instrument,envelope,fade,frame,vib_speed,keyons,order,row,subtick,global_volume,needed,vib_pos\n')
local transfers=assert(io.open(out..'/transfers.csv','w'))
transfers:write('frame,cycle,slot,from_context,to_context,gain,left,right\n')
local function checked(fn)
  local ok,message=pcall(fn)
  if not ok and not err then err=tostring(message)end
end
emu.addMemoryCallback(function(a,value)
  if not start then return end
  checked(function()
    local s=a-spc.slot_context
    if owners[s+1]~=value then
      local cycle=emu.getState()['spc.cycle']
      assert(sr(spc.slot_gain+s)==0 and dsp(s,0)==0 and dsp(s,1)==0,'audible ownership transfer')
      transfers:write(table.concat({frame,cycle,s,owners[s+1],value,sr(spc.slot_gain+s),dsp(s,0),dsp(s,1)},',')..'\n')
      owners[s+1]=value;lastSwitch[s]=cycle;waiting[s]=true;changes=changes+1
    end
  end)
end,emu.callbackType.write,spc.slot_context,spc.slot_context+5,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,value)
  if not start or frame<start+5 then return end
  checked(function()
    local s=a-spc.slot_gain
    assert(math.abs(value-gains[s+1])<=1,'gain discontinuity')
    gains[s+1]=value;ramps=ramps+1
  end)
end,emu.callbackType.write,spc.slot_gain,spc.slot_gain+5,emu.cpuType.spc,emu.memType.spcRam)
local address=0
emu.addMemoryCallback(function(a,value)
  if a==0xf2 then address=value%128;return end
  if not start or address~=0x4c then return end
  checked(function()
    for s=0,5 do if math.floor(value/(2^s))%2==1 then
      local v=sr(spc.native_owner+s)
      assert(v<16 and math.floor(v/8)==owners[s+1],'KON belongs to wrong context')
      if waiting[s] then
        assert(emu.getState()['spc.cycle']-lastSwitch[s]>=16000,'DSP handoff delay too short')
        assert(sr(spc.native_fresh+v)==1,'incoming part resumed stale note')
        assert(sr(spc.slot_gain+s)==0,'incoming key-on above silence')
        waiting[s]=false
      end
    end end
  end)
end,emu.callbackType.write,0xf2,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,value)
  local cycle=emu.getState()['spc.cycle']
  if value==1 then busy=cycle
  elseif busy then
    local elapsed=cycle-busy;maxTick=math.max(maxTick,elapsed);totalTick=totalTick+elapsed;tickCount=tickCount+1;busy=nil
    local c=sr(spc.native_context);local needed=0
    for v=c*8,c*8+7 do if sr(spc.native_needed+v)>0 then needed=needed+1 end end
    local key=c..'_'..needed
    local p=costs[key] or {count=0,total=0,max=0}
    p.count=p.count+1;p.total=p.total+elapsed;p.max=math.max(p.max,elapsed);costs[key]=p
  end
end,emu.callbackType.write,spc.native_busy,spc.native_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()
  if not start then return end
  checked(function()
    local c=sr(spc.native_context)
    local song=3-sr(spc.native_song)
    local tick=s16(spc.native_ticks)
    assert(tick==(lastTick[c] or 0)+1,'context lost or duplicated a tick')
    local cycle=emu.getState()['spc.cycle']
    if not first[c] then first[c]=cycle;firstTick[c]=tick end
    last[c]=cycle;lastTick[c]=tick;count[c]=(count[c] or 0)+1
    for s=0,5 do
      local owner=sr(spc.native_owner+s)
      if owner<16 and math.floor(owner/8)==c and sr(spc.slot_wait+s)==0 and sr(spc.slot_fresh+s)==0 then
        assert(dsp(s,2)+256*dsp(s,3)==s16(spc.native_output_pitch+owner*2),'context DSP pitch mismatch')
        assert(dsp(s,4)==sr(spc.native_inst+owner),'context DSP instrument mismatch')
        local bus=sr(spc.music_gain);local alpha=sr(spc.slot_gain+s)
        local muted=math.floor(sr(spc.mute)/(2^s))%2==1
        for side=0,1 do
          local logical=sr((side==0 and spc.native_left or spc.native_right)+owner)
          local level=muted and 0 or math.min(127,math.floor((logical*bus+32)/64))
          local expected=math.floor((level*alpha+32)/64)
          assert(dsp(s,side)==expected,'context DSP bus/depth gain mismatch')
        end
        hardwareChecks=hardwareChecks+1
      end
    end
    for voice=0,(song==0 and 7 or 5)do
      local v=c*8+voice
      trace:write(table.concat({song,tick,voice,s16(spc.native_period+v*2),s16(spc.native_output_pitch+v*2),
        sr(spc.native_left+v),sr(spc.native_right+v),sr(spc.native_inst+v),s16(spc.native_env_tick+v*2),
        s16(spc.native_fade+v*2),frame,sr(spc.native_manual_vib_speed+v),sr(spc.native_triggers+v),
        sr(spc.native_order),sr(spc.native_row),sr(spc.native_subtick),sr(spc.native_global_volume),sr(spc.native_needed+v),sr(spc.native_vib_pos+v)},',')..'\n')
    end
  end)
end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
local function finish(ok,message)
  trace:close();transfers:close();debt:close();ports:close()
  local capture=assert(io.open(out..'/port-capture.json','w'))
  capture:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portWrites..'}\n');capture:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..message);f:close()
  f=assert(io.open(out..'/context-state.txt','w'))
  f:write('transfers='..changes..'\nramps='..ramps..'\nmax_elapsed='..sr(spc.max_elapsed)..'\nmax_tick_cycles='..maxTick..'\naverage_tick_cycles='..(tickCount>0 and totalTick/tickCount or 0)..'\n')
  f:write('max_pending_ticks='..s16(spc.max_pending_ticks)..'\nbase_ticks='..baseCount..'\nbase_elapsed_cycles='..(baseLast-baseFirst)..'\n')
  f:write('hardware_output_checks='..hardwareChecks..'\n')
  for c=0,1 do if first[c] then f:write('context'..c..'_ticks='..count[c]..'\ncontext'..c..'_elapsed_cycles='..(last[c]-first[c])..'\n')end end
  for name,p in pairs(profile)do f:write(name..'_total='..p.total..'\n'..name..'_max='..p.max..'\n'..name..'_count='..p.count..'\n')end
  for name,p in pairs(costs)do f:write('cost_context_needed_'..name..'='..p.total/p.count..','..p.max..','..p.count..'\n')end
  for s=0,5 do f:write('slot'..s..'_gain='..sr(spc.slot_gain+s)..'\nslot'..s..'_fresh='..sr(spc.slot_fresh+s)..'\n')end
  f:close();emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  checked(function()
    frame=frame+1
    if not start and frame>=120 and r(sym.debug+5)==1 then
      readyFrame=readyFrame or frame
      -- Start the timer accounting during idle playback, before the song
      -- initialization can delay a heartbeat and create a catch-up burst.
      if frame>=readyFrame+4 then cmd(10,from);start=frame end
    end
    if not start then assert(frame<900,'boot timeout');return end
    local elapsed=frame-start
    if elapsed==120 then cmd(11,to,1)end
    if elapsed==240 then cmd(12,0,1)end
    if elapsed==300 then cmd(12,1,1)end
    if elapsed==360 then cmd(12,2,1)end
    if elapsed==600 then cmd(12,1,0)end
    for s=0,5 do
      if elapsed==900+s*30 then cmd(12,s,1)end
      if elapsed==1500+s*30 then cmd(12,s,0)end
    end
    if elapsed==450 then cmd(5,2,10)end
    if elapsed==480 then cmd(6,1)end
    if elapsed==750 then cmd(6,0)end
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'software stack guard')end
    assert(sr(spc.errors)==0,'SPC command error')
    local heard={false,false}
    for s=0,5 do
      if dsp(s,0)>0 or dsp(s,1)>0 then heard[owners[s+1]+1]=true end
    end
    if heard[1] and heard[2] then bothAudible=true end
    if elapsed==2200 then cmd(3)end
    if elapsed>=2230 then
      assert(changes>=12,'missing transfers/reversal')
      assert(ramps>500 and bothAudible,'missing gradual mixed playback')
      assert(hardwareChecks>1000,'missing physical DSP output checks')
      local bpms={[0]=120,[1]=180,[2]=123,[3]=115}
      for c=0,1 do
        local song=c==0 and from or to
        local expected=(last[c]-first[c])/2048000*bpms[song]/2.5
        assert(math.abs((lastTick[c]-firstTick[c])-expected)<1.5,'context tempo drift '..c..' actual '..(lastTick[c]-firstTick[c])..' expected '..expected)
      end
      for s=0,5 do
        assert(sr(spc.slot_context+s)==0,'return ownership did not settle')
        -- A source part with no new note yet must remain silent, even after
        -- the requested owner has settled (My Street has long sparse parts).
        local held=sr(spc.slot_fresh+s)==1 and sr(spc.slot_gain+s)==0 and dsp(s,0)==0 and dsp(s,1)==0
        assert(sr(spc.slot_gain+s)==64 or held,'return gain did not settle')
      end
      assert(math.abs((baseCount-1)-(baseLast-baseFirst)/8000)<1,'lost hardware timer ticks')
      assert(sr(spc.max_elapsed)<12,'hardware timer servicing exceeds 46.875 ms')
      assert(s16(spc.max_pending_ticks)<=16,'unbounded software tick debt')
      finish(true,'two independent contexts and silent fresh-note handoffs')
    end
  end)
  if err then finish(false,err)end
end,emu.eventType.endFrame)
