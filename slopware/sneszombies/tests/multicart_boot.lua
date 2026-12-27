local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/multicart/symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local f,phase,resetAt=0,'menu',0;local logs={};local zCode=false;local dCode=false;local zTick,zFrame,zX=0,0,0;local digAt=0;local finished=false
local control,brightness,nmis=0,0,0
local audioExact=false
emu.addMemoryCallback(function(a,v)control=v end,emu.callbackType.write,0x4200,0x4200,cpu)
emu.addMemoryCallback(function(a,v)brightness=v end,emu.callbackType.write,0x2100,0x2100,cpu)
emu.addMemoryCallback(function()nmis=nmis+1 end,emu.callbackType.exec,0x7e0000+s.dig_NMI,0x7e0000+s.dig_NMI,cpu)
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function shot(n)local h=assert(io.open(root..'/build/multicart/'..n..'.png','wb'));h:write(emu.takeScreenshot());h:close()end
local function finish(message)if finished then return end;finished=true;local h=assert(io.open(root..'/build/multicart/boot-result.txt','w'));h:write(table.concat(logs,'\n')..'\n'..message);h:close();emu.stop(message:sub(1,4)=='PASS'and 0 or 1)end
local function check(ok,msg)assert(ok,msg);logs[#logs+1]='PASS '..msg end
local function code_matches(file,base)
 local h=assert(io.open(root..'/build/multicart/'..file,'rb'));local b=h:read('*a');h:close();for i=1,#b do assert(r(base+i-1)==b:byte(i),'WRAM code differs at '..i)end
end
emu.write(0x700000,0,cpu)
emu.addMemoryCallback(function()
 if r(0x1d01)~=2 or not dCode or audioExact then return end
 local ok,err=pcall(function()
  local h=assert(io.open(root..'/vendor/diggame/audio/build/payload.bin','rb'));local data=h:read('*a');h:close()
  for i=1,#data do local address=i<=208 and 0x20+i-1 or 0x200+i-209;assert(emu.read(address,emu.memType.spcRam)==data:byte(i),'SPC payload differs at '..i)end
 end)
 if not ok then finish('FAIL '..tostring(err))else audioExact=true end
end,emu.callbackType.exec,512,512,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function()local ok,err=pcall(function()code_matches('dig-code.bin',0x7e2800);code_matches('dig-constants.bin',0x7e0000+s.mc_dig_constants)end);if not ok then finish('FAIL '..err)end;dCode=true end,emu.callbackType.exec,s.mc_dig_code_ready,s.mc_dig_code_ready,cpu)
emu.addEventCallback(function()
 local pad={}
 if phase=='menu' then pad={a=f>=30 and f<35}
 elseif phase=='zombie-title' then pad={start=f>=190 and f<196}
 elseif phase=='zombie-play' then pad={right=true,y=true}
 elseif phase=='dig-menu' then local n=f-resetAt;pad={down=n>=30 and n<33,a=n>=36 and n<40}
 elseif phase=='dig-title' then pad={start=true}
 elseif phase=='dig-play' then pad={right=true,y=true}end
 emu.setInput(pad,0,0)
end,emu.eventType.inputPolled)
emu.addEventCallback(function()
 if finished then return end
 local ok,err=pcall(function()
 f=f+1;assert(f<2200,'boot timeout phase '..phase)
 if f%60==0 then local st=emu.getState();local h=assert(io.open(root..'/build/multicart/boot-debug.txt','w'));h:write('frame='..f..' phase='..phase..' boot='..r(0x1d01)..' choice='..r(0x1d00)..' pc='..st['cpu.pc']..' bank='..st['cpu.k']..' digBoot='..r(s.dig_boot_stage)..' control='..control..' bright='..brightness..' nmis='..nmis..' dbr='..st['cpu.dbr']..' d='..st['cpu.d']..' frameCount='..u(s.dig_frame_count)..' last='..u(s.dig_last_frame or s.dig_frame_count));h:close()end
 if phase=='menu' and f==20 then
  check(r(0x1d01)==0,'startup selection menu');shot('startup-menu');local word=emu.read(0xd000+(6*32+8)*2,emu.memType.snesVideoRam)+256*emu.read(0xd001+(6*32+8)*2,emu.memType.snesVideoRam);check(word%1024==83,'menu text present in actual VRAM')
 elseif phase=='menu' and f==180 then
  code_matches('zombies-code.bin',0x7e8000);zCode=true;check(r(0x1d01)==1 and zCode,'Zombies selected with unchanged resident gameplay code');check(r(s.g+o.scene)==0,'Zombies title boots');check(r(s.ready)==1,'Zombies SPC handshake');shot('zombies-title');phase='zombie-title'
 elseif phase=='zombie-title' and f>=210 and r(s.g+o.scene)==1 then phase='zombie-play';zTick=u(s.g+o.tick);zFrame=f;zX=u(s.g+o.p+o.p_x)
 elseif phase=='zombie-play' and f-zFrame>=180 then
  check((u(s.g+o.tick)-zTick)%65536>=88,'Zombies keeps 30 updates/s in opening play');check(u(s.g+o.p+o.p_x)~=zX,'Zombies movement after overlay restoration');shot('zombies-play');phase='dig-menu';resetAt=f;emu.reset()
 elseif phase=='dig-menu' and f-resetAt>80 and r(0x1d01)==2 then phase='dig-boot'
 elseif phase=='dig-boot' and dCode and r(s.dig_boot_stage)>=3 and r(s.dig_audio_ready)==1 then
  check(r(0x1d00)==1 and dCode,'Diggy selected and full code restored');check(audioExact,'all 62181 SPC payload bytes restored exactly before execution');check(r(s.dig_g+22)==0,'Diggy title boots');shot('diggy-title');phase='dig-title';digAt=f
 elseif phase=='dig-title' and r(s.dig_g+22)==1 and f>digAt+4 then phase='dig-play';digAt=f;zTick=u(s.dig_g+14);zX=u(s.dig_g)
 elseif phase=='dig-play' and f-digAt>=180 then
  check((u(s.dig_g+14)-zTick)%65536>=85,'Diggy keeps 30 updates/s in opening play');check(u(s.dig_g)~=zX,'Diggy movement/mining');shot('diggy-play');finish('PASS both games boot, decompress byte-exactly, run with sound and sustain opening gameplay cadence in one 512 KiB LoROM')
 end
 end)
 if not ok then shot('boot-failure');finish('FAIL '..tostring(err))end
end,emu.eventType.endFrame)
