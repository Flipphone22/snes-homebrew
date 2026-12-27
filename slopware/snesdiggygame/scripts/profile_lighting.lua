-- Fixed fixtures measure emulated work, independent of host emulator speed.
local output=os.getenv('DIGGY_OUTPUT')
local sym=dofile(output..'/symbols.lua')
local cpu=emu.memType.cpu
local function r(a) return emu.read(a,cpu) end
local function w(a,v) emu.write(a,v,cpu) end
local function u16(a) return r(a)+256*r(a+1) end
local function put16(a,v) w(a,v%256);w(a+1,math.floor(v/256)) end
local g=sym.g
local cases={
  {name='starter moving',lamp=1,torches=0,minTicks=85},
  {name='maximum stationary',lamp=6,torches=0,still=true,minTicks=88},
  {name='maximum moving',lamp=6,torches=0,minTicks=85},
  {name='maximum moving + 8 torches',lamp=6,torches=8,minTicks=78},
  {name='maximum moving + 32 torches',lamp=6,torches=32,minTicks=78},
  {name='maximum scrolling + 8 torches',lamp=6,torches=8,scroll=true,minTicks=68},
  {name='maximum scrolling down + 8 torches',lamp=6,torches=8,scroll=true,down=true,minTicks=68},
  {name='daylight edge scrolling',lamp=6,torches=8,scroll=true,surface=true,minTicks=82},
}
local f,pad,report,finished=0,{},{},false
local bootFrames=0
local case,startTicks,beginCycle,work,workMax,workCount,dmaError
local maskChecks=0
local checkedRows={}
local function log(s) report[#report+1]=s;emu.log(s) end
local function finish(s)
  if finished then return end
  finished=true
  log(s);local p=io.open(output..'/profile.txt','w');p:write(table.concat(report,'\n'));p:close()
  emu.stop(s:sub(1,4)=='PASS' and 0 or 1)
end
-- Independent reference: original player-first composition, from decoded
-- stamps, compared word-for-word (including flip bits) with the optimized map.
emu.addMemoryCallback(function(a,v)
  if finished or v~=1 or not case then return end
  local first=math.floor(u16(sym.camera_y)/16)
  if maskChecks>=3 and checkedRows[first] then return end
  checkedRows[first]=true
  local day=math.max(0,math.min(32,14-first*2))
  local dark=u16(sym.light_dark)
  local expected={}
  for i=0,1023 do expected[i]=0x1400+(i<day*32 and 0 or dark) end
  local function stamp(px,py,radius)
    local side=(radius+1)*4+1
    local left=math.floor(px/8)-(radius+1)*2
    local top=math.floor(py/8)-(radius+1)*2
    local variant=(radius-1)*4+math.floor(py%8/4)*2+math.floor(px%8/4)
    local base=0x7f6000+u16(sym.light_offsets+variant*2)
    for y=math.max(day,top),math.min(31,top+side-1) do
      for x=math.max(0,left),math.min(31,left+side-1) do
        local entry=u16(base+((y-top)*side+x-left)*2)
        local at=y*32+x
        if entry%1024~=dark and entry%1024<=expected[at]%1024 then expected[at]=entry end
      end
    end
  end
  stamp(math.floor((u16(g)+8)/4)*4,math.floor((u16(g+2)+9)/4)*4-first*16,
        u16(g+8)>0 and 2+r(g+26) or 1)
  for at=0,255 do
    local t=r(sym.view_tiles+at)
    if t==48 or (t==112 and first+math.floor(at/16)>=6) then
      stamp(at%16*16+8,math.floor(at/16)*16+8,t==48 and 4 or 2)
    end
  end
  for i=0,1023 do
    if u16(0x7f5000+i*2)~=expected[i] then
      finish('FAIL mask differs from player-first reference at '..i);return
    end
  end
  maskChecks=maskChecks+1
end,emu.callbackType.write,sym.light_upload)
emu.addMemoryCallback(function(a,v)
  local c=emu.getState()['cpu.cycleCount']
  if v==1 then beginCycle=c end
  if v==2 and beginCycle and case then
    local elapsed=c-beginCycle
    work=work+elapsed;workCount=workCount+1;workMax=math.max(workMax,elapsed)
  end
end,emu.callbackType.write,sym.perf_stage)
local function checkBlank()
  local state=emu.getState()
  if not state['ppu.forcedBlank'] and state['ppu.scanline']<225 then dmaError='Transfer outside VBlank' end
end
emu.addMemoryCallback(checkBlank,emu.callbackType.write,0x420b)
emu.addMemoryCallback(checkBlank,emu.callbackType.write,0x210e)
emu.addEventCallback(function() emu.setInput(pad,0) end,emu.eventType.inputPolled)
emu.addEventCallback(function()
  if finished then return end
  local ok,err=pcall(function()
    if f==0 and r(sym.boot_stage)~=4 then
      bootFrames=bootFrames+1
      assert(bootFrames<600,'audio/graphics boot timeout')
      return
    end
    f=f+1
    if f>180 then
      local sp=emu.getState()['cpu.sp']
      if sp<0x1d00 or sp>0x1fff then error('Hardware stack escaped its reserved range') end
    end
    if f==180 then pad={start=true} elseif f==210 then pad={} end
    if f<600 then return end
    local index=math.floor((f-600)/240)+1
    local phase=(f-600)%240
    local fixture=cases[index]
    if not fixture then finish('PASS lighting profile');return end
    if phase==0 then
      case=nil;pad={}
      for y=0,80 do for x=0,15 do w(0x7f0000+y*16+x,49) end end
      for i=0,fixture.torches-1 do
        w(0x7f0000+((fixture.surface and 8 or 45)+math.floor(i/8)*2)*16+(i%8)*2,48)
      end
      put16(g,130);put16(g+2,fixture.surface and 146 or 802)
      put16(g+4,0);put16(g+6,u16(g+2))
      put16(g+8,100);w(g+22,1);w(g+26,fixture.lamp);w(g+81,1)
    elseif phase==60 then
      case=fixture;startTicks=u16(g+14);work=0;workMax=0;workCount=0;maskChecks=0;checkedRows={}
    elseif phase==239 then
      local ticks=(u16(g+14)-startTicks)%65536
      log(fixture.name..': '..ticks..' ticks / 179 video frames; render cycles avg '..
          math.floor(work/math.max(1,workCount))..', max '..workMax..'; reference checks '..maskChecks)
      if not fixture.still and maskChecks<3 then error('Insufficient mask reference checks') end
      if ticks<fixture.minTicks then error('Lighting frame-budget regression: '..fixture.name) end
      local p=io.open(output..'/case-'..index..'.png','wb');p:write(emu.takeScreenshot());p:close()
      if dmaError then error(dmaError) end
      case=nil;pad={}
    end
    if phase>=60 and phase<239 and not fixture.still then
      if fixture.scroll then pad=fixture.down and {down=true} or {up=true}
      elseif u16(g)>208 then pad={left=true}
      elseif u16(g)<48 or not (pad.left or pad.right) then pad={right=true} end
    end
  end)
  if not ok then
    local p=io.open(output..'/failure.png','wb');p:write(emu.takeScreenshot());p:close()
    local state=emu.getState()
    log('frame '..f..', game state '..r(g+22)..', stage '..r(sym.perf_stage)..
        ', PC '..tostring(state['cpu.pc'])..', DBR '..tostring(state['cpu.dbr']))
    finish('FAIL '..tostring(err))
  end
end,emu.eventType.endFrame)
