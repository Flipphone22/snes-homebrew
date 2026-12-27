local root=os.getenv('SNES_ZOMBIES_ROOT')
local out=root..'/build/no-sram/'
local s=dofile(out..'symbols.lua')
local cpu=emu.memType.cpu
local present=os.getenv('OPTIONAL_SRAM')=='1'
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function dword(a,v)for i=0,3 do w(a+i,math.floor(v/256^i))end end
local function n32(a)return u(a)+65536*u(a+2)end
local frame,resetAt,writesAtTitle=0,0,0
local rawWrites=0
local seed=dofile(out..'seed.lua')
if present then for i=0,31 do w(0x700000+i,seed[i+1])end end
for _,bank in ipairs({0,0x7e0000,0x800000})do
 local a=s.raw_sram_write+bank
 emu.addMemoryCallback(function()rawWrites=rawWrites+1 end,emu.callbackType.exec,a,a,cpu)
end
local function finish(ok,msg)
 local f=assert(io.open(out..(present and'provided-result.txt'or'absent-result.txt'),'w'))
 f:write((ok and'PASS 'or'FAIL ')..msg..' raw-writes='..rawWrites);f:close();emu.stop(ok and 0 or 1)
end
emu.addEventCallback(function()
 local t=resetAt>0 and frame-resetAt or frame
 emu.setInput({a=t>=30 and t<36},0,0)
end,emu.eventType.inputPolled)
emu.addEventCallback(function()
 local ok,err=pcall(function()
  frame=frame+1;assert(frame<900,'storage fixture timeout')
  if frame==180 then
   assert(r(0x1d01)==1 and r(s.g+20)==0,'Zombies title must boot without requiring storage')
   assert(r(s.optional_sram_available)==(present and 1 or 0),'optional storage detection')
   if present then
    assert(n32(s.g+3588)==12345 and r(s.g+22)==7,'existing save must load')
    for i=0,31 do assert(r(0x700000+i)==seed[i+1],'probe altered original save byte '..i)end
   else assert(n32(s.g+3588)==0 and r(s.g+22)==0,'absent storage must retain defaults')end
   writesAtTitle=rawWrites
   dword(s.g+3588,54321);w(s.g+3585,1)
  elseif frame==240 then
   if present then
    assert(rawWrites>writesAtTitle and n32(0x700014)==54321,'optional save must write when provided')
    resetAt=frame;emu.reset()
   else
    assert(rawWrites==writesAtTitle,'failed probe must suppress subsequent storage writes')
    assert(n32(s.g+3588)==54321,'records must still work in ordinary WRAM')
    finish(true,'no SRAM requested/provided; title and session records work; later SRAM writes suppressed')
   end
  elseif present and frame==420 then
   assert(r(0x1d01)==1 and r(s.optional_sram_available)==1,'provided storage must be detected again after reset')
   assert(n32(s.g+3588)==54321,'optional storage must survive reset')
   finish(true,'provided SRAM detected; original save preserved; new save loaded after reset')
  end
 end)
 if not ok then finish(false,tostring(err))end
end,emu.eventType.endFrame)
