local out=os.getenv('DEEP_AUDIO_OUTPUT')
local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua')
local spc=dofile(out..'/spc-symbols.lua')
local case=dofile(out..'/case.lua')
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r(a)return emu.read(a,emu.memType.cpu)end
local function s16(a)return sr(a)+256*sr(a+1)end
local function dsp(s,a)return emu.read(s*16+a,emu.memType.spcDspRegisters)end
local policy=case.policy_file and dofile(case.policy_file)(case,spc,sr,dsp)
local frame,start,ready,readyCycle,err=0,nil,nil,nil,nil
local changes,ramps,checks,portsCount=0,0,0,0
local previousGain,previousOwner,lastSwitch,waiting={},{},{},{}
local firstBase,lastBase,baseCount=nil,nil,0
local maxTick,busy=0,nil
local maxFade,fadeBusy,fadeChecks=0,nil,0
local minSP=255
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local state=assert(io.open(out..'/depth.csv','w'))
local debt=assert(io.open(out..'/debt.csv','w'));debt:write('frame,debt,state,progress,song,order,row,subtick\n')
state:write('frame,state,row,progress,target,pair,generation,enabled0,enabled1,owner0,owner1,owner2,owner3,owner4,owner5,gain0,gain1,gain2,gain3,gain4,gain5\n')
local function checked(fn)local ok,msg=pcall(fn);if not ok and not err then err=tostring(msg)end end
if policy then
  emu.addMemoryCallback(function(a,v)if start and v==0 then checked(policy.check)end end,emu.callbackType.write,spc.native_fade_busy,spc.native_fade_busy,emu.cpuType.spc,emu.memType.spcRam)
  emu.addMemoryCallback(function()if start then checked(policy.check)end end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
end
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'host mailbox occupied')
  emu.write(sym.debug+1,op,emu.memType.cpu);emu.write(sym.debug+2,a or 0,emu.memType.cpu)
  emu.write(sym.debug+3,b or 0,emu.memType.cpu);emu.write(sym.debug,1,emu.memType.cpu)
end
local function depth(row)cmd(13,row%256,math.floor(row/256))end
emu.addMemoryCallback(function(a,v)
  if start then debt:write(table.concat({frame-start,v,sr(spc.depth_state),s16(spc.depth_progress),sr(spc.native_song),sr(spc.native_order),sr(spc.native_row),sr(spc.native_subtick)},',')..'\n')end
end,emu.callbackType.write,spc.max_pending_ticks,spc.max_pending_ticks,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portsCount=portsCount+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local cycle=emu.getState()['spc.cycle'];firstBase=firstBase or cycle;lastBase=cycle;baseCount=baseCount+1
end,emu.callbackType.write,0xf6,0xf6,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if not start then return end
  checked(function()
    local s=a-spc.slot_gain;local old=previousGain[s]
    if old and frame>start+5 and math.abs(v-old)>1 then
      local mode=sr(spc.depth_state)
      assert((mode==0 or mode==4) and sr(spc.active+s)==0 and dsp(s,0)==0 and dsp(s,1)==0,
        'gain discontinuity slot '..s..' '..old..' -> '..v)
    end
    previousGain[s]=v;ramps=ramps+1
  end)
end,emu.callbackType.write,spc.slot_gain,spc.slot_gain+5,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if not start then return end
  checked(function()
    local s=a-spc.slot_context;local old=previousOwner[s]
    if old and old~=v then
      assert(sr(spc.slot_gain+s)==0 and dsp(s,0)==0 and dsp(s,1)==0,'audible ownership transfer')
      lastSwitch[s]=emu.getState()['spc.cycle'];waiting[s]=true;changes=changes+1
    end
    previousOwner[s]=v
  end)
end,emu.callbackType.write,spc.slot_context,spc.slot_context+5,emu.cpuType.spc,emu.memType.spcRam)
local address=0
emu.addMemoryCallback(function(a,v)
  if a==0xf2 then address=v%128;return end
  if not start or address~=0x4c then return end
  checked(function()
    for s=0,5 do if math.floor(v/(2^s))%2==1 then
      local owner=sr(spc.native_owner+s)
      assert(owner<16 and math.floor(owner/8)==sr(spc.slot_context+s),'wrong context KON')
      if waiting[s] then
        assert(emu.getState()['spc.cycle']-lastSwitch[s]>=16000,'short handoff delay')
        assert(sr(spc.native_fresh+owner)==1 and sr(spc.slot_gain+s)==0,'stale or audible incoming KON')
        waiting[s]=false
      end
    end end
  end)
end,emu.callbackType.write,0xf2,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  local cycle=emu.getState()['spc.cycle']
  if v==1 then busy=cycle elseif busy then maxTick=math.max(maxTick,cycle-busy);busy=nil end
end,emu.callbackType.write,spc.native_busy,spc.native_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  local cycle=emu.getState()['spc.cycle']
  if v==1 then fadeBusy=cycle
  elseif fadeBusy then
    maxFade=math.max(maxFade,cycle-fadeBusy);fadeBusy=nil
    checked(function()
      for s=0,5 do for side=0,1 do
        local gain=sr((side==0 and spc.slot_left or spc.slot_right)+s)
        assert(dsp(s,side)==math.floor((gain*sr(spc.slot_gain+s)+32)/64),'DSP ramp output mismatch')
        fadeChecks=fadeChecks+1
      end end
    end)
  end
end,emu.callbackType.write,spc.native_fade_busy,spc.native_fade_busy,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()
  if not start then return end
  checked(function()
    minSP=math.min(minSP,emu.getState()['spc.sp'])
    local c=sr(spc.native_context)
    for s=0,5 do
      local v=sr(spc.native_owner+s)
      if sr(spc.slot_gain+s)==0 and sr(spc.slot_goal+s)==0 then
        assert(dsp(s,0)==0 and dsp(s,1)==0,'parked voice remains audible')
      elseif v<16 and math.floor(v/8)==c and sr(spc.slot_wait+s)==0 and sr(spc.slot_fresh+s)==0 then
        assert(dsp(s,2)+256*dsp(s,3)==s16(spc.native_output_pitch+v*2),'DSP pitch mismatch')
        assert(dsp(s,4)==sr(spc.native_inst+v),'DSP instrument mismatch')
        for side=0,1 do
          local logical=sr((side==0 and spc.native_left or spc.native_right)+v)
          local level=math.min(127,math.floor((logical*sr(spc.music_gain)+32)/64))
          assert(dsp(s,side)==math.floor((level*sr(spc.slot_gain+s)+32)/64),'DSP depth gain mismatch')
        end
        checks=checks+1
      end
    end
  end)
end,emu.callbackType.write,spc.native_trace_token,spc.native_trace_token,emu.cpuType.spc,emu.memType.spcRam)
local function hold(progress)
  assert(sr(spc.depth_state)==2,'held pair not running')
  assert(s16(spc.depth_progress)==progress and s16(spc.depth_target)==progress,'held progress drift')
  local lo,hi=sr(spc.depth_lower),sr(spc.depth_upper)
  for rank=0,5 do
    local s=case.slots[rank+1]
    local amount=math.max(0,math.min(128,progress-rank*128))
    local context=amount<64 and lo or hi
    local gain=math.abs(amount-64)
    if policy then gain,context=policy.expected(s,progress,lo,hi)end
    assert(context==nil or sr(spc.slot_context+s)==context,'held owner mismatch slot '..s)
    assert(sr(spc.slot_goal+s)==gain,'held gain target mismatch')
    assert(sr(spc.slot_gain+s)==gain or (sr(spc.slot_fresh+s)==1 and sr(spc.slot_gain+s)==0),'held gain did not settle')
  end
end
local function single(song)
  assert(sr(spc.depth_state)==1 and sr(spc.depth_single)==song,'wrong settled song '..song)
  local c=sr(spc.depth_lower)
  assert(sr(spc.context_enabled+c)==1 and sr(spc.context_enabled+(1-c))==0,'unused context still running')
  for s=0,5 do assert(sr(spc.slot_context+s)==c,'endpoint ownership')end
end
local function finish(ok,msg)
  ports:close();state:close();debt:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..msg);f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portsCount..'}\n');f:close()
  f=assert(io.open(out..'/depth-state.txt','w'))
  f:write('transfers='..changes..'\nramps='..ramps..'\nhardware_checks='..checks..'\nmax_tick_half_cycles='..maxTick..'\nmax_pending_ticks='..s16(spc.max_pending_ticks)..'\nmax_elapsed='..sr(spc.max_elapsed)..'\nminimum_hardware_sp='..minSP..'\nbase_count='..baseCount..'\nbase_cycles='..((lastBase or 0)-(firstBase or 0))..'\n');f:close()
  f=assert(io.open(out..'/fade-state.txt','w'));f:write('max_fade_half_cycles='..maxFade..'\nfade_checks='..fadeChecks..'\noverlap_checks='..(policy and policy.checks or 0)..'\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.debug+5)==1 then ready=ready or frame;if frame>=ready+4 then start=frame;cmd(10,case.from)end end
    if frame>600 then finish(false,'boot timeout')end
    return
  end
  checked(function()
    local raw=frame-start
    local e=raw
    if raw>=840 then e=raw-case.hold;if e<840 then e=839 end end
    if raw==120 then depth(({[0]=0,[1]=200,[2]=400,[3]=600})[case.from])end
    if raw==180 then depth(case.start+21)end
    if raw==450 then cmd(5,2,10)end
    if raw==480 then cmd(6,1)end
    if raw==560 then emu.write(sym.debug+8,1,emu.memType.cpu)end
    if raw==620 then emu.write(sym.debug+8,0,emu.memType.cpu)end
    if raw==630 or raw==634 then depth(case.start+10)end
    if raw==632 or raw==636 then depth(case.start+21)end
    if raw==750 then cmd(6,0)end
    if raw>=780 and raw<840+case.hold then hold(336)end
    if e==840 then depth(case.start+10)end
    if e==1080 then hold(160);depth(case.start+21)end
    if e==1200 then depth(case.to>case.from and case.start+49 or case.start-2)end
    if e==1740 then
      assert(sr(spc.depth_state)==2 and sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'endpoint hysteresis did not retain pair')
      assert(s16(spc.depth_progress)==(case.to>case.from and 768 or 0),'near-endpoint progress')
      depth(case.to>case.from and case.start+56 or case.start-8)
    end
    local far=case.to<2 and 3 or 0
    local latest=far==3 and 0 or 3
    if e==1800 then single(case.to);depth(far==3 and 600 or 0)end
    if e==1802 then depth(latest==3 and 600 or 0)end
    if e==2100 then single(latest)end
    if e==2150 then cmd(3)end
    if e==2200 then depth(case.start+21)end
    if e==2800 then hold(336)end
    if e==2810 then
      emu.write(sym.debug+8,1,emu.memType.cpu);emu.write(sym.debug,4,emu.memType.cpu)
    end
    if e==2812 then
      assert(r(sym.audio_queued)==1 and r(sym.audio_coalesced)==19,'host failed to coalesce unsent depths')
      assert(s16(spc.depth_row)==case.start+21,'unsent command reached SPC')
    end
    if e==2820 then emu.write(sym.debug+8,0,emu.memType.cpu)end
    if e==2840 then assert(s16(spc.depth_row)==619,'latest queued depth not delivered')end
    if e==3000 then cmd(4)end
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'software stack guard')end
    assert(sr(spc.errors)==0 and r(sym.audio_timeouts)==0,'command error/timeout')
    if raw%30==0 then
      local row={raw,sr(spc.depth_state),s16(spc.depth_row),s16(spc.depth_progress),s16(spc.depth_target),sr(spc.depth_pair),sr(spc.depth_generation),sr(spc.context_enabled),sr(spc.context_enabled+1)}
      for s=0,5 do row[#row+1]=sr(spc.slot_context+s)end
      for s=0,5 do row[#row+1]=sr(spc.slot_gain+s)end
      state:write(table.concat(row,',')..'\n')
    end
    if e>=3030 then
      assert(changes>=10 and ramps>1000 and checks>1000,'missing transition coverage')
      assert(not policy or policy.checks>1000,'missing actual DSP overlap coverage')
      assert(math.abs((baseCount-1)-(lastBase-firstBase)/8000)<1,'lost timer ticks')
      assert(sr(spc.max_elapsed)<12 and s16(spc.max_pending_ticks)<=16,'SPC timing budget')
      for s=0,7 do assert(dsp(s,0)==0 and dsp(s,1)==0,'STOP ALL left audio')end
      finish(true,'depth holds reversals endpoints and coalesced teleports')
    end
  end)
  if err then finish(false,err)end
end,emu.eventType.endFrame)
