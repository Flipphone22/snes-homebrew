local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/world-reference-symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local frame,case,armed,ready=0,0,false,false;local expected={}
local function r(a)return emu.read(a,cpu)end
local function w(a,v)emu.write(a,v%256,cpu)end
local function word(a,v)w(a,v);w(a+1,math.floor(v/256))end
local function u(a)return r(a)+256*r(a+1)end
local function g(n)return s.g+o[n]end
local function done(msg)local f=assert(io.open(root..'/build/world-reference-result.txt','w'));f:write(msg);f:close();emu.stop(msg:sub(1,4)=='PASS' and 0 or 1)end
emu.write(0x700000,0,cpu)
emu.addEventCallback(function()emu.setInput({start=frame>=120 and frame<160},0,0)end,emu.eventType.inputPolled)
emu.addEventCallback(function()frame=frame+1;if frame>1800 then done('FAIL world coverage timeout '..case)end end,emu.eventType.endFrame)
emu.addMemoryCallback(function(a,v)
 if frame<180 then return end
 if v==1 and not armed then
  case=case+1;local cy=case==49 and 208 or math.floor((case-1)/16)* (case>32 and 96 or 112)+(case-1)%16
  local cx=((case-1)%3)*128
  w(g('scene'),1);w(g('mode'),2);w(g('settings')+o.s_speed,1)
  word(g('camera_x'),cx);word(g('camera_y'),cy);word(g('p')+o.p_x,cx+128);word(g('p')+o.p_y,cy+88);w(g('p')+o.p_hp,100);w(g('p')+o.p_inv,90);w(g('p')+o.player_size+o.p_hp,0)
  for i=0,95 do w(g('e')+i*o.enemy_size+o.e_hp,0)end
  for i=0,23 do w(g('b')+i*o.bullet_size+6,0);w(g('fx')+i*o.fx_size+6,0)end
  for i=0,767 do local kind=(i%32+3*math.floor(i/32))%8;w(g('cells')+i,kind);w(g('health')+i,kind==3 and 16 or 0)end
  for i=0,95 do w(g('blood')+i,0)end;for i=0,191 do w(g('blood_more')+i,0)end
  for i=0,31 do w(0x7f2a00+i,1)end
  w(g('dirty'),1);armed=true;ready=false
 elseif v==3 and armed and not ready then
  expected={};local cy=u(g('camera_y'));local bases={0,2,4,6,8,10,12,14}
  for row=math.floor(cy/16),math.floor((cy+175)/16)do for col=0,31 do
   local kind=r(g('cells')+row*32+col);local tile=kind==7 and 9 or kind
   if (tile==0 or tile==8 or tile>=10)and (((row==0 or row==23)and(col==15 or col==16))or((row==11 or row==12)and(col==0 or col==31)))then tile=7 end
   local base=tile==9 and 66 or bases[tile+1];local off=(row%16)*128+(col%16)*4+(col>=16 and 2048 or 0)
   for dy=0,1 do for dx=0,1 do local at=off+dy*64+dx*2;local value=base+dy*16+dx
    if u(0x7f0000+at)%1024~=value then done('FAIL WRAM case '..case..' row '..row..' col '..col..' actual '..u(0x7f0000+at)..' expected '..value..' kind '..kind..' force '..r(s.world_force)..' first '..r(s.world_first));return end
    expected[#expected+1]={at,value}
   end end
  end end;ready=true
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.addMemoryCallback(function(a,v)
 if v>=128 or not ready then return end
 for _,pair in ipairs(expected)do local at=0xc000+pair[1];local value=emu.read(at,emu.memType.snesVideoRam)+256*emu.read(at+1,emu.memType.snesVideoRam)
  if value%1024~=pair[2]then done('FAIL VRAM case '..case..' offset '..pair[1]);return end
 end
 armed=false;ready=false;if case==49 then done('PASS all visible terrain words in WRAM and VRAM at 49 camera positions, including every sub-tile vertical offset and map edges')end
end,emu.callbackType.write,0x2100,0x2100,cpu)
