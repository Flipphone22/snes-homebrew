-- Actual compiled ROM test: controller input, hardware state and screenshots.
local root=os.getenv('DIGGY_ROOT') or '.'
local output=os.getenv('DIGGY_OUTPUT') or root..'/build'
local multiplier=tonumber(os.getenv('DIGGY_ORE_MULTIPLIER') or '1')
local sym=dofile(output..'/symbols.lua')
local cpu=emu.memType.cpu
local f=0
local bootFrames=0
local pad={}
local report={}
local function r(a) return emu.read(a,cpu) end
local function w(a,v) emu.write(a,v,cpu) end
local function u16(a) return r(a)+r(a+1)*256 end
local function put16(a,v) w(a,v%256);w(a+1,math.floor(v/256)) end
local function screenshot(name)
    local p=io.open(output..'/'..name..'.png','wb');p:write(emu.takeScreenshot());p:close()
end
local function log(s) report[#report+1]=s;emu.log(s) end
local function finish(s)
    log(s);local p=io.open(output..'/mesen_result.txt','w');p:write(table.concat(report,'\n'));p:close();emu.stop(s:sub(1,4)=='PASS' and 0 or 1)
end
local function check(ok,s) if not ok then error(s) end log('PASS '..s) end
local startX,startY,startTicks,jumpPeak,oldShade
local crackSeen,debrisSeen={},false
local recoveredY,recoveredX,coreSpriteY,blockedFuel
local function maskShade(x,y)
  local mem=emu.memType.snesVideoRam
  local addr=(0x6800+math.floor(y/8)*32+math.floor(x/8))*2
  local entry=emu.read(addr,mem)+256*emu.read(addr+1,mem)
  local xx,yy=x%8,y%8
  if math.floor(entry/16384)%2==1 then xx=7-xx end
  if math.floor(entry/32768)%2==1 then yy=7-yy end
  local base=0x4000+(entry%1024)*32
  local index=0
  for p=0,3 do
    local byte=emu.read(base+math.floor(p/2)*16+yy*2+p%2,mem)
    index=index+(math.floor(byte/2^(7-xx))%2)*2^p
  end
  return emu.read((80+index)*2,emu.memType.snesCgRam)%32
end
local heardSfx=false
local hudTransfers=0
local walkingFrameSeen=false
local dmaError=nil
local g=sym.g
local function regionFixture(region)
  local rows={132,288,464,588};local row=rows[region+1]
  local best,bx,by=0,0,0
  for yy=row-16,row+16 do
    local length=0
    for xx=1,14 do
      if r(0x7f0000+yy*16+xx)==18 then length=length+1 else length=0 end
      if length>best then best=length;bx=xx-math.floor(length/2);by=yy end
    end
  end
  check(best>=7,'generated chamber exists in region '..region)
  put16(g,bx*16+2);put16(g+2,by*16+2);put16(g+4,0);put16(g+6,by*16+2)
  put16(g+8,160);w(g+26,6);w(g+22,1);w(g+81,1);pad={}
end
local function checkOreBackings()
  local first=math.floor(u16(sym.camera_y)/16);local count=0
  for y=first,first+15 do
    local region=y>496 and 3 or y>336 and 2 or y>176 and 1 or 0
    for x=0,15 do
      local t=r(0x7f0000+y*16+x);local index=nil
      if t>=4 and t<=15 then index=t-4 elseif t>=21 and t<=26 then index=t-9 end
      if index then
        local expected=u16(sym.sprite_tiles+(144+region*18+index)*2)
        local addr=0xc000+(y%16*64+x*2)*2
        local actual=emu.read(addr,emu.memType.snesVideoRam)+256*emu.read(addr+1,emu.memType.snesVideoRam)
        assert(actual==expected,'ore backing does not match world row '..y)
        count=count+1
      elseif t==20 then
        local addr=0xc000+(y%16*64+x*2)*2
        local actual=emu.read(addr,emu.memType.snesVideoRam)+256*emu.read(addr+1,emu.memType.snesVideoRam)
        assert(actual==u16(sym.sprite_tiles+(228+region)*2),'boulder uses wrong regional palette')
      end
    end
  end
  check(count>0,'ore backings match their world rows in hardware VRAM ('..count..' ores)')
end
local function oreBoundaryFixture(seam)
  -- All 18 minerals on both sides of the same seam, including ores outside
  -- their natural spawning range. Keep the real seam and the world ore IDs.
  local ids={4,5,6,7,8,9,10,11,12,13,14,15,21,22,23,24,25,26}
  for i,t in ipairs(ids) do
    local x=1+(i-1)%6;local row=math.floor((i-1)/6)
    w(0x7f0000+(seam-3+row)*16+x,t)
    w(0x7f0000+(seam+1+row)*16+x,t)
  end
  for y=seam-4,seam-1 do for x=7,10 do w(0x7f0000+y*16+x,18) end end
  w(0x7f0000+(seam-1)*16+12,20)
  w(0x7f0000+(seam+1)*16+12,20);w(0x7f0000+(seam+2)*16+12,254)
  put16(g,8*16+2);put16(g+2,(seam-1)*16+2);put16(g+4,0);put16(g+6,(seam-1)*16+2)
  put16(g+8,160);w(g+26,6);w(g+22,1);w(g+81,1);pad={}
end
emu.addMemoryCallback(function()
  if f>=600 and f<660 and r(0x4301)==0x18 and r(0x4304)==0 then
    local source=u16(0x4302)
    if source>=sym.ui_map and source<sym.ui_map+2048 then hudTransfers=hudTransfers+1 end
  end
  local s=emu.getState()
  if not s['ppu.forcedBlank'] and s['ppu.scanline']<225 then
    dmaError='DMA began during active display at scanline '..s['ppu.scanline']
  end
end,emu.callbackType.write,0x420b)
-- The scroll write follows the last DMA, so this checks its completion too.
emu.addMemoryCallback(function()
  local s=emu.getState()
  if not s['ppu.forcedBlank'] and s['ppu.scanline']<225 then
    dmaError='DMA completed outside blanking at scanline '..s['ppu.scanline']
  end
end,emu.callbackType.write,0x210e)
local prevCycle,prevStage=0,0
local totals,counts={},{}
emu.addMemoryCallback(function(a,v)
  local c=emu.getState()['cpu.cycleCount']
  if f>=600 and f<660 then
    totals[prevStage]=(totals[prevStage] or 0)+(c-prevCycle)
    counts[prevStage]=(counts[prevStage] or 0)+1
  end
  prevCycle=c;prevStage=v
end,emu.callbackType.write,sym.perf_stage)
emu.addEventCallback(function() emu.setInput(pad,0) end,emu.eventType.inputPolled)
emu.addEventCallback(function()
  local ok,err=pcall(function()
    if f==0 and r(sym.boot_stage)~=4 then
      bootFrames=bootFrames+1
      assert(bootFrames<600,'audio/graphics boot timeout')
      return
    end
    f=f+1
    if f>600 and f<650 and emu.read(2,emu.memType.snesSpriteRam)==2 then walkingFrameSeen=true end
    if f>180 then
      local sp=emu.getState()['cpu.sp']
      if sp<0x1d00 or sp>0x1fff then error('Hardware stack escaped its reserved range') end
    end
    if f>=780 and f<1200 then
      local s=emu.getState()
      for v=6,7 do if (s['spc.dsp.voices['..v..'].envVolume'] or 0)>0 then heardSfx=true end end
    end
    if f==180 then
      screenshot('title');check(r(sym.boot_stage)==4,'native boot and graphics upload')
      local sum=0
      for i=0,sym.light_map_words-1 do sum=(sum+(i+1)*u16(0x7f6000+i*2))%4294967296 end
      check(sum==sym.light_map_checksum,'all light stamps unpack correctly into WRAM')
      check(r(sym.audio_ready)==1,'SPC700 upload and ready handshake')
      check(r(g+22)==0,'title screen');pad={start=true}
    elseif f==210 then pad={}
    elseif f==600 then
      local d=io.open(output..'/hardware.txt','w')
      for k,v in pairs(emu.getState()) do d:write(tostring(k)..'='..tostring(v)..'\n') end
      d:write('OAM buffer: ')
      for i=0,7 do d:write(r(sym.oam+i)..',') end
      d:write('\nOAM high: '..r(sym.oam+512)..'\n')
      for _,mem in ipairs({'snesSpriteRam','snesCgRam','snesVideoRam'}) do
        local start=mem=='snesCgRam' and 256 or mem=='snesVideoRam' and 32768 or 0
        d:write(mem..': ')
        for i=start,start+63 do d:write(emu.read(i,emu.memType[mem])..',') end
        d:write('\n')
      end
      for k,v in pairs(emu.memType) do d:write(tostring(k)..'='..tostring(v)..'\n') end
      d:close()
      screenshot('surface');check(r(g+22)==1,'title to generated world')
      check(emu.read(2,emu.memType.snesSpriteRam)==0,'stationary crawler holds its idle tread frame')
      check(u16(g+18)+u16(g+20)*65536==(multiplier==50 and 1000000 or 24),
            'new game starts with the correct variant cash balance')
      check(r(sym.view_tiles+80)==16 and r(sym.view_tiles+85)==16 and r(sym.view_tiles+94)==16,
            'surface has no nonfunctional warning-sign decorations')
      check(maskShade(40,120)==31,'surface terminal does not cast light underground')
      local oreCount=0
      for i=0,10239 do
        local t=r(0x7f0000+i)
        if (t>=4 and t<=15) or (t>=21 and t<=26) then oreCount=oreCount+1 end
      end
      check(oreCount>512 and oreCount<2048,'generated ROM world has sparse ore')
      log('Ore tiles in generated ROM world: '..oreCount..'/10240')
      startX=u16(g);startY=u16(g+2);startTicks=u16(g+14);pad={right=true}
    elseif f==660 then
      for k,v in pairs(totals) do log('Profile stage '..k..': '..math.floor(v/counts[k])..' cycles average') end
      pad={};check(u16(g)>startX,'right movement via SNES joypad')
      check(walkingFrameSeen,'moving crawler animates its treads')
      log('Game ticks per 60 video frames: '..(u16(g+14)-startTicks))
      check(hudTransfers>0 and hudTransfers<=30,'unchanged HUD frames skip tilemap DMA')
      log('HUD DMA transfers per 60 video frames: '..hudTransfers)
      pad={up=true}
    elseif f==690 then pad={}
    elseif f==720 then
      screenshot('shop');check(r(g+22)==2,'surface shop interaction')
      local empty=''
      for x=23,27 do empty=empty..string.char(emu.read(0xc800+(10*32+x)*2,emu.memType.snesVideoRam)) end
      check(empty=='EMPTY','shop labels an empty ore pack')
      -- The tank upgrade is visible at row 18 and costs more than starting cash.
      local attr=emu.read(0xc800+(18*32+27)*2+1,emu.memType.snesVideoRam)
      check(math.floor(attr/4)%8==(multiplier==50 and 4 or 7),'shop price color reflects affordability')
      pad={b=true}
    elseif f==750 then pad={}
    elseif f==780 then
      -- Position above the guaranteed starter shaft, keeping normal mining/input.
      log('Shop exit debug: state='..r(g+22)..' ticks='..u16(g+14)..' stage='..r(sym.perf_stage)..' pc='..tostring(emu.getState()['cpu.pc']));check(r(g+22)==1,'shop exit');put16(g,130);put16(g+2,82);put16(g+6,82)
      pad={down=true,y=true}
    elseif f==1200 then
      pad={};screenshot('mining');check(u16(g+2)>96,'digging and falling into mine')
      check(emu.read(20,emu.memType.snesSpriteRam)==128 and
            emu.read(21,emu.memType.snesSpriteRam)<224 and
            emu.read(22,emu.memType.snesSpriteRam)==46,
            'mining target marker visible in hardware OAM')
      check((emu.read(21,emu.memType.snesSpriteRam)+emu.getState()['ppu.layers[0].vscroll']+1)%16==0,
            'mining marker stays aligned to tiles while scrolling')
      check(heardSfx,'mining SFX activates SPC700 DSP voices')
      check(r(0x7f0000+6*16+8)==18,'mined terrain persisted in full WRAM world')
      pad={x=true}
    elseif f==1230 then
      check(emu.read(21,emu.memType.snesSpriteRam)==240,'mining marker hidden after release in build menu')
      pad={}
    elseif f==1260 then
      screenshot('build');check(r(g+22)==3,'build menu');pad={a=true}
    elseif f==1290 then pad={}
    elseif f==1320 then
      check(r(g+22)==1,'ladder placement returns to play');pad={start=true}
    elseif f==1350 then pad={}
    elseif f==1380 then
      screenshot('pause');check(r(g+22)==4,'pause menu');pad={down=true}
    elseif f==1410 then pad={}
    elseif f==1440 then pad={a=true}
    elseif f==1470 then pad={}
    elseif f==1560 then
      check(r(g+22)==1 and u16(g+2)<96,'retreat and surface respawn')
      -- Core fixture: win underground with every station skipped.
      w(g+82,0)
      w(g+25,7);put16(g,130);put16(g+2,611*16+2);put16(g+4,0);put16(g+6,611*16+2)
      w(0x7f0000+611*16+8,18);w(0x7f0000+611*16+9,18)
      pad={down=true,y=true}
    elseif f==1620 then
      check(r(g+85)==1 and r(g+22)==6 and r(g+82)==0,'core recovery immediately wins without stations')
      check(u16(g+2)>600*16,'victory happens deep underground');pad={}
      screenshot('core_recovery_first');check(r(sym.core_animation)>0,'recovery animation starts after immediate win')
    elseif f==1640 then pad={start=true}
    elseif f==1680 then
      screenshot('victory');check(r(g+22)==6 and r(sym.core_animation)==0,'Start skips recovery to ending card')
      w(g+85,0)
      -- Reproduce upward digging from the normal standing offset (+2 px).
      -- Leave ore damage and input handling to the compiled ROM.
      pad={};w(g+22,1);w(g+25,1)
      put16(g,130);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      for yy=18,22 do for xx=7,9 do w(0x7f0000+yy*16+xx,18) end end
      w(0x7f0000+19*16+8,2);w(0x7f0000+21*16+8,3)
    elseif f==1710 then pad={up=true,y=true}
    elseif f==1730 then
      screenshot('mining_up')
      check(emu.read(20,emu.memType.snesSpriteRam)==128 and
            emu.read(21,emu.memType.snesSpriteRam)+u16(sym.camera_y)==304,
            'upward cursor selects overhead tile from standing offset')
    elseif f==1890 then
      check(r(0x7f0000+19*16+8)==18 and u16(g+2)==322,
            'holding Y+Up mines ceiling without jumping')
      pad={};w(0x7f0000+19*16+8,2);w(0x7f0000+20*16+8,49)
      put16(g+2,326);put16(g+4,0);put16(g+6,326)
    elseif f==1920 then pad={up=true,y=true}
    elseif f==2100 then
      check(r(0x7f0000+19*16+8)==18 and u16(g+2)==326,
            'upward mining works while holding ladder position')
      pad={};put16(g,132);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      w(g+24,1);w(g+30,0)
      -- Seven-hit iron wall. Jumping switches between wall cells. Clear the
      -- whole shaft above the player to exclude procedural falling boulders.
      for yy=0,20 do for xx=7,8 do
        w(0x7f0000+yy*16+xx,18);w(0x7f2800+yy*16+xx,0)
      end end
      for xx=7,9 do w(0x7f0000+21*16+xx,3);w(0x7f2800+21*16+xx,0) end
      for yy=18,20 do w(0x7f0000+yy*16+9,7);w(0x7f2800+yy*16+9,0) end
    elseif f>=2130 and f<3210 then
      pad={y=true,b=((f-2130)%90)<4}
      if f==2150 then screenshot('jump_mining') end
    elseif f==3210 then pad={}
    elseif f==3240 then
      check(r(g+22)==1 and r(0x7f0000+19*16+9)==18 and r(g+30)>0,
            'repeated jumps mine airborne ore despite switching target blocks')
      check(r(0x7f2800+19*16+9)==0,'mined block clears persistent damage')
      put16(g,132);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      w(g+24,1);jumpPeak=322;pad={}
    elseif f==3270 then pad={b=true}
    elseif f>3270 and f<3410 then
      -- Keep the press across more than one 30-Hz input poll.
      pad={b=f<3274};jumpPeak=math.min(jumpPeak,u16(g+2))
    elseif f==3410 then
      check(322-jumpPeak==44,'jump apex rises 44 pixels (previously 27)')
      check(u16(g+2)==322 and r(g+24)==1 and r(g+22)==1,'higher jump lands safely')
      w(g+25,9);w(g+29,6);w(g+30,6);w(g+69,0)
      for i,t in ipairs({6,5,7,5,8,6}) do w(g+30+i,t) end
      w(0x7f0000+20*16+9,9);w(0x7f2800+20*16+9,0)
      w(g+23,1);pad={y=true}
    elseif f==3470 then
      check(r(0x7f0000+20*16+9)==18 and r(g+30)==6 and
            r(g+32)==9 and r(g+34)==5,'full pack replaces one cheapest item with mined galena')
      w(0x7f0000+20*16+9,4);w(0x7f2800+20*16+9,0)
    elseif f==3530 then
      check(r(0x7f0000+20*16+9)==18 and r(g+30)==6 and
            r(g+32)==9 and r(g+34)==5,'full pack discards cheaper pyrite and removes block')
      w(0x7f0000+20*16+9,5);w(0x7f2800+20*16+9,0)
    elseif f==3590 then
      check(r(0x7f0000+20*16+9)==18 and r(g+30)==6 and
            r(g+32)==9 and r(g+34)==5 and r(g+78)==1,
            'full pack discards equal-value calcite and removes block')
      -- A corridor with a dirt wall: hold movement and mine through it.
      pad={};put16(g,132);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      w(g+25,1);w(g+69,0);w(g+24,1)
      for yy=0,20 do for xx=7,9 do w(0x7f0000+yy*16+xx,18) end end
      for xx=7,9 do w(0x7f0000+21*16+xx,254) end
      w(0x7f0000+20*16+9,2);w(0x7f2800+20*16+9,0)
      w(0x7f0000+20*16+10,254);pad={right=true,y=true}
    elseif f==3650 then
      check(r(0x7f0000+20*16+9)==18 and u16(g)==148 and u16(g+2)==322,
            'holding right and Y mines wall and walks into cleared block')
      check(emu.read(20,emu.memType.snesSpriteRam)==160,
            'mining cursor follows movement to next wall')
      pad={left=true,y=true};startX=u16(g)
    elseif f==3666 then
      check(u16(g)<startX and r(g+23)==0,'holding left and Y walks left')
      pad={};put16(g,130);put16(g+2,82);put16(g+4,0);put16(g+6,82);w(g+24,1)
      for yy=0,5 do for xx=0,15 do w(0x7f0000+yy*16+xx,16) end end
      for xx=0,15 do w(0x7f0000+6*16+xx,254) end
      w(0x7f0000+5*16+2,112);w(0x7f0000+5*16+10,3);w(g+81,1)
    elseif f==3696 then
      screenshot('surface_obstacle')
      check(r(sym.view_tiles+5*16+10)==3,'surface rendering preserves real collision tiles')
      local addr=(0x6000+5*64+20)*2
      local tile=emu.read(addr,emu.memType.snesVideoRam)+256*emu.read(addr+1,emu.memType.snesVideoRam)
      check(tile==u16(sym.sprite_tiles+3*2),'surface obstacle visible in hardware tilemap')
      local daylight=true
      for xx=0,15 do if maskShade(xx*16+8,104)~=0 then daylight=false end end
      check(daylight,'BG2 leaves all surface ground in daylight')
      pad={right=true}
    elseif f==3736 then
      check(u16(g)==148,'visible surface obstacle matches collision boundary')
      w(0x7f0000+5*16+10,16);w(0x7f0000+5*16+5,49);w(0x7f0000+5*16+6,48);w(g+81,1)
      pad={right=true,up=true}
    elseif f==3796 then
      check(r(g+22)==2 and u16(g)>=181 and u16(g)<224,'holding Up while approaching visible hut opens shop')
      check(r(sym.view_tiles+5*16+5)==49 and r(sym.view_tiles+5*16+6)==48,
            'surface ladder and torch remain visible')
      pad={up=true,b=true}
    elseif f==3826 then
      check(r(g+22)==1,'leaving shop while holding Up does not reopen it')
      screenshot('shop_prompt');pad={}
    elseif f==3860 then pad={up=true}
    elseif f==3890 then
      check(r(g+22)==2,'fresh Up press reopens shop normally')
      pad={b=true}
    elseif f==3920 then
      check(r(g+22)==1,'shop exit before ladder recovery')
      put16(g,130);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      w(g+24,1);w(g+25,1);w(g+28,0);w(g+63,1);w(g+66,0);w(g+69,0)
      w(g+30,r(g+29))
      for yy=0,20 do w(0x7f0000+yy*16+8,18);w(0x7f2800+yy*16+8,0) end
      w(0x7f0000+21*16+8,3);w(g+81,1);pad={a=true}
    elseif f==3940 then
      check(r(g+63)==0 and r(0x7f0000+20*16+8)==49,'controller places recoverable ladder')
      pad={}
    elseif f==3960 then pad={y=true}
    elseif f==3966 then
      check(r(0x7f0000+20*16+8)==49 and r(g+63)==0 and r(g+70)==2,
            'ladder takes damage like dirt instead of being picked up instantly')
      screenshot('ladder_recovery')
    elseif f==4030 then
      check(r(g+63)==1 and r(g+30)==r(g+29),'ladder refunded once with full ore pack')
      for yy=17,20 do
        check(r(0x7f0000+yy*16+8)==18 and r(0x7f2800+yy*16+8)==0,
              'recovered ladder clears section '..yy)
      end
      pad={a=true}
    elseif f==4050 then
      check(r(g+63)==0 and r(0x7f0000+20*16+8)==49,'recovered ladder can be placed again')
      put16(g,6);put16(g+2,82);put16(g+4,0);put16(g+6,82);w(g+24,1);w(g+69,0)
      w(0x7f0000+5*16,16);w(0x7f0000+5*16+1,16);w(g+81,1);pad={left=true}
    elseif f==4080 then
      check(u16(g)==0,'controller reaches left world boundary')
      check(emu.read(0,emu.memType.snesSpriteRam)==254 and
            emu.read(1,emu.memType.snesSpriteRam)==80 and
            emu.read(512,emu.memType.snesSpriteRam)%4==3,
            'partially off-left player remains visible with signed 9-bit OAM X')
      screenshot('left_edge');pad={right=true}
    elseif f==4092 then
      check(u16(g)>2 and emu.read(512,emu.memType.snesSpriteRam)%4==2,
            'player X high bit clears when walking back on screen')
      pad={};put16(g,130);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      put16(g+8,100);w(g+26,1);w(g+24,1)
      for yy=12,35 do for xx=0,15 do w(0x7f0000+yy*16+xx,3) end end
      for yy=0,20 do w(0x7f0000+yy*16+8,18) end
      for xx=7,10 do w(0x7f0000+20*16+xx,18) end
      w(g+81,1)
    elseif f==4120 then
      screenshot('lighting_lamp')
      local s=emu.getState()
      check(s['ppu.subScreenLayers']==2 and s['ppu.colorMathEnabled']==1 and
            s['ppu.colorMathAddSubscreen'] and s['ppu.colorMathSubtractMode'],
            'BG2 subscreen subtracts only from BG1; HUD and OBJ stay full color')
      check(maskShade(136,120)==0 and maskShade(16,120)==31,'lamp has bright center and fully dark exterior')
      local shades={};local count=0
      for xx=176,191 do local shade=maskShade(xx,120);if not shades[shade] then shades[shade]=true;count=count+1 end end
      check(count>=3,'gradient has multiple brightness values inside one 16-pixel terrain tile')
      oldShade=maskShade(184,120);pad={right=true}
    elseif f==4128 then pad={}
    elseif f==4160 then
      check(u16(g)>130 and u16(g)<144 and maskShade(184,120)<oldShade,
            'light follows movement within a single terrain cell')
      w(0x7f0000+20*16+5,48);w(0x7f0000+20*16+12,112);w(g+81,1)
    elseif f==4200 then
      screenshot('lighting_sources')
      check(maskShade(88,120)==0 and maskShade(200,120)==0,'torch and station add independent light sources')
      w(0x7f0000+20*16+5,18);w(0x7f0000+20*16+12,18);put16(g+8,0);w(g+81,1)
    elseif f==4240 then
      screenshot('lighting_empty')
      check(maskShade(88,120)==31 and maskShade(200,120)==31,'removed sources and empty fuel shrink illumination')
      put16(g+8,100);w(g+26,6);w(g+81,1)
    elseif f==4280 then
      screenshot('lighting_upgraded')
      check(maskShade(64,120)==0 and maskShade(224,120)==0,'upgraded lamp expands smooth light radius')
      put16(g,194);put16(g+8,0);w(g+26,1);w(g+81,1)
      local ores={4,5,6,7,8,9,10,11,12,13,14,15,21,22,23,24,25,26}
      for i,t in ipairs(ores) do w(0x7f0000+(18+math.floor((i-1)/3))*16+(i-1)%3,t) end
    elseif f==4320 then
      screenshot('lighting_dark_ore')
      for yy=18,23 do for xx=0,2 do
        check(maskShade(xx*16+8,yy*16+8-208)==31,'full darkness covers ore fixture '..xx..','..yy)
      end end
      put16(g,130);put16(g+2,322);put16(g+4,0);put16(g+6,322)
      w(g+24,1);w(g+25,1);w(g+28,0);w(g+64,1);w(g+66,1);w(g+69,0)
      w(g+30,r(g+29));w(0x7f0000+20*16+8,18);w(0x7f2800+20*16+8,0)
      w(0x7f0000+21*16+8,254);w(g+81,1);pad={a=true}
    elseif f==4340 then
      check(r(g+64)==0 and r(0x7f0000+20*16+8)==48,'controller places recoverable torch')
      check(maskShade(88,120)<31,'placed torch lights beyond empty-lamp radius')
      pad={}
    elseif f==4360 then put16(g+8,10);pad={y=true}
    elseif f==4366 then
      check(r(0x7f0000+20*16+8)==48 and r(g+70)==2,'own-cell torch mining takes dirt-equivalent damage')
    elseif f==4430 then
      check(r(g+64)==1 and r(0x7f0000+20*16+8)==18 and r(g+30)==r(g+29),
            'torch refunded once despite full ore pack')
      put16(g+8,0);w(g+81,1);pad={}
    elseif f==4440 then
      check(maskShade(88,120)==31,'recovering torch removes its light')
      screenshot('torch_recovery');pad={a=true}
    elseif f==4450 then
      check(r(g+64)==0 and r(0x7f0000+20*16+8)==48,'recovered torch can be placed again')
      pad={};w(g+22,2);w(g+67,0);w(g+29,32);w(g+30,32)
      for i=18,21 do w(g+i,0) end
      for i=31,62 do w(g+i,26) end
    elseif f==4470 then
      local displayed=''
      for x=21,27 do displayed=displayed..string.char(emu.read(0xc800+(10*32+x)*2,emu.memType.snesVideoRam)) end
      check(displayed==string.format('%7d',24320*multiplier),'shop displays full pack sale amount without truncation')
      check(math.floor(emu.read(0xc800+15*2+1,emu.memType.snesVideoRam)/4)%8==5,'full cargo count is highlighted')
      pad={a=true}
    elseif f==4500 then
      check(u16(g+18)+u16(g+20)*65536==24320*multiplier and r(g+30)==0,
            'full corundum pack pays '..24320*multiplier..' without overflow')
      pad={};w(g+30,32)
    elseif f==4520 then pad={a=true}
    elseif f==4550 then
      check(u16(g+18)+u16(g+20)*65536==48640*multiplier and r(g+30)==0,
            'second ore sale preserves full 32-bit money total')
      screenshot('ore_value_sales')
      pad={up=true};w(g+67,0);w(g+84,0);put16(g+18,4800);put16(g+20,0)
    elseif f==4580 then
      check(r(g+67)==10,'shop wraps to the new jet booster upgrade')
      local name,displayed='JET BOOSTER',''
      for i=1,#name do
        displayed=displayed..string.char(emu.read(0xc800+(18*32+3+i)*2,emu.memType.snesVideoRam))
      end
      check(displayed==name,'jet booster entry is visible in the shop')
      screenshot('jet_shop');pad={a=true}
    elseif f==4610 then
      check(r(g+84)==1 and u16(g+18)==1000 and u16(g+20)==0,'jet purchase deducts 3800 and unlocks flight')
      check(emu.read(0xc800+(18*32+23)*2,emu.memType.snesVideoRam)==string.byte('O'),'purchased jet is marked owned')
      screenshot('jet_owned');pad={}
    elseif f==4630 then pad={a=true}
    elseif f==4660 then
      check(r(g+84)==1 and u16(g+18)==1000,'duplicate jet purchase does not charge money')
      pad={b=true}
    elseif f==4680 then
      check(r(g+22)==1,'leave shop with jet equipped')
      for yy=0,40 do for xx=0,15 do w(0x7f0000+yy*16+xx,18) end end
      for xx=0,15 do w(0x7f0000+41*16+xx,254) end
      put16(g,130);put16(g+2,400);put16(g+4,0);put16(g+6,400)
      put16(g+8,120);w(g+26,1);w(g+30,1);w(g+31,5);w(g+81,1)
      pad={b=true,right=true}
    elseif f==4760 then
      check(u16(g+2)<320 and u16(g)>130 and r(g+22)==1,'held jump flies beyond jump height while steering')
      check(u16(g+8)>0 and u16(g+8)<120,'jet flight consumes shared fuel')
      screenshot('jet_flight');startY=u16(g+2);pad={}
    elseif f==4820 then
      check(u16(g+2)>startY,'releasing jump resumes descent')
      -- Also verify fall safety without owning the jet upgrade.
      put16(g+8,0);pad={b=true};put16(g,130);put16(g+2,160);put16(g+4,0);put16(g+6,160)
      w(g+30,1);w(g+31,5);w(g+81,1)
    elseif f==4840 then
      check(u16(g+2)>160 and u16(g+8)==0,'empty tank disables jet flight without fuel underflow')
      w(g+84,0);pad={}
    elseif f==5260 then
      check(r(g+22)==1 and r(g+24)==1 and u16(g+2)==41*16-14,
            'long fall lands safely without jet booster or rescue')
      check(r(g+30)==1 and r(g+31)==5 and u16(g+18)==1000,'long fall preserves pack and money')
      screenshot('safe_fall')
      check(dmaError==nil,dmaError or 'DMA starts only during blanking')
      -- Activate an optional travel stop through controller input.
      pad={};w(g+82,0);w(g+85,0)
      for i=18,21 do w(g+i,0) end
      w(g+30,0)
      -- The flight fixture cleared the surface; restore the terminal landing.
      w(0x7f0000+5*16+2,112);w(0x7f0000+6*16+2,254)
      put16(g,2);put16(g+2,88*16);put16(g+4,0);put16(g+6,88*16)
      w(0x7f0000+88*16,112);w(0x7f0000+89*16,254);w(g+81,1)
    elseif f==5290 then
      check(r(g+82)==0,'station waits for activation input')
      local name='UP: ACTIVATE TRAVEL STATION';local actual=''
      for i=1,#name do actual=actual..string.char(emu.read(0xc800+(24*32+1+i)*2,emu.memType.snesVideoRam)) end
      check(actual==name,'travel prompt reaches hardware VRAM')
      screenshot('station_ready');pad={up=true}
    elseif f==5320 then
      check(r(g+82)==1 and r(g+30)==0,'station activates without cargo')
      check(u16(g+18)==120 and u16(g+20)==0,'station awards one discovery grant')
      screenshot('station_online');pad={}
    elseif f==5350 then pad={up=true}
    elseif f==5400 then
      check(u16(g+2)<96 and u16(g+18)==120,'activated station returns to surface without repeating grant')
      check(dmaError==nil,dmaError or 'DMA stays in blanking during station UI')
      regionFixture(0)
    elseif f==5480 then
      screenshot('region_upper');checkOreBackings();regionFixture(1)
    elseif f==5560 then
      screenshot('region_shale');checkOreBackings();regionFixture(2)
    elseif f==5640 then
      screenshot('region_crystal');checkOreBackings();regionFixture(3)
    elseif f==5720 then
      screenshot('region_basalt');checkOreBackings();oreBoundaryFixture(176)
    elseif f==5800 then
      screenshot('ore_boundary_upper_shale');checkOreBackings();oreBoundaryFixture(336)
    elseif f==5880 then
      screenshot('ore_boundary_shale_crystal');checkOreBackings();oreBoundaryFixture(496)
    elseif f==5960 then
      screenshot('ore_boundary_crystal_basalt');checkOreBackings()
      check(dmaError==nil,dmaError or 'regional ore and boulder terrain renders within blanking')
      for yy=396,402 do for xx=6,11 do w(0x7f0000+yy*16+xx,18);w(0x7f2800+yy*16+xx,0) end end
      for xx=6,11 do w(0x7f0000+401*16+xx,137) end
      w(0x7f0000+400*16+9,137);w(g+22,1);w(g+25,1);w(g+28,0);w(g+69,0);w(g+70,0)
      w(g+26,6);w(g+84,0);w(g+78,0);w(g+81,1)
      put16(g,130);put16(g+2,400*16+2);put16(g+4,0);put16(g+6,400*16+2);put16(g+8,160);pad={}
    elseif f==6000 then pad={right=true,y=true}
    elseif f==6070 then
      check(crackSeen[64] and crackSeen[66] and crackSeen[68],'all three crack stages reach hardware OAM')
      check(debrisSeen and r(0x7f0000+400*16+9)==18,'debris accompanies completed excavation')
      pad={};put16(g,130);w(0x7f0000+400*16+9,26);w(0x7f2800+400*16+9,0);w(g+69,0);w(g+81,1)
      blockedFuel=u16(g+8)
    elseif f==6080 then pad={right=true,y=true}
    elseif f==6120 then
      check(emu.read(22,emu.memType.snesSpriteRam)==74,'blocked drill uses red corner targeting marker')
      check(r(0x7f0000+400*16+9)==26 and u16(g+8)>=blockedFuel-1,'blocked ore stays intact without drill fuel charge')
      screenshot('mining_blocked');pad={}
      w(0x7f0000+612*16+8,30);w(g+85,0);w(g+22,1);w(g+25,7);w(g+26,1);w(g+69,0);w(g+70,0);w(g+78,0);w(g+81,1)
      put16(g,7*16+2);put16(g+2,612*16+2);put16(g+4,0);put16(g+6,612*16+2);put16(g+8,160)
    elseif f==6180 then
      screenshot('core_chamber');pad={right=true,y=true}
    elseif f==6200 then
      check(r(g+22)==6 and r(sym.core_animation)>0 and u16(sym.camera_y)>600*16,'recovery remains in core chamber')
      recoveredX=u16(g);recoveredY=u16(g+2);coreSpriteY=emu.read(25,emu.memType.snesSpriteRam)
      screenshot('core_recovery_early');pad={}
    elseif f==6240 then
      check(r(g+22)==6 and r(sym.core_animation)>0,'recovery animation continues while game is won')
      check(emu.read(25,emu.memType.snesSpriteRam)<coreSpriteY,'recovered core rises above its platform')
      screenshot('core_recovery_late')
    elseif f==6340 then
      check(r(g+22)==6 and r(sym.core_animation)==0,'recovery naturally finishes on ending card')
      check(u16(g)==recoveredX and u16(g+2)==recoveredY,'player stays safe and frozen throughout recovery')
      screenshot('victory');pad={start=true}
    elseif f==6380 then
      check(r(g+22)==0,'Start returns from completed ending to title')
      check(dmaError==nil,dmaError or 'effects and core recovery DMA stay within blanking')
      finish('PASS Mesen ROM smoke test')
    end
    if f>6000 and f<6070 then
      local mem=emu.memType.snesSpriteRam
      local tile=emu.read(26,mem)
      if emu.read(25,mem)<224 and (tile==64 or tile==66 or tile==68) and not crackSeen[tile] then
        crackSeen[tile]=true;screenshot('mining_cracks_'..tile)
      end
      if emu.read(29,mem)<224 and (emu.read(30,mem)==70 or emu.read(30,mem)==72) then debrisSeen=true end
    end
  end)
  if not ok then screenshot('failure');finish('FAIL frame '..f..': '..tostring(err)) end
end,emu.eventType.endFrame)
