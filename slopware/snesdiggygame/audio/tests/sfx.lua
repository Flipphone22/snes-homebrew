local out=os.getenv('DEEP_AUDIO_OUTPUT');local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua');local spc=dofile(out..'/spc-symbols.lua')
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r(a)return emu.read(a,emu.memType.cpu)end
local function w(a,v)emu.write(a,v,emu.memType.cpu)end
local function s16(a)return sr(a)+256*sr(a+1)end
local function dsp(v,a)return emu.read(v*16+a,emu.memType.spcDspRegisters)end
local frame,start,readyCycle=0,nil,nil
local firstBase,lastBase,baseCount=nil,nil,0
local address,portWrites,keys,ramps,minGap,minSP=0,0,0,0,100000000,255
local err,started,merged,rejected,savedMusic,expired
local lastVol,wasKeyed,offAt={},{},{}
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local log=assert(io.open(out..'/sfx.csv','w'))
log:write('frame,id0,id1,alpha0,alpha1,mode0,mode1,flags,scene,watchdog,debt\n')
local function cmd(op,a,b)
  assert(r(sym.debug)==0,'mailbox busy');w(sym.debug+1,op);w(sym.debug+2,a or 0);w(sym.debug+3,b or 0);w(sym.debug,1)
end
local function check(fn)local ok,msg=pcall(fn);if not ok and not err then err=tostring(msg)end end
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portWrites=portWrites+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local now=emu.getState()['spc.cycle'];firstBase=firstBase or now;lastBase=now;baseCount=baseCount+1
end,emu.callbackType.write,spc.tick,spc.tick,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if a==0xf2 then address=v%128;return end
  if not start then return end
  check(function()
    local e=frame-start;local now=emu.getState()['spc.cycle']
    if address==0x60 or address==0x70 then
      local slot=math.floor(address/16);local old=lastVol[slot]
      -- Bus gain commands and explicit STOP_ALL are intentionally immediate.
      if old and not(e>=150 and e<=180) and not(e>=420 and e<=425) and e<1090 then
        assert(math.abs(v-old)<=8,'abrupt SFX volume '..old..' -> '..v..' frame '..e)
      end
      if old and old~=v then ramps=ramps+1 end
      lastVol[slot]=v
    elseif address==0x67 or address==0x77 then
      if v==0 then offAt[math.floor(address/16)]=now end
    elseif address==0x4c then
      for slot=6,7 do if math.floor(v/(2^slot))%2==1 then
        assert(dsp(slot,0)==0 and dsp(slot,1)==0,'SFX key-on above silence')
        if wasKeyed[slot] then
          assert(offAt[slot] and now-offAt[slot]>=320,'SFX reused before DSP silent reuse interval')
          minGap=math.min(minGap,now-offAt[slot])
        end
        wasKeyed[slot]=true;keys=keys+1
      end end
    end
  end)
end,emu.callbackType.write,0xf2,0xf3,emu.cpuType.spc,emu.memType.spcRam)
local function finish(ok,msg)
  ports:close();log:close()
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..(ok and 'PASS ' or 'FAIL ')..msg);f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portWrites..'}\n');f:close()
  f=assert(io.open(out..'/sfx-state.json','w'))
  f:write('{"key_ons":'..keys..',"ramps":'..ramps..',"min_reuse_half_cycles":'..minGap..',"max_pending":'..s16(spc.max_pending_ticks)..',"max_elapsed":'..sr(spc.max_elapsed)..',"min_stack":'..minSP..',"started":'..sr(spc.sfx_started)..',"merged":'..sr(spc.sfx_merged)..',"rejected":'..sr(spc.sfx_rejected)..',"steals":'..sr(spc.sfx_steals)..',"expirations":'..sr(spc.machine_expirations)..',"base_count":'..baseCount..',"base_half_cycles":'..((lastBase or 0)-(firstBase or 0))..'}\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.debug+5)==1 then start=frame;cmd(2)end
    if frame>600 then finish(false,'boot timeout')end;return
  end
  local ok,msg=pcall(function()
    assert(not err,err);local e=frame-start
    minSP=math.min(minSP,emu.getState()['spc.sp'])
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'stack guard')end
    log:write(table.concat({e,sr(spc.sfx_id),sr(spc.sfx_id+1),sr(spc.sfx_alpha),sr(spc.sfx_alpha+1),sr(spc.sfx_mode),sr(spc.sfx_mode+1),sr(spc.machine_flags),sr(spc.machine_scene),s16(spc.machine_watchdog),s16(spc.pending_ticks)},',')..'\n')
    if e==20 then cmd(5,0,10)end
    if e==21 then cmd(5,0,10)end
    if e==23 then assert(sr(spc.sfx_merged)==1 and sr(spc.sfx_started)==1,'duplicate burst did not merge');cmd(5,1,40)end
    if e==26 then assert(sr(spc.sfx_id)==0 and sr(spc.sfx_id+1)==1,'two concurrent effects missing');cmd(5,2,30)end
    if e==27 then cmd(5,3,25)end
    if e==30 then assert(r(sym.audio_status)==3 and sr(spc.sfx_rejected)==1,'pending priority not protected')end
    if e==34 then assert(sr(spc.sfx_id)==2,'accepted replacement did not start');started=sr(spc.sfx_started)end
    if e==36 then cmd(5,2,30)end
    if e==40 then assert(sr(spc.sfx_started)>started,'identical effect outside cooldown did not retrigger');for v=0,5 do assert(dsp(v,7)==127,'SFX stole music voice')end end
    if e==70 then cmd(15,1)end
    if e==76 then assert(sr(spc.sfx_id+1)==8 and sr(spc.sfx_alpha+1)==8,'drill missing');started=sr(spc.sfx_started);cmd(15,1)end
    if e==85 then assert(sr(spc.sfx_started)==started,'state refresh retriggered loop');cmd(3)end
    if e==90 then assert(dsp(0,7)==0 and sr(spc.sfx_id+1)==8,'music-only stop stopped machine');cmd(15,3)end
    if e==98 then assert(sr(spc.sfx_id+1)==9,'jet did not take precedence');cmd(15,1)end
    if e==106 then assert(sr(spc.sfx_id+1)==8,'drill did not resume');cmd(5,4,50)end
    if e==110 then cmd(5,5,50)end
    if e==114 then assert(sr(spc.sfx_id+1)==5,'effect did not suspend loop');cmd(15,2)end
    if e==130 then cmd(2)end
    if e==149 then assert(sr(spc.sfx_id+1)==9,'loop did not resume after the longer rescue cue')end
    if e==150 then savedMusic=dsp(0,0);cmd(8,0)end
    if e==155 then assert(dsp(7,0)==0 and dsp(0,0)==savedMusic,'SFX bus gain leaked into music');cmd(7,0)end
    if e==160 then cmd(8,64)end
    if e==165 then assert(dsp(7,0)==64 and dsp(0,0)==0,'music bus gain leaked into SFX');cmd(7,48)end
    if e==180 then cmd(15,1)end
    if e==185 then expired=sr(spc.machine_expirations);w(sym.debug+8,1)end
    if e==310 then assert(sr(spc.machine_expirations)==expired+1 and sr(spc.machine_flags)==0 and dsp(7,7)==0,'machine watchdog did not stop without host service');w(sym.debug+8,0);cmd(15,1)end
    if e==318 then cmd(16,1)end
    if e==326 then assert(sr(spc.machine_flags)==0 and dsp(7,7)==0,'shop left machine active');cmd(15,3)end
    if e==334 then assert(sr(spc.machine_flags)==0 and dsp(7,7)==0,'nonworld accepted machine state');cmd(16,0)end
    if e==340 then cmd(15,3)end
    if e==348 then assert(sr(spc.sfx_id+1)==9,'world machine restart');cmd(16,2)end
    if e==356 then assert(dsp(7,7)==0,'pause left machine active');cmd(16,0)end
    if e==364 then cmd(15,1)end
    if e==372 then cmd(16,3)end
    if e==380 then assert(dsp(7,7)==0,'rescue left machine active');cmd(16,0)end
    if e==390 then cmd(15,1)end
    if e==400 then cmd(14,12)end
    if e==405 then assert(r(sym.audio_reply_lo)==1 and r(sym.audio_reply_hi)==16,'machine query reply');cmd(14,11,1)end
    if e==410 then assert(r(sym.audio_reply_lo)==8 and r(sym.audio_reply_hi)==24,'SFX voice query reply');cmd(14,15)end
    if e==415 then assert(r(sym.audio_reply_lo)+256*r(sym.audio_reply_hi)>300,'watchdog query reply')end
    if e==420 then cmd(4)end
    if e==425 then assert(sr(spc.machine_flags)==0 and dsp(6,7)==0 and dsp(7,7)==0 and dsp(0,7)==0,'stop all failed');cmd(10,1)end
    if e==450 then cmd(13,41,1)end -- two native contexts, middle of pair 7basement/devhell1
    if e>=460 and e<1080 and e%30==0 then cmd(15,3)
    elseif e>=460 and e<1080 and e%11==0 then cmd(5,math.floor(e/11)%8,50)end
    if e==760 then cmd(13,600%256,math.floor(600/256))end -- drain with both SFX running
    if e==850 then cmd(13,41,1)end
    if e==1090 then cmd(4)end
    if e==1120 then
      assert(r(sym.audio_ready)==1 and r(sym.audio_timeouts)==0 and r(sym.audio_overflow)==0,'host transport failure')
      assert(math.abs((baseCount-1)-(lastBase-firstBase)/8000)<1,'SFX work lost autonomous timer ticks')
      assert(sr(spc.max_elapsed)<12 and s16(spc.max_pending_ticks)<=16,'SFX/music timing budget')
      assert(keys>50 and ramps>500 and sr(spc.sfx_steals)>=2,'insufficient SFX activity')
      finish(true,'SFX allocation ramps machine states watchdog and music load')
    end
  end)
  if not ok then finish(false,tostring(msg))end
end,emu.eventType.endFrame)
