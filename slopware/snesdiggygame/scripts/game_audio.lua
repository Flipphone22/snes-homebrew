local out=os.getenv('DEEP_AUDIO_OUTPUT');local run=os.getenv('DEEP_AUDIO_RUN')
local sym=dofile(out..'/symbols.lua');local spc=dofile(out..'/spc-symbols.lua')
local off=dofile(out..'/offsets.lua');local g=sym.g
local function r(a)return emu.read(a,emu.memType.cpu)end
local function w(a,v)emu.write(a,v,emu.memType.cpu)end
local function sr(a)return emu.read(a,emu.memType.spcRam)end
local function r16(a)return r(a)+256*r(a+1)end
local function s16(a)return sr(a)+256*sr(a+1)end
local function put(a,v)w(a,v%256);w(a+1,math.floor(v/256)%256)end
local frame,start,readyCycle=0,nil,nil
local pad,seen,report={},{},{}
local portsCount,baseCount=0,0
local firstBase,lastBase,dmaError
local ports=assert(io.open(out..'/host-ports.csv','w'));ports:write('half_cycle,port,value\n')
local function check(ok,msg)assert(ok,msg);report[#report+1]='PASS '..msg end
local function tile(x,y,t)w(0x7f0000+y*16+x,t);w(0x7f2800+y*16+x,0)end
local function position(row)
  for y=row-1,row+1 do for x=0,15 do tile(x,y,254)end end
  tile(8,row,18);put(g+off.x,130);put(g+off.y,row*16+2)
  put(g+off.vy,0);put(g+off.fall_y,row*16+2);w(g+off.state,1);w(g+off.dirty,1)
end
emu.addMemoryCallback(function(a,v)
  if v==1 and not readyCycle then readyCycle=emu.getState()['spc.cycle']end
end,emu.callbackType.write,0xf7,0xf7,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
  if readyCycle then ports:write(table.concat({emu.getState()['spc.cycle']-readyCycle,a%4,v},',')..'\n');portsCount=portsCount+1 end
end,emu.callbackType.write,0x2140,0x2143,emu.cpuType.cpu,emu.memType.cpu)
emu.addMemoryCallback(function()
  if not readyCycle then return end
  local now=emu.getState()['spc.cycle'];firstBase=firstBase or now;lastBase=now;baseCount=baseCount+1
end,emu.callbackType.write,spc.tick,spc.tick,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()
  local st=emu.getState()
  if not st['ppu.forcedBlank'] and st['ppu.scanline']<225 then dmaError=true end
end,emu.callbackType.write,0x420b)
emu.addEventCallback(function()emu.setInput(pad,0)end,emu.eventType.inputPolled)
local function scene(n)check(sr(spc.machine_scene)==n,'scene '..n);check(sr(spc.machine_flags)==0,'scene stops machines')end
local function finish(ok,msg)
  ports:close()
  report[#report+1]=(ok and 'PASS ' or 'FAIL ')..msg
  local f=assert(io.open(out..'/result.txt','w'));f:write('run='..run..'\n'..table.concat(report,'\n'));f:close()
  f=assert(io.open(out..'/port-capture.json','w'))
  f:write('{"ready_half_cycle":'..tostring(readyCycle or 0)..',"duration_half_cycles":'..tostring(emu.getState()['spc.cycle']-(readyCycle or 0))..',"port_writes":'..portsCount..'}\n');f:close()
  f=assert(io.open(out..'/audio-state.json','w'))
  f:write('{"max_pending":'..s16(spc.max_pending_ticks)..',"max_elapsed":'..sr(spc.max_elapsed)..',"base_count":'..baseCount..',"base_half_cycles":'..((lastBase or 0)-(firstBase or 0))..',"commands":'..portsCount/4 ..',"sfx_started":'..sr(spc.sfx_started)..',"timeouts":'..r(sym.audio_timeouts)..',"overflow":'..r(sym.audio_overflow)..'}\n');f:close()
  emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
  frame=frame+1
  if not start then
    if r(sym.boot_stage)==4 and r(sym.audio_ready)==1 then start=frame end
    if frame>600 then finish(false,'boot timeout')end
    return
  end
  local ok,msg=pcall(function()
    local e=frame-start
    for c=0,1 do if sr(spc.context_enabled+c)==1 then seen[3-sr(spc.context_song+c)]=true end end
    for a=0xf600,0xf61f do assert(sr(a)==0xa5,'SPC stack guard')end
    assert(not dmaError,'DMA during active picture')
    assert(r(sym.audio_ready)==1 and r(sym.audio_timeouts)==0 and r(sym.audio_overflow)==0,'transport health')
    if e==60 then scene(4);check(seen[0],'title starts My Street');pad={start=true}
    elseif e==90 then pad={}
    elseif e==300 then
      check(r(g+off.state)==1,'Start enters game');scene(0)
      position(120);put(g+off.depth,600)
    elseif e==600 then
      check(s16(spc.depth_row)==120 and r16(g+off.depth)==600,'current depth ignores deepest record')
      check(sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'first overlap plays two contexts');position(200)
    elseif e==900 then check(s16(spc.depth_row)==200 and seen[1],'7basement at depth');position(300)
    elseif e==1200 then check(sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'second overlap');position(380)
    elseif e==1500 then check(seen[2],'devhell1 at depth');position(480)
    elseif e==1800 then check(sr(spc.context_enabled)==1 and sr(spc.context_enabled+1)==1,'third overlap');position(550)
    elseif e==2100 then
      check(seen[3] and s16(spc.depth_row)==550,'devhell2 at depth');position(300)
      w(g+off.drill,1);w(g+off.jet_booster,1);pad={y=true,right=true}
    elseif e==2180 then check(sr(spc.machine_flags)==1,'held drilling');pad={y=true,right=true,b=true}
    elseif e==2360 then
      check(sr(spc.machine_flags)==3 and sr(spc.loop_id)==2,'jet wins simultaneous held actions')
      check(sr(spc.machine_expirations)==0,'held machines refreshed past watchdog');pad={y=true,right=true}
    elseif e==2440 then check(sr(spc.machine_flags)==1 and sr(spc.loop_id)==1,'jet release resumes drill');pad={start=true}
    elseif e==2450 then pad={}
    elseif e==2500 then scene(2);check(sr(spc.music_gain)==16,'pause ducks music');pad={start=true}
    elseif e==2510 then pad={}
    elseif e==2560 then scene(0);check(sr(spc.music_gain)==32,'resume restores music');pad={x=true}
    elseif e==2570 then pad={}
    elseif e==2620 then scene(2);check(r(g+off.state)==3,'build menu');pad={b=true}
    elseif e==2630 then pad={}
    elseif e==2680 then scene(0);position(520);tile(0,520,112);put(g+off.x,2);w(g+off.stations,8);pad={up=true}
    elseif e==2690 then pad={}
    elseif e==2740 then check(r16(g+off.y)<96 and s16(spc.depth_row)<6,'real station ascends to surface music');pad={up=true}
    elseif e==2750 then pad={}
    elseif e==2800 then check(s16(spc.depth_row)==520,'real return station restores depth');pad={start=true}
    elseif e==2810 then pad={}
    elseif e==2840 then pad={down=true}
    elseif e==2850 then pad={}
    elseif e==2880 then pad={a=true}
    elseif e==2890 then pad={}
    elseif e==2940 then
      check(r(g+off.state)==1 and s16(spc.depth_row)<6,'Retreat returns music to surface');pad={up=true}
    elseif e==2950 then pad={}
    elseif e==3000 then scene(1);check(r(g+off.state)==2 and s16(spc.depth_row)==0,'shop surface music');pad={b=true}
    elseif e==3010 then pad={}
    elseif e==3060 then position(550);w(g+off.state,5);w(g+off.dead_timer,45)
    elseif e==3090 then scene(3);check(sr(spc.music_gain)==16,'death ducks music')
    elseif e==3180 then
      scene(0);position(612);tile(9,612,30);w(g+off.stations,0);pad={y=true,right=true}
    elseif e==3190 then pad={}
    elseif e==3200 then
      check(r(g+off.core_recovered)==1 and r(g+off.state)==6,'core recovery immediately enters victory');pad={}
    elseif e==3210 then pad={}
    elseif e==3240 then scene(5);check(r(g+off.state)==6,'deep core victory scene');pad={start=true}
    elseif e==3250 then pad={}
    elseif e==3300 then
      scene(5);check(r(g+off.state)==6,'skipping recovery keeps victory music on ending card');pad={start=true}
    elseif e==3310 then pad={}
    elseif e==3360 then
      scene(4);check(r(g+off.state)==0 and s16(spc.depth_row)==0,'ending card returns to title music');pad={start=true}
    elseif e==3370 then pad={}
    elseif e==3600 then
      scene(0);check(r(g+off.state)==1,'second new game after tick reset')
      check(sr(spc.errors)==0,'no SPC command errors');check(sr(spc.sfx_started)>0,'game events play SFX')
      check(s16(spc.max_pending_ticks)<=16 and sr(spc.max_elapsed)<12,'SPC timing budget')
      check(math.abs((baseCount-1)-(lastBase-firstBase)/8000)<1,'SPC clock loses no ticks')
      local f=io.open(out..'/gameplay.png','wb');f:write(emu.takeScreenshot());f:close()
      finish(true,'gameplay audio integration')
    end
  end)
  if not ok then finish(false,'frame '..frame..': '..tostring(msg))end
end,emu.eventType.endFrame)
