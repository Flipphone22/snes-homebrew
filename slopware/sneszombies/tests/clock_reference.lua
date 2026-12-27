local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local frame,case,beginFrame=0,0,0;local rates={15,30,60};local lines={};local pauseTick=nil;local pauseFrame=nil
local function w(a,v)emu.write(a,v%256,cpu)end
local function r(a)return emu.read(a,cpu)end
local function u(a)return r(a)+r(a+1)*256 end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function finish(message)local f=assert(io.open(root..'/build/clock-reference-result.txt','w'));f:write(message..'\n'..table.concat(lines,'\n'));f:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)end
local function guard(fn)return function(...)local ok,e=pcall(fn,...);if not ok then finish('FAIL '..tostring(e))end end end
local function setup()
 for i=0,o.size-1 do w(s.g+i,0)end
 for i=0,14 do w(s.g+o.settings+i,r(s.default_settings+i))end
 w(s.g+o.scene,1);w(s.g+o.settings+o.s_speed,case-1);w(s.g+o.p+o.p_hp,100);word(s.g+o.p,256);word(s.g+o.p+2,192);word(s.g+o.combo,1);word(s.g+o.peak,1);w(s.g+o.intermission,250);word(s.g+o.remaining,1);w(s.g+o.dirty,1)
 beginFrame=frame
end
w(0x700000,0)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addMemoryCallback(guard(function(a,v)
 if v==1 and frame>=200 and case==0 then case=1;setup()end
end),emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.addEventCallback(guard(function()
 frame=frame+1;assert(frame<3000,'clock timeout')
 if case>=1 and case<=3 then
  w(s.g+o.intermission,250)
  if frame-beginFrame>=600 then
   local ticks=u(s.g+o.tick);assert(math.abs(ticks-rates[case]*10)<=3,'speed '..case..' ticks '..ticks);lines[#lines+1]='speed '..case..': '..ticks..' updates/600 video frames'
   case=case+1;if case<=3 then setup()else pauseTick=ticks;pauseFrame=frame;w(s.g+o.scene,2)end
  end
 elseif case==4 and frame-pauseFrame>=240 then
  assert(u(s.g+o.tick)==pauseTick,'pause advanced simulation');w(s.g+o.scene,1);case=5;beginFrame=frame;pauseTick=u(s.g+o.tick)
 elseif case==5 then
  w(s.g+o.intermission,250)
  if frame-beginFrame>=120 then local ticks=(u(s.g+o.tick)-pauseTick)%65536;assert(math.abs(ticks-120)<=3,'resume accumulated pause debt '..ticks);finish('PASS 15/30/60 Hz hardware-clock cadences, pause freeze and resume without catch-up debt')end
 end
end),emu.eventType.endFrame)
