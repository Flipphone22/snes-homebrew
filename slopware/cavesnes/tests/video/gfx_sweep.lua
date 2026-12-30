-- Graphics sweep: load one crafted save through the real title and file
-- picker, then walk, jump, open the map and the inventory, capturing the
-- screen and the game's own video fault counters at each step.
-- The save is the only injected state; everything after it is controller input.
local out=assert(os.getenv('CS_SWEEP_OUT'));local case=assert(os.getenv('CS_SWEEP_CASE'))
local cfg=dofile(out..'/config.lua');local sc=dofile(case..'/case.lua')
local function byte(a)return emu.read(a,emu.memType.snesMemory)end
local function word(a)return byte(a)+256*byte(a+1)end
local function long(a)return word(a)+65536*word(a+2)end
local function v(k)return byte(cfg[k])end
local frame,began=0,0
local phase='boot'
local finished=false
local captures={}
local timings={}
local faults={}
local first_fault=nil
local settle_count,settled,settle_frame=0,false,nil
local step=1
local held={}
local script,capture
-- Optional entry trace (--trace): one line per call after the stage settled.
local trace_file=nil
if cfg.trace and #cfg.trace>0 then
 trace_file=assert(io.open(case..'/trace.txt','w'))
 for _,t in ipairs(cfg.trace)do
  local name=t[1]
  -- An interrupt handler entry also logs the interrupted address (native-mode
  -- frame: P at S+1, PC at S+2, bank at S+4).
  local handler=name:sub(-7)=='Handler'
  emu.addMemoryCallback(function()
   if phase=='script' then
    local st=emu.getState()
    local extra=''
    if handler then local s=st['cpu.sp'];extra=string.format(' from=%06x',byte(s+2)+256*byte(s+3)+65536*byte(s+4))end
    -- Streamed-effect ring labels: the CPU's generation ($022D). (The SPC's,
    -- port $2142, reads back 0 through the debugger.)
    if name:sub(1,2)=='FX' or name:sub(1,6)=='Stream' then extra=string.format(' cpu=%d',byte(0x022d))end
    -- Entity drawing entries: the Entity pointer is in __rc2..__rc4 ($42):
    -- log its type (offset 24) and frame (offset 82).
    if name:find('sprite_entity',1,true) then local e=byte(0x42)+256*byte(0x43)+65536*byte(0x44);extra=string.format(' type=%d frame=%d',word(e+24),byte(e+82))
     -- A JSL'd C fallback: its return address names the assembly exit taken.
     if name:sub(-2)=='_c' then local s=st['cpu.sp'];extra=extra..string.format(' ret=%06x',byte(s+1)+256*byte(s+2)+65536*byte(s+3))
      extra=extra..string.format(' x=%d y=%d',st['cpu.a'],st['cpu.x'])
     end
    end
    trace_file:write(string.format('%d %s %d %d%s\n',frame,name,st.masterClock,st['ppu.scanline'],extra))
   end
  end,emu.callbackType.exec,t[2],t[2])
 end
 -- The SPC's effect-ring generation as the CPU reads it (port $2142), when it
 -- changes: the consumption side of the ring (with --trace of FX labels).
 local spc_gen=-1
 for _,t in ipairs(cfg.trace)do if t[1]:sub(1,2)=='FX' or t[1]=='_fx_piece_queue' then
  emu.addMemoryCallback(function(address,value)
   if phase=='script' and value~=spc_gen then spc_gen=value;local st=emu.getState();trace_file:write(string.format('%d spc_generation=%d %d %d cpu=%d active=%d\n',frame,value,st.masterClock,st['ppu.scanline'],byte(0x022d),byte(0x022b)))end
  end,emu.callbackType.read,0x2142,0x2142,emu.cpuType.snes,emu.memType.snesMemory)
  break end end
 -- SPC program labels (--spc-trace): each entry with the S-CPU's field, master
 -- clock and scanline, from field trace_from on (they run thousands of times).
 -- Mesen runs the SPC in catch-up batches synchronized at port accesses, so
 -- the S-CPU clock is exact only near those; spc_cycle is the SPC's own clock.
 for _,t in ipairs(cfg.spc_trace or {})do
  emu.addMemoryCallback(function()
   if phase=='script' and frame>=(cfg.trace_from or 0) then local st=emu.getState();trace_file:write(string.format('%d spc:%s %d %d spc_cycle=%d\n',frame,t[1],st.masterClock,st['ppu.scanline'],st['spc.cycle']))end
  end,emu.callbackType.exec,t[2],t[2],emu.cpuType.spc,emu.memType.spcMemory)
 end
 -- The audio error byte the IRQ publishes (audio_irq.inc): when it turns nonzero.
 emu.addMemoryCallback(function(address,value)
  if phase=='script' and value~=0 then local st=emu.getState();trace_file:write(string.format('%d audio_error=%d %d %d\n',frame,value,st.masterClock,st['ppu.scanline']))end
 end,emu.callbackType.write,0x02c3,0x02c3,emu.cpuType.snes,emu.memType.snesWorkRam)
 -- Each stream generation the CPU accepts (one refilled quarter of the effect ring).
 emu.addMemoryCallback(function(address,value)
  if phase=='script' then local st=emu.getState();trace_file:write(string.format('%d stream_generation=%d %d %d\n',frame,value,st.masterClock,st['ppu.scanline']))end
 end,emu.callbackType.write,0x022d,0x022d,emu.cpuType.snes,emu.memType.snesWorkRam)
 -- Which stream underrun check fired ($02B6: 1 queue, 2 fill, 3 completion) and the
 -- stream state then: stream_active, stream_generation, stream_half, stream_remaining, fx_work.
 emu.addMemoryCallback(function(address,value)
  if phase=='script' and value~=0 then local st=emu.getState();trace_file:write(string.format('%d stream_underrun=%d %d %d active=%d generation=%d half=%d remaining=%d fx_work=%d\n',frame,value,st.masterClock,st['ppu.scanline'],byte(0x022b),byte(0x022d),byte(0x022e),word(0x022f),byte(0x02ff)))end
 end,emu.callbackType.write,0x02b6,0x02b6,emu.cpuType.snes,emu.memType.snesWorkRam)
end
-- Lag mode (--lag N): per-update cost after the stage settled, with the same
-- definition as tests/perf/playable_profile.lua (summarize_frame_deadlines v4):
-- interval between cs_native_sprite_begin calls, minus WaitForVBlank, plus the
-- audio IRQ bodies inside the wait, plus the idle audio poll inside the wait
-- (its own IRQ overlap counted once).
local lag=nil
if sc.lag and cfg.lag then
 local L=cfg.lag
 lag={count=0,rows=assert(io.open(case..'/lag.csv','w')),prev=nil,prev_field=0,wait=0,wait_depth=0,irq=0,irq_wait=0,irq_start=nil,irq_in_wait=false,idle=0,idle_irq=0,loads=0,returns={},pending={},settle_updates=0}
 -- Inclusive time of each top-level call of the game loop (--lag parts), per update.
 lag.parts={};lag.part_names={}
 for _,p in ipairs(L.parts or{})do lag.part_names[#lag.part_names+1]=p[1];lag.parts[p[1]]=0 end
 lag.rows:write('update,field,stage,elapsed,wait,irq_in_wait,idle,idle_irq,work,fields,load,map,inventory,tsc,fade,irq_outside_wait,invalidated_pc,jobs,last_jobs,reused,prepare_state,song,song_request,audio_mode'
  ..(#lag.part_names>0 and(',p_'..table.concat(lag.part_names,',p_'))or'')..'\n')
 -- emu.getState() builds the whole machine state (604 keys, about 220 us a
 -- call) and these hooks run dozens of times per field: it made lag runs 3x
 -- slower than the emulator. The hooks read only the master clock and SP.
 local clock=emu.getMasterClock
 local function cpu_sp()return emu.getCpuState().sp end
 local function on_return(sp,callback)
  local ret=byte(sp+1)+256*byte(sp+2)+65536*byte(sp+3)+1
  local key=ret..':'..sp
  if lag.pending[key]then table.insert(lag.pending[key].callbacks,callback)else lag.pending[key]={sp=sp,ret=ret,callbacks={callback}}end
  if lag.returns[ret]then return end
  lag.returns[ret]=true
  emu.addMemoryCallback(function()
   local nsp=cpu_sp();local now=nil
   for k,call in pairs(lag.pending)do
    if call.ret==ret and nsp==call.sp+3 then lag.pending[k]=nil;now=now or clock();for _,f in ipairs(call.callbacks)do f(now)end end
   end
  end,emu.callbackType.exec,ret,ret)
 end
 emu.addMemoryCallback(function()
  lag.irq_start=clock();lag.irq_in_wait=lag.wait_depth>0
 end,emu.callbackType.exec,L.irq_entry,L.irq_entry)
 emu.addMemoryCallback(function()
  if lag.irq_start then
   local e=(clock()-lag.irq_start)%4294967296
   lag.irq=lag.irq+e;if lag.irq_in_wait then lag.irq_wait=lag.irq_wait+e end;lag.irq_start=nil
  end
 end,emu.callbackType.exec,L.irq_exit,L.irq_exit)
 emu.addMemoryCallback(function()
  local start=clock()
  lag.wait_depth=lag.wait_depth+1
  on_return(cpu_sp(),function(now)lag.wait=lag.wait+(now-start)%4294967296;lag.wait_depth=lag.wait_depth-1 end)
 end,emu.callbackType.exec,L.wait,L.wait)
 emu.addMemoryCallback(function()
  local start=clock();local irq0=lag.irq
  on_return(cpu_sp(),function(now)lag.idle=lag.idle+(now-start)%4294967296;lag.idle_irq=lag.idle_irq+lag.irq-irq0 end)
 end,emu.callbackType.exec,L.idle,L.idle)
 emu.addMemoryCallback(function()lag.loads=lag.loads+1 end,emu.callbackType.exec,L.load,L.load)
 -- Retained-scene state on entry to cs_native_sprite_prepare (first entry of the
 -- update): cache valid, jobs changed, OBJ rows awaiting upload, flash, crossfade.
 lag.pstate='-'
 if L.prepare and L.cache_valid then
  emu.addMemoryCallback(function()
   if lag.pstate=='-' then
    lag.pstate=string.format('v%dc%dd%df%dx%d',byte(L.cache_valid),byte(L.jobs_changed),word(L.dirty_rows),byte(L.flash),byte(L.cross))
   end
  end,emu.callbackType.exec,L.prepare,L.prepare)
 end
 -- Scene cache diagnostics: the first code address that invalidated the retained
 -- scene in this update (a write of 1 to scene_jobs_changed), and job counts.
 lag.inval=0
 if L.jobs_changed then
  local function invalidated(_,value)
   if lag.inval==0 and(value&255)==1 then local c=emu.getCpuState();lag.inval=c.pc+65536*c.k end
  end
  emu.addMemoryCallback(invalidated,emu.callbackType.write,L.jobs_changed,L.jobs_changed)
  if L.jobs_changed<8192 then emu.addMemoryCallback(invalidated,emu.callbackType.write,0x7e0000+L.jobs_changed,0x7e0000+L.jobs_changed)end
 end
 for _,p in ipairs(L.parts or{})do
  local name=p[1];local depth=0
  emu.addMemoryCallback(function()
   local start=clock()
   depth=depth+1
   on_return(cpu_sp(),function(now)depth=depth-1;if depth==0 then lag.parts[name]=lag.parts[name]+(now-start)%4294967296 end end)
  end,emu.callbackType.exec,p[2],p[2])
 end
 emu.addMemoryCallback(function()
  local st={masterClock=clock()}
  if lag.rows and lag.prev and phase=='script' and lag.count<sc.lag then
   local elapsed=(st.masterClock-lag.prev)%4294967296
   local work=elapsed-lag.wait+lag.irq_wait+(lag.idle-lag.idle_irq)
   -- Demand (no idle audio poll) splits the flat profile, as gfx_sweep.py counts.
   lag.count=lag.count+1;lag.last_work=elapsed-lag.wait+lag.irq_wait
   local parts={}
   for i,n in ipairs(lag.part_names)do parts[i]=tostring(lag.parts[n])end
   lag.rows:write(string.format('%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d',lag.count,frame,word(cfg.stageID),elapsed,lag.wait,lag.irq_wait,lag.idle,lag.idle_irq,work,
    frame-lag.prev_field,lag.loads,v('cs_map_active'),v('cs_inventory_active'),v('tscState'),v('cs_fade_mode'),lag.irq-lag.irq_wait)
    ..string.format(',%d,%d,%d,%d,%s,%d',lag.inval,L.job_count and byte(L.job_count)or -1,L.last_job_count and byte(L.last_job_count)or -1,
     L.reused and(word(L.reused)-(lag.reused_prev or word(L.reused)))or -1,lag.pstate,byte(0x0207))
    ..string.format(',%d,%d',byte(0x02c0),byte(0x0224))
    ..(#parts>0 and(','..table.concat(parts,','))or'')..'\n')
  end
  -- --scene-log: the submitted groups and jobs of the update that just ended.
  if L.jobs and lag.rows and lag.prev and phase=='script' then
   if not lag.scene_log then lag.scene_log=assert(io.open(case..'/scene.txt','w'))end
   local parts={}
   for g=0,byte(L.group_count)-1 do
    local base=L.groups+3*g;local start,count,prio=byte(base),byte(base+1),byte(base+2)&3
    local js={}
    -- sprite.frame@x,y (x/y are signed words at +6/+8 of a 14-byte DrawJob)
    for j=start,start+count-1 do local jb=L.jobs+14*j;local x,y=word(jb+6),word(jb+8);if x>=32768 then x=x-65536 end;if y>=32768 then y=y-65536 end
     js[#js+1]=string.format('%d.%d@%d,%d',word(jb),word(jb+2),x,y)end
    parts[#parts+1]=prio..':'..table.concat(js,',')
   end
   lag.scene_log:write(lag.count..' '..lag.inval..' '..table.concat(parts,' ')..'\n')
  end
  -- OAM digest of the scene this update presented: x, y, size and the
  -- priority/flip attribute bits per object, in order; tile numbers and
  -- palette slots are left out (cache placement and slot choice may differ
  -- between a rebuilt and an incrementally edited scene of the same picture).
  if L.oam and lag.rows and lag.prev and phase=='script' then
   if not lag.oam_log then lag.oam_log=assert(io.open(case..'/oam.txt','w'))end
   local h=2166136261
   lag.oam_prev=nil
   for i=0,127 do
    local b=L.oam+i*4
    local hi=(byte(L.oam+512+(i>>2))>>((i&3)*2))&3
    -- Objects parked on line 240 are not shown: left out, so that a hidden
    -- object in the middle of the list equals an absent one.
    -- An object equal in every byte to the shown object before it draws the
    -- same pixels again (the HUD's spare digit): left out as well.
    if byte(b+1)~=240 then
     local same=lag.oam_prev and byte(b)==lag.oam_prev[1] and byte(b+1)==lag.oam_prev[2] and byte(b+2)==lag.oam_prev[3] and byte(b+3)==lag.oam_prev[4] and hi==lag.oam_prev[5]
     if not same then
      for _,v in ipairs({byte(b),byte(b+1),byte(b+3)&0xf0,hi})do h=((h~v)*16777619)%4294967296 end
     end
     lag.oam_prev={byte(b),byte(b+1),byte(b+2),byte(b+3),hi}
    end
   end
   lag.oam_log:write(string.format('%d %08x\n',lag.count,h))
   -- CS_OAM_DUMP=1 in the environment: also the shown objects themselves
   -- (oam-full.txt), to find what differs between two builds.
   if os.getenv and os.getenv('CS_OAM_DUMP') then
    if not lag.oam_full then lag.oam_full=assert(io.open(case..'/oam-full.txt','w'))end
    local t={}
    for i=0,127 do
     local b=L.oam+i*4
     if byte(b+1)~=240 then t[#t+1]=string.format('%d,%d,%02x,%d,%03x',byte(b),byte(b+1),byte(b+3),(byte(L.oam+512+(i>>2))>>((i&3)*2))&3,byte(b+2)+256*(byte(b+3)&1))end
    end
    lag.oam_full:write(lag.count..' '..table.concat(t,' ')..'\n')
   end
  end
  -- Update-driven script (lag mode): the held input is a function of the
  -- update count, so every build plays the same game whatever it drops.
  if phase=='script' and lag.rows then
   local s=script[step]
   if s and lag.count-lag.began>=s[2]then
    if s[3]then capture(s[3])end
    step=step+1;lag.began=lag.count;s=script[step]
   end
   held=s and s[1]or{}
  end
  -- The script starts on a fixed update count (150) after the save loaded, on
  -- an update boundary, so every build begins it on the same update.
  if phase=='settle' and v('cs_frontend_active')==0 then
   lag.settle_updates=lag.settle_updates+1
   if lag.settle_updates>=150 then
    settled=word(cfg.stageID)==sc.stage and v('cs_fade_mode')==0
    settle_frame=frame;phase='script';began=frame;step=1;lag.began=lag.count;held=script[1][1]
    if not settled then capture('unsettled')end
   end
  end
  for n in pairs(lag.parts)do lag.parts[n]=0 end
  lag.irq=0;lag.inval=0;lag.pstate='-'
  if L.reused then lag.reused_prev=word(L.reused)end
  -- Optional flat per-PC profile over updates flat_first+1..flat_last (--flat A-B),
  -- split by outcome: flat-over.csv (updates over budget) and flat-within.csv.
  if L.flat_first and lag.rows then
   if lag.flat_cur and lag.count>L.flat_first then
    local over=lag.last_work>L.budget
    local dest=over and lag.flat_over or lag.flat_within
    if over then lag.flat_n[1]=lag.flat_n[1]+1 else lag.flat_n[2]=lag.flat_n[2]+1 end
    for pc,row in pairs(lag.flat_cur)do
     local d=dest[pc];if not d then d={0,0};dest[pc]=d end
     d[1]=d[1]+row[1];d[2]=d[2]+row[2]
    end
    lag.flat_cur={}
   end
   if lag.count==L.flat_first and not lag.flat_cur then
    lag.flat_cur={};lag.flat_over={};lag.flat_within={};lag.flat_n={0,0};lag.flat_pc=nil
    lag.flat_handle=emu.addMemoryCallback(function(address)
     local clock=emu.getMasterClock()
     if lag.flat_pc then
      -- Time inside WaitForVBlank (the wait loop, the idle audio poll and IRQs
      -- taken there) is charged to pc 0: it fills the field, it is not demand.
      local key=lag.wait_depth>0 and 0 or lag.flat_pc
      local row=lag.flat_cur[key];if not row then row={0,0};lag.flat_cur[key]=row end
      row[1]=row[1]+1;row[2]=row[2]+(clock-lag.flat_clock)%4294967296
     end
     lag.flat_pc=address;lag.flat_clock=clock
    end,emu.callbackType.exec,0,0xffffff)
   elseif lag.count==L.flat_last and lag.flat_handle then
    emu.removeMemoryCallback(lag.flat_handle,emu.callbackType.exec,0,0xffffff);lag.flat_handle=nil
    for name,map in pairs({['flat-over']=lag.flat_over,['flat-within']=lag.flat_within})do
     local f=assert(io.open(case..'/'..name..'.csv','w'));f:write('pc,executions,master_clocks\n')
     for pc,row in pairs(map)do f:write(pc..','..row[1]..','..row[2]..'\n')end;f:close()
    end
    local f=assert(io.open(case..'/flat-updates.txt','w'));f:write(string.format('over=%d within=%d\n',lag.flat_n[1],lag.flat_n[2]));f:close()
   end
  end
  lag.prev=st.masterClock;lag.prev_field=frame
  lag.wait=0;lag.irq_wait=0;lag.idle=0;lag.idle_irq=0;lag.loads=0
 end,emu.callbackType.exec,L.begin,L.begin)
end
capture=function(name)
 local f=assert(io.open(case..'/'..name..'.png','wb'));f:write(emu.takeScreenshot());f:close()
 captures[#captures+1]=string.format('{"name":"%s","field":%d,"stage":%d,"x":%d,"y":%d,"tsc":%d,"fade":%d,"dialog":%d}',
  name,frame,word(cfg.stageID),long(cfg.player+cfg.o.x)>>9,long(cfg.player+cfg.o.y)>>9,v('tscState'),v('cs_fade_mode'),v('cs_dialog_visible'))
end
local function counters()
 return {video=v('cs_video_faults'),missing=word(cfg.cs_native_sprite_missing),palette=word(cfg.cs_native_sprite_palette_failures),
  dropped=word(cfg.cs_native_sprite_dropped),audio=byte(0x2c3)}
end
local function finish(status,why)
 if finished then return end;finished=true
 if status~='done' then capture('end-'..status)end
 local c=counters();local fl={}
 for k,n in pairs(c)do fl[#fl+1]=string.format('"%s":%d',k,n)end
 local f=assert(io.open(case..'/result.json','w'))
 f:write(string.format('{"status":"%s","reason":"%s","target_stage":%d,"final_stage":%d,"fields":%d,"settled_field":%s,"health":%d,"counters":{%s},"first_fault":%s,"captures":[%s],"timings":{%s}}\n',
  status,why,sc.stage,word(cfg.stageID),frame,settle_frame and tostring(settle_frame)or'null',word(cfg.player+cfg.o.health),
  table.concat(fl,','),first_fault or'null',table.concat(captures,','),table.concat(timings,',')))
 f:close();if trace_file then trace_file:close()end
 if lag and lag.rows then lag.rows:close();lag.rows=nil end
 if lag and lag.scene_log then lag.scene_log:close();lag.scene_log=nil end
 if lag and lag.oam_log then lag.oam_log:close();lag.oam_log=nil end
 if lag and lag.oam_full then lag.oam_full:close();lag.oam_full=nil end
 emu.stop(0)
end
-- Script after the stage settled: {buttons, fields, capture name[, until, timeout, timing name]}
-- A step with 'until' holds its buttons for 'fields', then waits for the
-- condition (at most 'timeout' fields) and records that wait as a timing.
local function map_visible()return v('cs_map_active')==1 and not emu.getState()['ppu.forcedBlank']end
local function map_open()return v('cs_map_presented')==1 and not emu.getState()['ppu.forcedBlank']end
local function map_closed()return v('cs_map_active')==0 and not emu.getState()['ppu.forcedBlank']end
script={
 {{},1,'entry'},
 {{right=true},50,nil},{{},10,'right'},
 {{left=true},100,nil},{{},10,'left'},
 {{a=true},16,nil},{{},2,'jump-air'},{{},30,nil},
 {{b=true},6,nil},{{},2,'shoot'},{{},20,nil},
 {{select=true},4,nil,map_visible,400,'map_visible'},{{},0,nil,map_open,400,'map_reveal'},{{},20,'map'},
 {{select=true},4,nil,map_closed,300,'map_close'},{{},50,'after-map'},
 {{start=true},2,nil},{{},70,'inventory'},{{start=true},2,nil},{{},60,'end'},
}
-- Long mode: run toward the set piece shooting, jump now and then (which also
-- advances text), and capture every 60 fields for about 20 seconds.
if sc.long then
 script={{{},1,'entry'}}
 for i=1,sc.long do
  local dir=(i%6==0)and'left'or'right'
  script[#script+1]={{[dir]=true,b=(i%2==0)},40,nil}
  script[#script+1]={{a=true,b=true},8,nil}
  script[#script+1]={{b=true},12,string.format('t%02d',i)}
 end
end
-- Lag mode: the long-mode pattern repeated until sc.lag updates were measured,
-- capturing every 120 fields.
if lag then
 script={{{},1,'entry'}}
 for i=1,200 do
  local dir=(i%6==0)and'left'or'right'
  -- --talk: first press Down (talk/interact, doors), which starts events such
  -- as the Storehouse cutscene before Toroko's fight; then the usual cycle.
  if sc.talk then script[#script+1]={{down=true},4,nil};script[#script+1]={{},6,nil}end
  script[#script+1]={{[dir]=true,b=(i%2==0)},40,nil}
  script[#script+1]={{a=true,b=true},8,nil}
  script[#script+1]={{b=true},12,(i%2==0)and string.format('t%03d',i)or nil}
 end
end
local function page(n)return v('cs_frontend_active')==1 and v('cs_frontend_page')==n and v('cs_frontend_pending')==0 and not emu.getState()['ppu.forcedBlank']end
-- CS_DIRECT_PAD=1: the script's input is what the game reads from the pad
-- registers, whenever it reads them. Ordinarily it arrives with the next
-- automatic pad read, so an update that starts between two reads sees it one
-- update later; this removes that difference when comparing game states.
if lag and os.getenv and os.getenv('CS_DIRECT_PAD')then
 local bits={b=0x8000,y=0x4000,select=0x2000,start=0x1000,up=0x800,down=0x400,left=0x200,right=0x100,a=0x80,x=0x40,l=0x20,r=0x10}
 emu.addMemoryCallback(function(address)
  if phase~='script' then return end
  local pad=0
  for k,on in pairs(held or{})do if on then pad=pad|bits[k]end end
  return address&1==1 and pad>>8 or pad&255
 end,emu.callbackType.read,0x4218,0x4219)
end
emu.addEventCallback(function()
 local input={}
 if phase=='title' and frame-began>40 then input.a=true
 elseif phase=='picker' and frame-began>40 and v('cs_frontend_active')==1 then input.a=true
 elseif phase=='script' then input=held end
 emu.setInput(input,0)
end,emu.eventType.inputPolled)
emu.addEventCallback(function()
 if finished then return end
 frame=frame+1
 if frame>sc.limit then finish('timeout','phase '..phase);return end
 -- Song substitution (scenario xt2): when the game's music variable becomes
 -- song_from, write song_to; game.c starts it on its next music check.
 if sc.song_from and cfg.music and byte(cfg.music)==sc.song_from then
  emu.write(cfg.music,sc.song_to,emu.memType.snesMemory)
 end
 if trace_file and phase=='script' then
  -- Audio work flags (sfx_cache.c): port 0 job, MUSIC_WORK, PAGE_WORK, AUDIO_MODE, IRQ busy slots;
  -- job owner and bytes left, streamed effect active/generation and piece in progress.
  trace_file:write(string.format('%d audio_state %d %d %d %d %d owner=%d remaining=%d stream=%d/%d fx_work=%d\n',frame,byte(0x02d0),byte(0x02d0+23),byte(0x0304),byte(0x0224),byte(0x02ae),byte(0x02d1),word(0x02d7),byte(0x022b),byte(0x022d),byte(0x02ff)))
  -- The SPC's effect-ring generation (GameFXGeneration, SPC RAM $FFB4 in the
  -- current driver: out/audio-game-*/spc.sym) and period ($FFB7) next to
  -- the CPU's ($022D): the ring's consumption against its supply.
  trace_file:write(string.format('%d fx_ring spc=%d cpu=%d period=%d\n',frame,emu.read(0xffb4,emu.memType.spcRam),byte(0x022d),emu.read(0xffb7,emu.memType.spcRam)))
  -- The streamed music ring: the SPC's HarnessStreamGeneration (SPC RAM
  -- $1BEA, out/audio-game-*/spc.sym) against the CPU's music_generation,
  -- music_next_half and music_prefill (audio direct page $0200: +53/+6C/+6B).
  trace_file:write(string.format('%d music_ring spc=%d cpu=%d next=%d prefill=%d\n',frame,emu.read(0x1bea,emu.memType.spcRam),byte(0x0253),byte(0x026c),byte(0x026b)))
 end
 if phase~='boot' and phase~='title' and phase~='picker' then
  local c=counters()
  for k,n in pairs(c)do
   if n~=0 and not faults[k]then
    faults[k]=n
    if not first_fault then first_fault=string.format('{"counter":"%s","value":%d,"field":%d,"phase":"%s","last_type":%d,"song":%d,"song_request":%d,"tsc":%d,"fade":%d,"inventory":%d}',k,n,frame,phase,word(cfg.cs_native_sprite_last_type),byte(0x0207),byte(0x02c0),v("tscState"),v("cs_fade_mode"),v("cs_inventory_active"));capture('fault-'..k)end
   end
  end
 end
 if phase=='boot' then
  if frame>200 and page(1)then phase='title';began=frame end
 elseif phase=='title' then
  -- Hold A until the file picker is up (the menu reacts to the press edge).
  if page(2)then phase='picker';began=frame end
  if frame-began>600 then finish('failed','file picker did not open')end
 elseif phase=='picker' then
  if v('cs_frontend_active')==0 then phase='settle';began=frame end
  if frame-began>900 then finish('failed','save did not load')end
 elseif phase=='settle' then
  if sc.burst and (frame-began)%sc.burst==0 then capture(string.format('burst-%04d',frame-began))end
  local ok=word(cfg.stageID)==sc.stage and not emu.getState()['ppu.forcedBlank']and v('cs_fade_mode')==0
  if ok then settle_count=settle_count+1 else settle_count=0 end
  -- Lag mode starts the script in the update callback instead.
  if lag then return end
  if settle_count>=30 or frame-began>900 then
   settled=settle_count>=30;settle_frame=frame;phase='script';began=frame;step=1
   if lag then lag.began=lag.count;held=script[1][1]end
   if not settled then capture('unsettled')end
  end
 elseif phase=='script' then
  local s=script[step]
  if lag then
   -- Stepped per update in the cs_native_sprite_begin callback.
   if lag.count>=sc.lag then finish('done','ok')elseif not script[step]then finish('short','script ended before enough updates')end
   return
  end
  if not s then finish(lag and'short'or'done',lag and'script ended before enough updates'or'ok');return end
  held=s[1]
  if frame-began>=s[2]then
   if s[4]then
    held={}
    local done=s[4]()
    if done or frame-began>=s[2]+s[5]then
     timings[#timings+1]=string.format('"%s":%s',s[6],done and tostring(frame-began)or'null')
    else return end
   end
   if s[3]then capture(s[3])end
   step=step+1;began=frame
  end
 end
end,emu.eventType.endFrame)

-- Optional debug hooks (--extra-lua): the file gets the config, the case folder and a field getter.
if cfg.extra then assert(loadfile(cfg.extra))(cfg,case,function()return frame end,function()return phase end) end
