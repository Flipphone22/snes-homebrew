local root=os.getenv('SNES_ZOMBIES_ROOT')
local finished=false
local function guard(fn)
 return function(...)
  if finished then return end
  local ok,err=pcall(fn,...)
  if not ok then finished=true;local f=assert(io.open(root..'/build/weapon-identity-result.txt','w'));f:write('FAIL '..tostring(err));f:close();emu.stop(1)end
 end
end
local addMemory,addEvent=emu.addMemoryCallback,emu.addEventCallback
emu.addMemoryCallback=function(fn,...)return addMemory(guard(fn),...)end
emu.addEventCallback=function(fn,...)return addEvent(guard(fn),...)end
local s=dofile(root..'/build/symbols.lua');local cpu=emu.memType.cpu
local frame,case,armed,phase=0,0,false,'sprites'
local dirs={{0,-3},{3,-3},{3,0},{3,3},{0,3},{-3,3},{-3,0},{-3,-3}}
local kinds={0,1,2,7,9,11,4,10};local events={1,6,7,8,9}
local samples={2,3,4,1,5};local pitches={0x1400,0x2100,0x680,0x280,0x2900}
local audioCase,issued,heard,heardFrame,dspAddress=1,false,false,0,0;local dsp={};local soundChecks=0
local function w(a,v)emu.write(a,v%256,cpu)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function r(a)return emu.read(a,cpu)end
local function finish()
 finished=true
 local f=assert(io.open(root..'/build/weapon-identity-result.txt','w'))
 f:write('PASS 64 directional projectile/OAM fixtures and 5 distinct SPC sample/pitch key-ons; no extra projectile sprites\n');f:close();emu.stop(0)
end
w(0x700000,0)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()
 frame=frame+1;assert(frame<1300,'weapon identity timeout at '..case..' audio '..audioCase)
 if phase=='audio' and heard and frame-heardFrame>=25 then
  audioCase=audioCase+1;issued=false;heard=false;if audioCase==6 then assert(soundChecks==5);finish()end
 end
end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)dspAddress=v end,emu.callbackType.write,0xf2,0xf2,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
 dsp[dspAddress]=v
 if phase=='audio' and issued and not heard and dspAddress==0x4c and v==1 then
  assert(dsp[4]==samples[audioCase],'wrong weapon BRR source')
  assert(dsp[2]+dsp[3]*256==pitches[audioCase],'wrong weapon pitch')
  assert(dsp[7]==120,'weapon attack gain');soundChecks=soundChecks+1;heard=true;heardFrame=frame
 end
end,emu.callbackType.write,0xf3,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v)
 if frame<180 then return end
 if phase=='audio' then
  if v==14 and not issued then w(s.g+31,events[audioCase]);issued=true end
  return
 end
 if v==3 and not armed then
  case=case+1;for i=0,3785 do w(s.g+i,0)end
  w(s.g+20,1);w(s.g+24,1);w(s.g+3260,1);w(s.g+3257,1)
  word(s.g+25,100);w(s.g+28,250)
  for i=0,1 do word(s.g+1668+i*36,-100);word(s.g+1670+i*36,-100)end
  local kind=kinds[math.floor((case-1)/8)+1];local dir=dirs[(case-1)%8+1];local b=s.g+2796
  word(b,128);word(b+2,100);w(b+4,dir[1]);w(b+5,dir[2]);w(b+6,30);w(b+7,kind);w(b+8,kind==10 and 2 or 0)
  armed=true
 elseif v==4 and armed then
  local kind=kinds[math.floor((case-1)/8)+1];local d=(case-1)%8;local dir=dirs[d+1]
  local orient=dir[1]==0 and 1 or dir[2]==0 and 0 or dir[1]*dir[2]>0 and 2 or 3
  local frameId=kind==0 and 32+orient or kind==1 and 16+orient or kind==2 and 22 or kind==7 and 40+orient or kind==9 and ({60,62,51,61,60,62,51,61})[d+1] or kind==10 and 23 or kind==11 and 46 or 50
  if kind==1 and frameId>=18 then frameId=frameId+30 end
  local tile=math.floor(frameId/8)*32+(frameId%8)*2
  local attr=0x30+math.floor(tile/256)
  if kind==7 then if dir[1]<0 then attr=attr+0xc0 elseif dir[1]==0 and dir[2]<0 then attr=attr+0x80 end end
  assert(r(s.sprites)==1,'projectile must use exactly one OAM slot at case '..case)
  assert(r(s.oam+2)==tile%256 and r(s.oam+3)==attr,'projectile frame/flip at case '..case..': '..r(s.oam+2)..'/'..r(s.oam+3)..' expected '..tostring(tile%256)..'/'..attr)
  armed=false
  if case==64 then
   phase='audio';for i=0,23 do w(s.g+2796+i*11+6,0)end
   word(s.g+1668,128);word(s.g+1670,100);w(s.g+1673,100);w(s.g+20,1);w(s.g+28,250)
  end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
