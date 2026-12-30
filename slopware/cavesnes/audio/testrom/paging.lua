dofile(assert(os.getenv('CS_AUDIO_CLOCK_HELPER')))
local out=assert(os.getenv('CS_AUDIO_PAGING_OUT'))
local cfg=dofile(out..'/config.lua')
local function file(path) local f=assert(io.open(path,'rb'));local b=f:read('*a');f:close();return b end
local image=file(cfg.image);local packed=file(cfg.pages);local pages={};local at=1
local music=cfg.music_file and file(cfg.music_file) or nil
local music_uploads=0;local music_error=nil
local upload_clock=nil;local upload_generation=nil
local playhead_trigger=nil;local playhead_region=nil;local playhead_address=nil;local attack_pending=false
local kon_serial=0;local sfx_kons=0;local playing_frame=nil
local joy_reads=0;local joy_busy_reads=0
emu.addMemoryCallback(function()
  joy_reads=joy_reads+1
  if (emu.read(0x4212,emu.memType.snesMemory)&1)~=0 then joy_busy_reads=joy_busy_reads+1 end
end,emu.callbackType.read,0x4218,0x4219)
if music then
  -- Observe the actual DSP KON write, including the short interval before
  -- the post-KON hook publishes its CPU tag. This is read-only instrumentation.
  emu.addMemoryCallback(function(a,v)
    if emu.read(0xf2,emu.memType.spcDebug)==0x4c then
      if (v&(1<<(cfg.music_voice or 0)))~=0 then kon_serial=kon_serial+1 end
      if cfg.exercise_sfx and (v&64)~=0 then sfx_kons=sfx_kons+1 end
    end
  end,emu.callbackType.write,0xf3,0xf3,emu.cpuType.spc,emu.memType.spcMemory)
end
for _,size in ipairs(cfg.sizes) do pages[#pages+1]=packed:sub(at,at+size-1);at=at+size end
local frames,state,untilFrame,button=0,'boot',240,nil
local resume=nil;local seen={};local previous=nil;local transitions=0;local started=nil;local ticksAtStart=nil
local max_pending=0;local processedAtStart=nil;local spcAtStart=nil
local protocol=assert(io.open(out..'/protocol.csv','w'));protocol:write('frame,kind,value,spc_pc\n')
if cfg.trace_cpu_commands then
emu.addMemoryCallback(function(a,v)
  if state=='playing' then protocol:write(string.format('%d,command,%d,-1\n',frames,v));protocol:flush() end
end,emu.callbackType.write,cfg.cpu.command,cfg.cpu.command)
end
emu.addMemoryCallback(function(a,v)
  if state=='playing' then protocol:write(string.format('%d,control,%d,%d\n',frames,v,emu.getState()['spc.pc']));protocol:flush() end
end,emu.callbackType.write,0xf1,0xf1,emu.cpuType.spc,emu.memType.spcMemory)
local tick_start_cycle=nil;local tick_count=0;local tick_cycles=0;local tick_max_cycles=0
if cfg.profile_ticks then
emu.addMemoryCallback(function() tick_start_cycle=state=='playing' and emu.getState()['spc.cycle'] or nil end,emu.callbackType.exec,cfg.tick_increment,cfg.tick_increment,emu.cpuType.spc,emu.memType.spcMemory)
end
local function tick_return()
  if tick_start_cycle then
    local cycles=(emu.getState()['spc.cycle']-tick_start_cycle)/2
    tick_count=tick_count+1;tick_cycles=tick_cycles+cycles;tick_max_cycles=math.max(tick_max_cycles,cycles);tick_start_cycle=nil
  end
end
if cfg.profile_ticks then
for _,pc in ipairs({cfg.tick_return1,cfg.tick_return2}) do emu.addMemoryCallback(tick_return,emu.callbackType.exec,pc,pc,emu.cpuType.spc,emu.memType.spcMemory) end
end
local function read(a) return emu.read(a,emu.memType.snesMemory) end
local function cpu(name)
  local a=cfg.cpu[name]
  return read(a)+(name=='music_chunk' and 256*read(a+1) or 0)
end
local function ram(a) return emu.read(a,emu.memType.spcRam) end
local last_tick_word=nil
local function word(a)
  local low,high=ram(a),ram(a+1)
  local value=low+256*high
  if a==cfg.ticks and low==0 then
    local pc=emu.getState()['spc.pc']
    -- The end-frame snapshot can fall between INC low and INC high. Rebuild
    -- that carry rather than reporting a fictitious 256-tick loss.
    if last_tick_word and ((value-last_tick_word)&65535)>32768 and pc>=cfg.tick_increment+3 and pc<=cfg.tick_counted then value=(value+256)&65535 end
  end
  if a==cfg.ticks then last_tick_word=value end
  return value
end
local function music_region(address)
  if not cfg.music_bus then
    if address>=cfg.music_attack and address<cfg.music_attack+cfg.music_head_bytes then return 0 end
    if address>=cfg.music_tail and address<cfg.music_tail+cfg.music_attack_bytes-cfg.music_head_bytes then return 1 end
  end
  if address>=cfg.music_first and address<cfg.music_last then return 2+math.floor((address-cfg.music_first)/cfg.music_half_bytes) end
end
local function total_ticks(snapshot)
  local state=snapshot or emu.getState()
  local output=state['spc.timer0.output'];assert(type(output)=='number','SPC timer output is unavailable')
  local pending=ram(cfg.pending_ticks)
  -- PendingTicks includes the currently executing tick, whose counter has
  -- already incremented. The timer's unread output is independently queued.
  local backlog=output+math.max(0,pending-1)+math.max(0,ram(cfg.transfer_pending_ticks)-1)
  max_pending=math.max(max_pending,backlog)
  return word(cfg.ticks)+backlog
end
local csv=assert(io.open(out..'/orders.csv','w'));csv:write('frame,order,pattern,slot,ticks\n')
local timing=assert(io.open(out..'/timing.csv','w'));timing:write('frame,address,value,master_clock\n')
local playhead=assert(io.open(out..'/playhead.csv','w'));playhead:write('frame,trigger,region,address,phase,generation\n')
local musictrace=assert(io.open(out..'/music-transfers.csv','w'));musictrace:write('frame,chunk,half,command,generation_start,generation_end,seconds\n')
local dsptrace=nil
if music and cfg.trace_dsp then
  dsptrace=assert(io.open(out..'/dsp.csv','w'));dsptrace:write('frame,operation,register,value,trigger,generation,phase,mask\n')
  local function trace(operation,value)
    local reg=emu.read(0xf2,emu.memType.spcDebug)
    if (reg==0x7c and (operation=='write' or (value&1)~=0)) or (reg==0x4c and (value&1)~=0) then
      dsptrace:write(string.format('%d,%s,%d,%d,%d,%d,%d,%d\n',frames,operation,reg,value,ram(cfg.music_trigger),ram(cfg.music_generation),ram(cfg.music_phase),ram(cfg.music_mask)));dsptrace:flush()
    end
  end
  emu.addMemoryCallback(function(a,v) trace('read',v) end,emu.callbackType.read,0xf3,0xf3,emu.cpuType.spc,emu.memType.spcMemory)
  emu.addMemoryCallback(function(a,v) trace('write',v) end,emu.callbackType.write,0xf3,0xf3,emu.cpuType.spc,emu.memType.spcMemory)
end
local function finish(ok,message)
  local joy=assert(io.open(out..'/joypad.json','w'));joy:write(string.format('{"register_reads":%d,"reads_while_busy":%d}\n',joy_reads,joy_busy_reads));joy:close()
  local workload=assert(io.open(out..'/spc-workload.json','w'))
  workload:write(string.format('{"enabled":%s,"ticks_profiled":%d,"average_tick_cycles":%.6f,"maximum_tick_cycles":%.6f,"scope":"Executed Mesen SMP cycles around complete music ticks; transfer work excluded"}\n',tostring(cfg.profile_ticks==true),tick_count,tick_count>0 and tick_cycles/tick_count or 0,tick_max_cycles));workload:close()
  if music and not ok then message=message..string.format(' [error=%d mode=%d trigger=%d/%d generation=%d/%d prefill=%d half=%d chunk=%d reason=%d]',cpu('error'),cpu('mode'),cpu('music_trigger'),ram(cfg.music_trigger),cpu('music_generation'),ram(cfg.music_generation),cpu('music_prefill'),cpu('music_half'),cpu('music_chunk'),read(0x1f19)) end
  csv:close();timing:close();playhead:close();musictrace:close();protocol:close()
  if dsptrace then dsptrace:close() end
  local status=assert(io.open(out..'/state.txt','w'));for k,v in pairs(emu.getState()) do status:write(tostring(k)..'='..tostring(v)..'\n') end;status:close()
  local result=assert(io.open(out..'/result.txt','w'));result:write((ok and 'PASS ' or 'FAIL ')..message..'\n');result:close()
  local shot=assert(io.open(out..'/screen.png','wb'));shot:write(emu.takeScreenshot());shot:close()
  local data=assert(io.open(out..'/spc.ram','wb'));for a=0,65535 do data:write(string.char(ram(a))) end;data:close()
  state='done';emu.stop(ok and 0 or 1)
end
local function pulse(key,nextState) button=key;state='press';untilFrame=frames+12;resume=nextState end
emu.addEventCallback(function()
  local input={up=false,down=false,a=false,b=false,l=false,r=false,start=false,select=false,x=false,y=false,left=false,right=false}
  if button then input[button]=true end;emu.setInput(input,0)
  if cfg.exercise_sfx and playing_frame then
    local age=frames-playing_frame
    input.b=age>=1200 and age<1230;input.y=age>=1320 and age<1350
    emu.setInput(input,0)
  end
end,emu.eventType.inputPolled)
emu.addMemoryCallback(function(address,value)
  timing:write(string.format('%d,%d,%d,%d\n',frames,address,value,emu.getState().masterClock))
  if music and address==0x1f1a and value==1 then upload_clock=emu.getState().masterClock;upload_generation=ram(cfg.music_generation) end
  if music and address==0x1f1a and value==0 then
    local address=emu.getState()['spc.dsp.voices['..(cfg.music_voice or 0)..'].brrAddress']
    local region=music_region(address)
    if region==2+cpu('music_half') then music_error=string.format('upload touched playing slot half=%d addr=%d generation=%d/%d chunk=%d prefill=%d edge=%d',cpu('music_half'),address,cpu('music_generation'),ram(cfg.music_generation),cpu('music_chunk'),cpu('music_prefill'),value);return end
  end
  if music and address==0x1f1a and value==0 and cpu('effect_size')+256*read(cfg.cpu.effect_size+1)==cfg.music_half_bytes then
    local chunk=cpu('music_chunk');local half=cpu('music_half')
    local destination=cfg.music_first+half*cfg.music_half_bytes
    if chunk>=cfg.music_chunk_count or half>=cfg.music_slots then music_error='invalid music chunk/half';return end
    for n=0,cfg.music_half_bytes-1 do
      if ram(destination+n)~=string.byte(music,chunk*cfg.music_half_bytes+n+1) then music_error='music upload differs at chunk '..chunk..' byte '..n;return end
    end
    music_uploads=music_uploads+1
    if upload_clock then musictrace:write(string.format('%d,%d,%d,%d,%d,%d,%.9f\n',frames,chunk,half,cpu('command'),upload_generation,ram(cfg.music_generation),(emu.getState().masterClock-upload_clock)/21477272));musictrace:flush() end
  end
end,emu.callbackType.write,0x1f10,0x1f1a)
local function advance()
  frames=frames+1
  if frames%300==0 then
    local s=emu.getState()
    local p=assert(io.open(out..'/progress.txt','w'));p:write(string.format('frame=%d actual_frame=%d clock=%d state=%s selected=%d loaded=%d error=%d transitions=%d\n',frames,s.frameCount,s.masterClock,state,cpu('song'),cpu('loaded_song'),cpu('error'),transitions));p:close()
  end
  if state=='done' then return end
  if joy_busy_reads~=0 then finish(false,'joypad registers were read during automatic polling');return end
  if frames>12000 then finish(false,'paging test timeout');return end
  if frames<untilFrame then return end
  if state=='press' then button=nil;state=resume;untilFrame=frames+5;return end
  if state=='boot' then state='select' end
  if state=='select' then
    if cpu('song')~=cfg.index then pulse('down','select');return end
    if cfg.exercise_sfx and cpu('effect')~=cfg.sfx_index then pulse('right','select');return end
    pulse('a','loaded');return
  end
  if state=='loaded' then
    if cpu('loaded_song')~=cfg.index or cpu('error')~=0 or (ram(cfg.status)&32)==0 then return end
    started=emu.getState().masterClock;spcAtStart=emu.getState()['spc.cycle'];processedAtStart=word(cfg.ticks);ticksAtStart=total_ticks();state='playing';playing_frame=frames
  end
  if state~='playing' then return end
  local snapshot=emu.getState()
  if ram(cfg.module_active)==0 then finish(false,'music became inactive unexpectedly at SPC PC '..snapshot['spc.pc']);return end
  if cpu('error')~=0 then finish(false,'driver/CPU error '..cpu('error'));return end
  if music_error then finish(false,music_error);return end
  local total=total_ticks(snapshot)
  if music then
    local trigger=ram(cfg.music_trigger)
    if kon_serial~=playhead_trigger then playhead_trigger=kon_serial;attack_pending=not cfg.music_bus;playhead_region=nil end
    local address=snapshot['spc.dsp.voices['..(cfg.music_voice or 0)..'].brrAddress']
    local region=music_region(address)
    playhead:write(string.format('%d,%d,%d,%d,%d,%d\n',frames,trigger,region or -1,address,ram(cfg.music_phase),ram(cfg.music_generation)));playhead:flush()
    if cfg.music_bus and playhead_region==nil then
      playhead_region=region;playhead_address=address
    elseif attack_pending then
      if region==0 then attack_pending=false;playhead_region=region;playhead_address=address end
    elseif playhead_region~=nil then
      if region==playhead_region then
        if address<playhead_address then finish(false,string.format('DSP repeated region %d addr %d after %d trigger %d',region,address,playhead_address,trigger));return end
      elseif region~=(playhead_region==cfg.music_slots+1 and (cfg.music_bus and 2 or 3) or playhead_region+1) then
        finish(false,'DSP skipped a ring slot');return
      end
      playhead_region=region;playhead_address=address
    end
  end
  -- Mesen synchronizes the SPC lazily at CPU/APU accesses. Compare timer
  -- counts to the SPC cycles actually executed, rather than a later CPU
  -- timestamp. The native oscillator ratio is independently checked every
  -- frame by clock.lua. Both clocks are retained in the final measurements.
  local expected=(snapshot['spc.cycle']-spcAtStart)/2048000*(cfg.tick_hz or 100)
  if math.abs(((total-ticksAtStart)&65535)-expected)>3 then
    finish(false,string.format('timer ticks were lost or clock drifted: processed=%d pending=%d unread=%d total=%d expected=%.6f max_pending=%d',word(cfg.ticks),ram(cfg.pending_ticks),emu.getState()['spc.timer0.output'],(total-ticksAtStart)&65535,expected,max_pending));return
  end
  if music_error then finish(false,music_error);return end
  if cpu('error')~=0 then
    local detail=''
    if music then detail=string.format(' trigger=%d/%d generation=%d/%d chunk=%d half=%d started=%d reason=%d',cpu('music_trigger'),ram(cfg.music_trigger),cpu('music_generation'),ram(cfg.music_generation),cpu('music_chunk'),cpu('music_half'),cpu('music_started'),read(0x1f19)) end
    finish(false,'driver/CPU error '..cpu('error')..detail);return
  end
  for _,slot in ipairs(cfg.slots) do
    for a=slot+cfg.capacity,slot+cfg.capacity+17 do if ram(a)~=0xa5 then finish(false,'page guard changed at '..a);return end end
  end
  local order=ram(cfg.position)
  if order~=previous then
    previous=order;seen[order]=true;transitions=transitions+1
    local pattern=cfg.orders[order+1]
    if not pattern or pattern>=254 then finish(false,'invalid playing order '..order);return end
    if #cfg.slots>0 then
    local slot=ram(0x1ee8+pattern)+256*ram(0x1f28+pattern)
    if slot~=cfg.slots[1] and slot~=cfg.slots[2] then finish(false,'pattern pointer outside slots');return end
    local page=pages[pattern+1]
    for i=1,#page do if ram(slot+i-1)~=string.byte(page,i) then finish(false,'pattern bytes differ, order '..order..' byte '..(i-1));return end end
    csv:write(string.format('%d,%d,%d,%d,%d\n',frames,order,pattern,slot,word(cfg.ticks)));csv:flush()
    else
      csv:write(string.format('%d,%d,%d,0,%d\n',frames,order,pattern,word(cfg.ticks)));csv:flush()
    end
    if transitions>=cfg.required_orders+2 and order==cfg.next_order_after_loop then
      local count=0;for _ in pairs(seen) do count=count+1 end
      if count~=cfg.required_orders then finish(false,'order coverage '..count);return end
      for a=cfg.immutable_start,cfg.immutable_end-1 do
        if not(cfg.music_first and a>=cfg.music_first and a<cfg.music_last) and ram(a)~=string.byte(image,a+1) then finish(false,'resident sample/instrument data changed at '..a);return end
      end
      local elapsed=(emu.getState().masterClock-started)/21477272
      local observed=(total-ticksAtStart)&65535
      local processed=(word(cfg.ticks)-processedAtStart)&65535
      local error=observed-expected
      if math.abs(error)>3 then finish(false,'tempo tick error '..error);return end
      local q=assert(io.open(out..'/measurements.json','w'))
      q:write(string.format('{"orders":%d,"transitions":%d,"seconds":%.9f,"ticks":%d,"processed_ticks":%d,"max_queued_ticks":%d,"tick_error":%.9f,"page_bytes_exact":true,"resident_data_exact":true,"guards_intact":true}\n',count,transitions,elapsed,observed,processed,max_pending,error));q:close()
      if music then
        if music_uploads<100 then finish(false,'insufficient music stream uploads');return end
        local m=assert(io.open(out..'/music-stream.json','w'));m:write(string.format('{"uploads_checked":%d,"bytes_exact":true,"all_orders_completed":true,"reported_underruns":0}\n',music_uploads));m:close()
      end
      if cfg.exercise_sfx then
        if sfx_kons<1 or cpu('loaded_fx')~=cfg.sfx_index then finish(false,'resident SFX did not play alongside the bus');return end
        local original=file(cfg.sfx_file)
        for n=1,#original do if ram(cfg.sfx_start+n-1)~=string.byte(original,n) then finish(false,'SFX cache bytes differ');return end end
        local q=assert(io.open(out..'/sfx-coexistence.json','w'));q:write(string.format('{"key_on_count":%d,"voice":6,"cache_bytes_exact":true,"stop_sfx_preserved_music":true}\n',sfx_kons));q:close()
      end
      finish(true,'all orders, loop transition, payloads, guards and tempo passed');return
    end
  end
end
emu.addEventCallback(function()
  local ok,message=xpcall(advance,debug.traceback)
  if not ok then finish(false,message) end
end,emu.eventType.endFrame)
