local out=os.getenv('DEEP_AUDIO_OUTPUT');local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua');local spc=dofile(out..'/spc-symbols.lua');local case=dofile(out..'/case.lua')
local function r(a)return emu.read(a,emu.memType.cpu)end
local function w(a,v)emu.write(a,v,emu.memType.cpu)end
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function s16(a)return sr(a)+256*sr(a+1)end
local function dsp(v,a)return emu.read(v*16+a,emu.memType.spcDspRegisters)end
local policy=case.policy_file and dofile(case.policy_file)(case,spc,sr,dsp)
local function cycle()return emu.getState()['spc.cycle']end
local frame,start,readyCycle=0,nil,nil
local err,firstBase,lastBase,holdAt,requestAt,stopAt,busy
local baseCount,portsCount,checks,keys,transfers,maxTick,minSP=0,0,0,0,0,0,255
local stage,loopBefore=0,{}
local previousOwner,lastSwitch,waiting={},{},{}
local acquiring={}
local profileAt,profileStage,profileSong=nil,0,0
local profile={}
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local stages=assert(io.open(out..'/holds.csv','w'));stages:write('stage,progress,hold_half_cycles,context0_loops,context1_loops,max_pending\n')
local debt=assert(io.open(out..'/debt.csv','w'));debt:write('half_cycle,debt,stage,progress,fading,song,order,row,subtick,goal0,goal1,goal2,goal3,goal4,goal5,gain0,gain1,gain2,gain3,gain4,gain5\n')
emu.addMemoryCallback(function(a,v)
  if not start then return end
  local row={cycle(),v,stage,s16(spc.depth_progress),sr(spc.native_fading),sr(spc.native_song),sr(spc.native_order),sr(spc.native_row),sr(spc.native_subtick)}
  for s=0,5 do row[#row+1]=sr(spc.slot_goal+s)end
  for s=0,5 do row[#row+1]=sr(spc.slot_gain+s)end
  debt:write(table.concat(row,',')..'\n');debt:flush()
end,emu.callbackType.write,spc.max_pending_ticks,spc.max_pending_ticks,emu.cpuType.spc,emu.memType.spcRam)
local function profile_step(nextStage)
  if profileAt then
    local key=profileSong*8+profileStage;local elapsed=cycle()-profileAt
    local p=profile[key] or {total=0,count=0,max=0};profile[key]=p
    p.total=p.total+elapsed;p.count=p.count+1;p.max=math.max(p.max,elapsed)
    profileAt=cycle();profileStage=nextStage
  end
end
if case.profile then emu.addMemoryCallback(function(a,v)profile_step(v)end,emu.callbackType.write,spc.native_stage,spc.native_stage,emu.cpuType.spc,emu.memType.spcRam)end
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'mailbox busy');w(sym.debug+1,op);w(sym.debug+2,a or 0);w(sym.debug+3,b or 0);w(sym.debug,1)
end
local function checked(fn)local ok,msg=pcall(fn);if not ok and not err then err=tostring(msg)end end
if policy then
  emu.addMemoryCallback(function(a,v)if start and v==0 then checked(policy.check)end end,emu.callbackType.write,spc.native_fade_busy,spc.native_fade_busy,emu.cpuType.spc,emu.memType.spcRam)
  emu.addMemoryCallback(function()if start then checked(policy.check)end end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
end
-- Saved counters belong permanently to their context. The working counter can
-- briefly belong to the previous context while native_select copies registers.
-- Both held contexts run, so a saved counter lags by at most one tracker tick.
local function loops(c)return sr(spc.context_loops+c)end
emu.addMemoryCallback(function(a,v)if v==1 and not readyCycle then readyCycle=cycle()end end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({cycle()-readyCycle,a%4,v},',')..'\n');portsCount=portsCount+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not readyCycle then return end
  firstBase=firstBase or cycle();lastBase=cycle();baseCount=baseCount+1
end,emu.callbackType.write,spc.tick,spc.tick,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if v==1 then
    busy=cycle()
    if case.profile then profileAt=cycle();profileStage=0;profileSong=sr(spc.native_song)end
  elseif busy then
    maxTick=math.max(maxTick,cycle()-busy);busy=nil;profile_step(0);profileAt=nil
  end
end,emu.callbackType.write,spc.native_busy,spc.native_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if not start then return end
  checked(function()
    local s=a-spc.slot_context;local old=previousOwner[s]
    if old and old~=v then
      assert(sr(spc.slot_gain+s)==0 and dsp(s,0)==0 and dsp(s,1)==0,'audible ownership change')
      lastSwitch[s]=cycle();waiting[s]=true;transfers=transfers+1
    end
    previousOwner[s]=v
  end)
end,emu.callbackType.write,spc.slot_context,spc.slot_context+5,emu.cpuType.spc,emu.memType.spcRam)
local address=0
emu.addMemoryCallback(function(a,v)
  if a==0xf2 then address=v%128;return end
  if not start or address~=0x4c then return end
  checked(function()
    for s=0,7 do if math.floor(v/(2^s))%2==1 then
      if s>=6 then keys=keys+1
      else
        local owner=sr(spc.native_owner+s)
        assert(owner<16 and math.floor(owner/8)==sr(spc.slot_context+s),'wrong music context key-on')
        if waiting[s] then
          assert(cycle()-lastSwitch[s]>=16000,'short handoff delay')
          assert(sr(spc.slot_gain+s)==0 and sr(spc.native_fresh+owner)==1,'stale/audible incoming key-on')
          waiting[s]=false
        end
      end
    end end
  end)
end,emu.callbackType.write,0xf2,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()
  if not start or stopAt then return end
  checked(function()
    minSP=math.min(minSP,emu.getState()['spc.sp']);local c=sr(spc.native_context)
    for s=0,5 do
      local v=sr(spc.native_owner+s)
      if sr(spc.slot_gain+s)==0 and sr(spc.slot_goal+s)==0 then
        assert(dsp(s,0)==0 and dsp(s,1)==0,'parked voice remains audible')
      elseif v<16 and math.floor(v/8)==c and sr(spc.slot_wait+s)==0 and sr(spc.slot_fresh+s)==0 then
        assert(dsp(s,2)+256*dsp(s,3)==s16(spc.native_output_pitch+v*2),'held DSP pitch')
        assert(dsp(s,4)==sr(spc.native_inst+v),'held DSP instrument')
        for side=0,1 do
          local logical=sr((side==0 and spc.native_left or spc.native_right)+v)
          local bus=math.min(127,math.floor((logical*sr(spc.music_gain)+32)/64))
          assert(dsp(s,side)==math.floor((bus*sr(spc.slot_gain+s)+32)/64),'held DSP gain')
        end
        checks=checks+1
      end
    end
  end)
end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
local function settled(progress,holding)
  if sr(spc.depth_state)~=2 or s16(spc.depth_progress)~=progress or s16(spc.depth_target)~=progress then return false end
  local lo,hi=sr(spc.depth_lower),sr(spc.depth_upper)
  assert(sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'held context retired')
  for rank=0,5 do
    local s=case.slots[rank+1];local amount=math.max(0,math.min(128,progress-rank*128))
    local context=amount<64 and lo or hi
    local gain=math.abs(amount-64)
    if policy then gain,context=policy.expected(s,progress,lo,hi)end
    if context~=nil and sr(spc.slot_context+s)~=context then return false end
    if sr(spc.slot_goal+s)~=gain then return false end
    local actual=sr(spc.slot_gain+s)
    if holding and acquiring[s]~=nil then
      -- A silent part may receive its first source note during the hold. Its
      -- attack must rise monotonically to the unchanged depth gain.
      assert(actual>=acquiring[s] and actual<=gain,'held fresh-note attack reversed/overshot')
      acquiring[s]=actual<gain and actual or nil
    elseif actual~=gain and not(sr(spc.slot_fresh+s)==1 and actual==0)then return false end
  end
  return true
end
local function next_stage()
  stage=stage+1;holdAt=nil;requestAt=cycle()
  if stage>6 then cmd(4);stopAt=frame;return end
  local row=case.start+case.offsets[stage];cmd(13,row%256,math.floor(row/256))
end
local function finish(ok,msg)
  ports:close();stages:close();debt:close()
  local pf=assert(io.open(out..'/phase-profile.csv','w'));pf:write('song,stage,total_half_cycles,count,max_half_cycles\n')
  for key,p in pairs(profile)do pf:write(table.concat({math.floor(key/8),key%8,p.total,p.count,p.max},',')..'\n')end;pf:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..msg);f:close()
  f=assert(io.open(out..'/port-capture.json','w'));f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(cycle()-(readyCycle or 0))..',"port_writes":'..portsCount..'}\n');f:close()
  f=assert(io.open(out..'/held-state.json','w'));f:write('{"completed_stages":'..math.max(0,stage-1)..',"hardware_checks":'..checks..',"sfx_key_ons":'..keys..',"transfers":'..transfers..',"max_tick_half_cycles":'..maxTick..',"max_pending":'..s16(spc.max_pending_ticks)..',"max_elapsed":'..sr(spc.max_elapsed)..',"min_stack":'..minSP..',"base_count":'..baseCount..',"base_half_cycles":'..((lastBase or 0)-(firstBase or 0))..',"overlap_checks":'..(policy and policy.checks or 0)..'}\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.debug+5)==1 then start=frame;cmd(10,case.from)end
    if frame>600 then finish(false,'boot timeout')end;return
  end
  checked(function()
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'software stack guard')end
    assert(r(sym.audio_ready)==1 and r(sym.audio_timeouts)==0 and r(sym.audio_overflow)==0 and sr(spc.errors)==0,'held host error')
    assert(s16(spc.max_pending_ticks)<=16 and sr(spc.max_elapsed)<12,'held timing budget')
    if frame-start==120 then next_stage();return end
    if stopAt then
      if frame-stopAt>=30 then
        assert(stage==7 and checks>1000 and keys>20 and transfers>=6,'missing held coverage')
        assert(not policy or policy.checks>1000,'missing actual DSP overlap coverage')
        assert(math.abs((baseCount-1)-(lastBase-firstBase)/8000)<1,'held timer loss')
        for s=0,7 do assert(dsp(s,0)==0 and dsp(s,1)==0,'held stop-all output')end
        finish(true,'six held ownership mixes with autonomous contexts and SFX')
      end
      return
    end
    if stage==0 then return end
    local progress=case.offsets[stage]*16
    if holdAt then
      assert(settled(progress,true),'held ownership/gain drift')
      if cycle()-holdAt>=case.seconds*2048000 then
        local a,b=(loops(0)-loopBefore[1])%256,(loops(1)-loopBefore[2])%256
        if case.full then assert(a>=1 and b>=1,'hold did not cross both complete source loops')end
        stages:write(table.concat({stage,progress,cycle()-holdAt,a,b,s16(spc.max_pending_ticks)},',')..'\n');stages:flush()
        next_stage();return
      end
    elseif settled(progress) then
      holdAt=cycle();loopBefore={loops(0),loops(1)};acquiring={}
      for s=0,5 do if sr(spc.slot_gain+s)~=sr(spc.slot_goal+s)then acquiring[s]=sr(spc.slot_gain+s)end end
    else assert(cycle()-requestAt<20*2048000,'held blend did not settle')end
    -- Continuous effects and machine refresh keep both reserved SFX voices busy.
    if frame%30==0 then cmd(15,3)
    elseif frame%7==0 then cmd(5,math.floor(frame/7)%8,50)end
  end)
  if err then finish(false,err)end
end,emu.eventType.endFrame)
