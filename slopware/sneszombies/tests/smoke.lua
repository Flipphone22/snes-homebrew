local root=os.getenv('SNES_ZOMBIES_ROOT')
local s=dofile(root..'/build/symbols.lua')
local o=dofile(root..'/build/offsets.lua')
local cpu=emu.memType.cpu
local f=0
-- Invalidate only the isolated validation cartridge save.
emu.write(0x700000,0,emu.memType.cpu)
local p1,p2={},{}
local log={}
local dmaError=nil
local maxUploadActive,maxUploadSingle,eightUploadSingle=false,false,false
local uploadMode=0
local uploadQueuedCounter=0
local wramClears=0
local forced=true
local mathMode,subscreen=0,0
emu.addMemoryCallback(function(a,v)mathMode=v end,emu.callbackType.write,0x2131,0x2131)
emu.addMemoryCallback(function(a,v)subscreen=v end,emu.callbackType.write,0x212d,0x212d)
local soundKeyOns,dspAddress,dspWrites=0,0,0
local g=s.g
local function r(a) return emu.read(a,cpu) end
local function w(a,v) emu.write(a,v%256,cpu) end
local function u16(a) return r(a)+r(a+1)*256 end
local function put16(a,v) w(a,v);w(a+1,math.floor(v/256)) end
local function field(name) return g+o[name] end
local function pa(i,name) return field('p')+i*o.player_size+o['p_'..name] end
local function settings(name) return field('settings')+o['s_'..name] end
local function ea(i,name) return field('e')+i*o.enemy_size+o['e_'..name] end
local function position(i,x,y) put16(pa(i,'x'),x);put16(pa(i,'y'),y) end
local function shot(name) local h=io.open(root..'/build/'..name..'.png','wb');h:write(emu.takeScreenshot());h:close() end
local function check(ok,message) if not ok then error(message) end log[#log+1]='PASS '..message end
local function finish(message) log[#log+1]=message;local h=io.open(root..'/build/mesen-result.txt','w');h:write(table.concat(log,'\n'));h:close();emu.stop(message:sub(1,4)=='PASS' and 0 or 1) end
local function cell(x,y) return math.floor(y/16)*32+math.floor(x/16) end
local function tile(c,t,hp) if s.world_cell then w(0x7f2a00+math.floor(c/32),1)end;if s.collision_revision then put16(s.collision_revision,(u16(s.collision_revision)+1)%65536)end;w(field('cells')+c,t);w(field('health')+c,hp or 0);w(field('dirty'),1) end
local function clear_entities()
 if s.crowd_stale then w(s.crowd_stale,1)end
 if s.shot_cursor then put16(s.shot_cursor,0)end
 if s.effect_cursor then put16(s.effect_cursor,0)end
 if s.grid_stale then w(s.grid_stale,1)end
 for i=0,o.enemies-1 do w(ea(i,'hp'),0);w(s.enemy_visual_dirty+i,1) end
 for i=0,o.bullets-1 do w(field('b')+i*o.bullet_size+6,0) end
 for i=0,o.fx_count-1 do w(field('fx')+i*o.fx_size+6,0) end
 w(field('intermission'),250);put16(field('remaining'),1)
end
local function fixture()
 clear_entities();for i=0,o.cells_count-1 do tile(i,0,0) end
 position(0,232,200);position(1,280,200)
 for i=0,1 do w(pa(i,'hp'),100);w(pa(i,'cool'),0);w(pa(i,'inv'),90) end
 w(pa(0,'dir'),2);put16(field('camera_x'),128);put16(field('camera_y'),112)
end
emu.addMemoryCallback(function(a,v) dspAddress=v end,emu.callbackType.write,0xf2,0xf2,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v) dspWrites=dspWrites+1;if dspAddress==0x4c and v~=0 then soundKeyOns=soundKeyOns+1 end end,emu.callbackType.write,0xf3,0xf3,emu.cpuType.spc,emu.memType.spcRam)
emu.addMemoryCallback(function(a,v) forced=v>=128;if v<128 then if maxUploadActive and (s.async_pending and (u16(s.frame_count)-uploadQueuedCounter)%65536==1 or not s.async_pending and u16(s.bg_waited)==0) then if uploadMode==1 then maxUploadSingle=true else eightUploadSingle=true end end;maxUploadActive=false end end,emu.callbackType.write,0x2100,0x2100)
emu.addMemoryCallback(function(a,v)
 local dmaPort=r(v>=128 and 0x4371 or 0x4301)
 if f>200 and dmaPort==0x80 then wramClears=wramClears+1 end
 if not forced and (dmaPort==0x18 or dmaPort==4 or dmaPort==0x22) and r(0x4212)<128 then dmaError='VRAM DMA outside VBlank at frame '..f end
end,emu.callbackType.write,0x420b,0x420b)
emu.addMemoryCallback(function()
 if (not forced or maxUploadActive) and r(0x4212)<128 then dmaError='Presentation overran VBlank at frame '..f end
end,emu.callbackType.write,0x210d,0x210e)
local scrollX,scrollY,xLow,yLow=0,0,nil,nil
emu.addMemoryCallback(function(a,v) if f<180 then xLow=nil;return end;if xLow==nil then xLow=v else scrollX=(xLow+v*256)%512;xLow=nil end end,emu.callbackType.write,0x210d,0x210d)
emu.addMemoryCallback(function(a,v) if f<180 then yLow=nil;return end;if yLow==nil then yLow=v else scrollY=(yLow+v*256)%512;yLow=nil end end,emu.callbackType.write,0x210e,0x210e)
local inputMode=nil
local function pad(state) local result={};for _,key in ipairs({'up','down','left','right','a','b','x','y','l','r','start','select'}) do result[key]=state[key] or false end;return result end
emu.addEventCallback(function()
 if inputMode==nil then
  emu.setInput({left=true},1,0);inputMode=emu.getInput(1).left and 'normal' or 'workaround'
  if inputMode=='workaround' then emu.setInput({left=true},0,1);if not emu.getInput(1).left then error('Mesen cannot inject port two') end end
 end
 if inputMode=='normal' then emu.setInput(pad(p1),0,0);emu.setInput(pad(p2),1,0) else emu.setInput(pad(p1),0,0);emu.setInput(pad(p2),0,1) end
end,emu.eventType.inputPolled)
local x1,x2,tick0,camera0,enemy0,enemyMax,knockSeen,particleSeen,groupsSeen,maxGrouped=0,0,0,0,0,0,false,false,false,0
local profile={}
local flowSaved=false
local steerProof=false
local refreshWrites,freezeTick=0,0
local translated,translationRefresh=false,0
local uploadFixture,maxUploadSeen,eightFixture,eightUploadSeen=false,false,false,false
emu.addMemoryCallback(function(a,v)if f>=3160 and f<3440 then refreshWrites=refreshWrites+1 end end,emu.callbackType.write,s.cluster_refresh_slot,s.cluster_refresh_slot)
if s.async_pending then emu.addMemoryCallback(function(a,v)
 if v~=1 or f>=3440 then return end
 if uploadMode==1 and u16(s.async_bg_remaining)==16128 and u16(s.async_clusters_remaining)%4==3 and r(s.async_hud)==1 then maxUploadSeen=true;maxUploadActive=true;uploadQueuedCounter=u16(s.frame_count)end
 if uploadMode==2 and u16(s.async_bg_remaining)==65280 and u16(s.async_clusters_remaining)==0 and r(s.async_hud)==1 then eightUploadSeen=true;maxUploadActive=true;uploadQueuedCounter=u16(s.frame_count)end
end,emu.callbackType.write,s.async_pending,s.async_pending,cpu)end
emu.addMemoryCallback(function(address,value)
 if value==1 and f>=3360 and f<3440 and not uploadFixture then
  for row=8,13 do tile(row*32+2,1,127)end
  put16(s.cluster_upload,3);w(s.hud_upload,1);uploadFixture=true;uploadMode=1
 end
 if value==8 and uploadMode==1 and f<3440 and u16(s.bg_rows)==16128 and u16(s.cluster_upload)%4==3 and r(s.hud_upload)==1 then maxUploadSeen=true;maxUploadActive=true end
 if value==1 and f>=3380 and f<3440 and not eightFixture then
  for row=8,15 do tile(row*32+2,2,2)end
  put16(s.cluster_upload,0);w(s.hud_upload,1);eightFixture=true;uploadMode=2
 end
 if value==8 and uploadMode==2 and f<3440 and u16(s.bg_rows)==65280 and u16(s.cluster_upload)==0 and r(s.hud_upload)==1 then eightUploadSeen=true;maxUploadActive=true end
 if value==1 and f>=3260 and f<3440 and not translated then
  for i=0,63 do put16(ea(i,'x'),u16(ea(i,'x'))+4);put16(ea(i,'y'),u16(ea(i,'y'))+2);w(s.enemy_visual_dirty+i,1)end
  put16(pa(0,'x'),u16(pa(0,'x'))+1)
  translated=true;translationRefresh=refreshWrites
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage)
local function check_terrain()
 local kinds={0,1,2,3,4,5,6,8,9}
 for i,t in ipairs(kinds)do
  local col=8+i;local at=0x7f0000+10*128+(col<16 and col*4 or 0x800+(col-16)*4)
  local base=t*2+(t>=8 and 48 or 0)
  check(u16(at)%1024==base and u16(at+2)%1024==base+1 and u16(at+64)%1024==base+16 and u16(at+66)%1024==base+17,'terrain metatile '..t..' maps to all four correct characters')
 end
end
emu.addEventCallback(function()
 f=f+1
 local ok,err=pcall(function()
 if f==180 then
  check(r(field('scene'))==0,'ROM boots to title');check(r(s.ready)==1,'SPC700 audio handshake');check(mathMode==0x44 and subscreen==0x11,'title uses half-add menu transparency');shot('title');p1={right=true}
 elseif f==210 then p1={}
 elseif f==240 then check(r(field('mode'))==1,'co-op selection');p1={down=true}
 elseif f==270 then p1={}
 elseif f==300 then p1={right=true}
 elseif f==330 then p1={}
 elseif f==360 then check(r(field('map'))==1,'room selection');shot('map-select');p1={start=true}
 elseif f==400 then p1={}
 elseif f==480 then
  check(r(field('scene'))==1,'Start enters scrolling arena');check(mathMode==0 and subscreen==0,'gameplay HUD disables menu color math');check(r(pa(0,'hp'))==100 and r(pa(1,'hp'))==100,'two active players');shot('coop');x1=u16(pa(0,'x'));x2=u16(pa(1,'x'));p1={right=true};p2={left=true}
 elseif f==540 then
  check(u16(pa(0,'x'))>x1 and u16(pa(1,'x'))<x2,'both hardware controllers move 16-bit world positions');p1={};p2={}
 elseif f==548 then fixture();tile(cell(248,200),1,127);p1={right=true}
 elseif f==574 then check(u16(pa(0,'x'))>232 and u16(pa(0,'x'))<=235,'native collision kernel stops player at stone');p1={}
 elseif f==580 then p1={start=true}
 elseif f==620 then check(r(field('scene'))==2,'pause');shot('pause');p1={}
 elseif f==660 then p1={start=true}
 elseif f==700 then p1={}
 elseif f==740 then
  check(r(field('scene'))==1,'resume');fixture();w(field('unlocked'),o.rail_id);w(pa(0,'weapon'),5);put16(pa(0,'ammo')+5*2,10);p1={y=true}
 elseif f==800 then check(r(field('cells')+cell(248,200))==3,'wall placement in large world');shot('placed-wall');p1={}
 elseif f==840 then
  fixture();w(pa(0,'weapon'),0);tile(cell(264,200),2,1);tile(cell(296,200),2,2);put16(ea(0,'x'),276);put16(ea(0,'y'),200);w(ea(0,'hp'),1);p1={y=true}
 elseif f==940 then
  check(r(field('cells')+cell(264,200))==0 and r(field('cells')+cell(296,200))==0,'barrel chain across x=255 boundary');check(u16(field('combo'))>0,'explosion raises combo');shot('barrel-chain');p1={}
 elseif f==980 then
  fixture();w(pa(0,'weapon'),0);put16(ea(0,'x'),258);put16(ea(0,'y'),200);w(ea(0,'hp'),20);enemy0=258;enemyMax=258;knockSeen=false;particleSeen=false;p1={y=true}
 elseif f==1020 then
  check(r(ea(0,'hp'))<20,'bullet hits zombie');check(knockSeen and enemyMax>enemy0,'bullet knocks zombie away from shooter');check(particleSeen,'hits emit moving blood particles');shot('blood-knockback');p1={}
  fixture();tile(cell(256,200),1,127);w(pa(0,'weapon'),0);put16(ea(0,'x'),248);put16(ea(0,'y'),200);w(ea(0,'hp'),20);p1={y=true}
 elseif f==1048 then check(r(ea(0,'hp'))<20 and u16(ea(0,'x'))<=251,'native collision kernel stops zombie knockback at stone');p1={}
 elseif f==1060 then
  local stained=false;for i=0,95 do if r(field('blood')+i)~=0 then stained=true end end;check(stained,'blood stains persist');shot('blood-stains');fixture();w(field('unlocked'),0);put16(field('combo'),69);put16(field('peak'),69);put16(field('combo_time'),150);w(pa(0,'weapon'),0);put16(ea(0,'x'),256);put16(ea(0,'y'),200);w(ea(0,'hp'),1);p1={y=true}
 elseif f==1140 then check(r(field('unlocked'))==o.rail_id,'70 multiplier unlocks railgun');shot('combo-unlock');p1={}
 elseif f==1180 then fixture();position(1,240,200);w(pa(1,'hp'),0);p1={a=true}
 elseif f==1640 then check(r(pa(1,'hp'))==50,'hold A revives partner');p1={};shot('revived')
 elseif f==1680 then
  fixture();position(0,320,224);position(1,344,224);camera0=u16(field('camera_x'));p1={right=true,down=true};p2={right=true,down=true}
 elseif f==1840 then
  check(u16(pa(0,'x'))>320 and u16(pa(0,'y'))>224,'players explore beyond original screen');check(u16(field('camera_x'))>camera0 and u16(field('camera_y'))>112,'camera follows horizontally and vertically');shot('camera-far');p1={};p2={}
 elseif f==1880 then
  check(scrollX==u16(s.display_camera_x or field('camera_x')),'hardware horizontal scroll matches camera');check(scrollY==(u16(s.display_camera_y or field('camera_y'))-33)%512,'hardware vertical scroll matches camera');position(0,480,360);position(1,488,360)
 elseif f==1940 then check(u16(field('camera_x'))==256 and u16(field('camera_y'))==208,'camera clamps to map edge');shot('camera-edge');w(field('scene'),3);w(field('dirty'),1)
 elseif f==2000 then shot('gameover-opaque');p1={start=true}
 elseif f==2040 then p1={}
 elseif f==2080 then check(r(field('scene'))==0,'game over returns to title');w(field('mode'),2);w(field('map'),2);w(field('dirty'),1);p1={start=true}
 elseif f==2120 then p1={}
 elseif f==2200 then
  check(r(field('scene'))==1 and r(field('mode'))==0 and r(field('unlocked'))==0,'removed deathmatch value safely starts solo');p1={}
 elseif f==2280 then w(field('scene'),3);w(field('dirty'),1);shot('removed-mode');p1={}
 elseif f==2320 then p1={start=true}
 elseif f==2360 then p1={}
 elseif f==2400 then w(field('mode'),1);w(field('map'),3);w(field('dirty'),1);p1={start=true}
 elseif f==2440 then p1={}
 elseif f==2520 then
  check(r(field('scene'))==1,'maze room starts');fixture();w(field('wave'),20);w(field('intermission'),0);put16(field('remaining'),0);w(field('unlocked'),o.rail_id)
  -- Legal adjacent tiles exercise real crowd composites without body overlap.
  for i=0,o.enemies-1 do local group=math.floor(i/4);local member=i%4;put16(ea(i,'x'),72+(group%6)*48+(member%2)*16);put16(ea(i,'y'),72+math.floor(group/6)*44+math.floor(member/2)*16);w(ea(i,'hp'),120);w(ea(i,'type'),0);w(ea(i,'stun'),255);w(ea(i,'kx'),0);w(ea(i,'ky'),0);w(ea(i,'flash'),0) end
  tick0=u16(field('tick'))
 elseif f==2680 then
  local large=0;local rows={};for y=0,223 do rows[y]=0 end
  for i=0,127 do local hi=emu.read(512+math.floor(i/4),emu.memType.snesSpriteRam);local bits=math.floor(hi/2^((i%4)*2))%4
   if bits>=2 and emu.read(i*4+1,emu.memType.snesSpriteRam)<224 then large=large+1 end
   local top=emu.read(i*4+1,emu.memType.snesSpriteRam);local size=bits>=2 and 32 or 16
   if top<224 then for y=top,math.min(223,top+size-1) do rows[y]=rows[y]+size/8 end end
  end
  local maximum=0;for y=0,223 do maximum=math.max(maximum,rows[y]) end
  check(maximum<=32,'whole-sprite scanline budget stays below hardware tile limit ('..maximum..' tiles)')
  check(large>=2,'hardware OAM contains large cluster sprites');shot('horde-96-clusters')
 elseif f==3120 then
  local ticks=(u16(field('tick'))-tick0)%65536;check(ticks>=35,'96-enemy load advances '..ticks..' ticks in 600 video frames');check(groupsSeen and maxGrouped>=4,'32x32 composites group up to '..maxGrouped..' independently simulated zombies');shot('horde-late');p1={};p2={}
  local timings={};for stage,count in pairs(profile) do timings[#timings+1]=stage..'='..count end;log[#log+1]='PROFILE stage samples '..table.concat(timings,',')
 elseif f==3160 then
  -- Freeze AI via deathmatch rules to verify exact compositor pixels.
  fixture();w(field('mode'),2);w(field('intermission'),0);put16(field('remaining'),0);freezeTick=u16(field('tick'));refreshWrites=0;for i=0,111 do w(s.clusters+i,0)end
  for i=0,63 do local member=math.floor(i/16);local group=(i%16+member)%16;put16(0x7fd900+i*2,(freezeTick-16)%65536);put16(ea(i,'x'),144+(group%4)*48+(member%2)*16);put16(ea(i,'y'),128+math.floor(group/4)*40+math.floor(member/2)*16);w(ea(i,'hp'),120);w(ea(i,'type'),0);w(ea(i,'stun'),0);w(ea(i,'flash'),0) end
  -- Seed all eight cache slots with legal mixed-phase groups. Live allocation
  -- was separately exercised above; this fixture isolates texture reuse.
  for slot=0,7 do local a=s.clusters+slot*14;put16(a,136+(slot%4)*48);put16(a+2,120+math.floor(slot/4)*40);local member=0
   for i=0,63 do if(i%16+math.floor(i/16))%16==slot then w(a+4+member,i);member=member+1 end end
   w(a+12,4);w(a+13,0);w(s.cluster_dirty+slot,1);w(s.cluster_phase_valid+slot,0)
  end
 elseif f==3440 then
  check(maxUploadSeen and maxUploadSingle and dmaError==nil,'six terrain rows, two composite textures and the HUD fit one VBlank (seen='..tostring(maxUploadSeen)..', single='..tostring(maxUploadSingle)..', error='..tostring(dmaError)..')')
  check(eightUploadSeen and eightUploadSingle and dmaError==nil,'eight terrain rows and the HUD fit one VBlank without composites (seen='..tostring(eightUploadSeen)..', single='..tostring(eightUploadSingle)..', error='..tostring(dmaError)..')')
  check(refreshWrites<=32,'both cluster animation frames are cached ('..refreshWrites..' refreshes)');check(translated and refreshWrites==translationRefresh,'coherent cluster translation and unchanged facing reuse cached textures ('..refreshWrites..' after '..translationRefresh..')')
  local bytes={};for i=0,8191 do bytes[#bytes+1]=string.char(r(0x7f4000+i)) end
  local h=io.open(root..'/build/composite-atlas.bin','wb');h:write(table.concat(bytes));h:close()
  bytes={};for i=0,8191 do bytes[#bytes+1]=string.char(emu.read(0xa000+i,emu.memType.snesVideoRam))end
  h=io.open(root..'/build/composite-vram.bin','wb');h:write(table.concat(bytes));h:close();check(wramClears>0,'composite textures use WRAM clear DMA')
  local entries={};local four=false
  for slot=0,7 do local a=s.clusters+slot*14;local count=r(a+12)
   if count==4 then four=true end
   if count>1 and r(a+13)==1 then
    local members={};for j=0,count-1 do local i=r(a+4+j);members[#members+1]=string.format('{"id":%d,"x":%d,"y":%d}',i,u16(ea(i,'x')),u16(ea(i,'y'))) end
    entries[#entries+1]=string.format('{"slot":%d,"phase":%d,"x":%d,"y":%d,"members":[%s]}',slot,r(s.cluster_cache_phase+slot),u16(a),u16(a+2),table.concat(members,','))
   end
  end
  check(four,'four adjacent independent zombies share one 32x32 sprite');h=io.open(root..'/build/composites.json','w');h:write(string.format('{"player_x":%d,"clusters":[%s]}',u16(pa(0,'x')),table.concat(entries,',')));h:close();shot('composite-fixture')
 elseif f==3480 then
  w(field('scene'),0);w(field('menu'),4);w(field('dirty'),1);p1={a=true}
 elseif f==3520 then check(r(field('scene'))==4,'options menu opens');p1={}
 elseif f==3560 then p1={right=true}
 elseif f==3600 then p1={};check(r(settings('difficulty'))==1,'difficulty option changes');shot('options')
 elseif f==3640 then p1={b=true}
 elseif f==3680 then p1={};w(field('menu'),1)
 elseif f==3720 then p1={a=true}
 elseif f==3760 then p1={};check(r(field('scene'))==7,'room browser opens')
 elseif f==3800 then p1={left=true}
 elseif f==3840 then p1={};check(r(field('map'))==15,'room browser pages to room 16');shot('rooms')
 elseif f==3880 then p1={b=true}
 elseif f==3920 then p1={};w(field('menu'),5)
 elseif f==3960 then p1={a=true}
 elseif f==4000 then p1={};check(r(field('scene'))==5,'controls menu opens');w(field('menu'),1)
 elseif f==4040 then p1={right=true}
 elseif f==4080 then p1={};check(r(settings('bindings'))==1 and r(settings('bindings')+1)==0,'fire binding swaps with aim to keep buttons unique');shot('controls')
 elseif f==4120 then p1={b=true}
 elseif f==4160 then p1={};w(field('menu'),2)
 elseif f==4200 then p1={right=true}
 elseif f==4240 then p1={};check(r(settings('skin'))==1,'character selection changes')
 elseif f==4280 then p1={select=true}
 elseif f==4320 then p1={};check(r(field('scene'))==6,'upgrade chart opens')
 elseif f==4360 then p1={right=true}
 elseif f==4400 then p1={};check(r(field('list_scroll'))==7,'upgrade chart pages through milestones');shot('upgrades')
 elseif f==4440 then p1={b=true}
 elseif f==4480 then p1={};w(field('mode'),0);put16(field('highscore'),12345);put16(field('highscore')+2,0);put16(field('best_combo'),125);w(field('best_wave'),35);w(field('save_dirty'),1)
 elseif f==4540 then check(r(0x700000)==66 and r(0x700001)==90 and u16(0x700014)==12345,'cartridge writes settings and best score to SRAM');emu.reset()
 elseif f==4740 then
  check(r(field('scene'))==0,'cartridge reboots after reset');check(r(settings('difficulty'))==1 and r(settings('bindings'))==1 and r(settings('skin'))==1 and r(field('map'))==15,'SRAM restores difficulty, controls, character and room');check(u16(field('highscore'))==12345 and u16(field('best_combo'))==125 and r(field('best_wave'))==35,'SRAM restores local best records');shot('saved-title')
 elseif f==4780 then p1={start=true}
 elseif f==4820 then p1={}
 elseif f==5080 then check(r(field('wave'))==10 and r(field('unlocked'))==2,'intermediate starts wave ten with unlocks (wave '..r(field('wave'))..', weapon '..r(field('unlocked'))..')');fixture();p1={b=true}
 elseif f==5120 then
  local alive=false;for i=0,o.bullets-1 do if r(field('b')+i*o.bullet_size+6)>0 then alive=true end end;check(alive,'remapped B button fires in compiled ROM');p1={};fixture();w(field('unlocked'),o.charges_id);w(pa(0,'weapon'),o.charges_id);put16(pa(0,'ammo')+2*o.charges_id,1)
 elseif f==5160 then p1={b=true}
 elseif f==5200 then p1={};check(r(field('cells')+cell(248,200))==7,'charge pack placed with remapped fire');check(u16(pa(0,'ammo')+2*o.charges_id)==0,'charge placement spends last pack');shot('charge-pack')
 elseif f==5240 then p1={b=true}
 elseif f==5280 then check(r(field('cells')+cell(248,200))==0,'charge pack detonates with zero ammunition');p1={};w(0x70001c,r(0x70001c)+1);emu.reset()
 elseif f==5480 then check(r(field('scene'))==0 and r(settings('difficulty'))==0 and r(settings('bindings'))==0 and u16(field('highscore'))==0,'corrupted save checksum falls back to safe defaults');fixture();w(field('scene'),1);w(field('mode'),2);position(0,256,200);w(pa(1,'hp'),0)
  local kinds={0,1,2,3,4,5,6,8,9};for i,t in ipairs(kinds)do local c=10*32+8+i;tile(c,t==8 and 0 or t==9 and 7 or t,t==3 and 16 or 2);if t==8 then local a=field('blood')+math.floor(c/8);w(a,r(a)+2^(c%8))end end
   for i=0,7 do local c=9*32+8+i;local mask=2^(c%8);local at=math.floor(c/8);w(field('blood')+at,r(field('blood')+at)+mask);local density=math.floor(i/2);if density%2==1 then w(field('blood_more')+at,r(field('blood_more')+at)+mask)end;if density>=2 then w(field('blood_more')+96+at,r(field('blood_more')+96+at)+mask)end end
 elseif f==5580 then check_terrain();shot('terrain-proof')
 elseif f==5600 then position(0,256,360)
 elseif f==5700 then position(0,256,200)
 elseif f==5800 then check_terrain();shot('terrain-return')
 elseif f==5840 then
  fixture();w(field('mode'),0);position(0,256,200);w(pa(1,'hp'),0);tile(10*32+10,1,127);tile(10*32+11,2,2);tile(10*32+12,3,16);put16(ea(0,'x'),96);put16(ea(0,'y'),96);w(ea(0,'hp'),250);w(ea(0,'stun'),255);put16(s.flow_head,0);put16(s.flow_tail,0)
 elseif f==6240 then
  check(flowSaved,'native pathfinding completes its obstacle fixture');fixture();w(field('mode'),0);w(field('wave'),1);position(0,256,200);w(pa(1,'hp'),0);put16(field('tick'),0);put16(s.flow_head,0);put16(s.flow_tail,0);for i=0,767 do w(s.flow+i,255)end
  local xs={200,312,256,200,312,200,312,256};local ys={144,144,144,200,200,256,256,256};for i=0,7 do put16(ea(i,'x'),xs[i+1]);put16(ea(i,'y'),ys[i+1]);w(ea(i,'hp'),120);w(ea(i,'stun'),0);w(ea(i,'type'),0);w(ea(i,'cool'),0)end
 elseif f==6420 then
  check(steerProof,'native steering matches eight reference directions');fixture();w(field('mode'),0);w(field('wave'),1);position(0,256,200);w(pa(1,'hp'),0);put16(field('tick'),0);put16(s.flow_head,0);put16(s.flow_tail,0);for i=0,767 do w(s.flow+i,255)end;put16(ea(0,'x'),200);put16(ea(0,'y'),200);w(ea(0,'hp'),20);w(ea(0,'stun'),0);w(ea(0,'cool'),0);tile(cell(216,200),3,16)
 elseif f==6500 then check(r(field('health')+cell(216,200))<16 and u16(ea(0,'x'))<=203,'zombie attacks the wall that stops its movement');w(pa(0,'hp'),73);w(pa(0,'weapon'),1);put16(pa(0,'ammo')+2,400);w(field('notice_type'),2);w(field('notice_timer'),20)
 elseif f==6520 then
  check(u16(0x7f1000+8)%1024==448 and u16(0x7f1000+10)%1024==448 and u16(0x7f1000+12)%1024==452 and u16(0x7f1040+8)%1024==452 and u16(0x7f1040+14)%1024==452,'cached HUD updates health without a sound event');check(r(0x7f1680+24)==52 and r(0x7f1680+26)==48 and r(0x7f1680+28)==48,'cached HUD displays 400-round ammunition');check(r(0x7f16c0+4)==69,'cached HUD displays active notification');shot('hud-cache');w(pa(0,'hp'),25)
 elseif f==6540 then
  check(u16(0x7f1008)%1024==448 and u16(0x7f100e)%1024==448 and u16(0x7f1048)%1024==448 and u16(0x7f104a)%1024==448 and u16(0x7f104c)%1024==452 and u16(0x7f104e)%1024==452,'health drains top row then bottom left to right');w(pa(0,'hp'),94)
 elseif f==6560 then
  check(u16(0x7f1008)==0x7dc3 and u16(0x7f100a)%1024==452 and u16(0x7f104e)%1024==452,'partial health tick empties from its left edge');shot('health-direction')
 elseif f==6580 then check(r(0x7f16c0+4)==82,'cached HUD replaces expired notification');w(field('scene'),0);w(field('mode'),0);w(field('map'),0);w(settings('difficulty'),0);w(field('dirty'),1);p1={start=true}
 elseif f==6620 then p1={}
 elseif f==6880 then
  local alive=0;for i=0,95 do if r(ea(i,'hp'))>0 then alive=alive+1 end end;check(r(field('wave'))==1 and alive==10 and u16(field('remaining'))==2,'opening wave caps at ten zombies with gradual reinforcements');shot('opening-horde');for i=0,95 do w(ea(i,'hp'),0)end;w(s.crowd_stale,1);put16(field('remaining'),0);put16(s.round_elapsed,599)
 elseif f==6960 then
  local alive=0;for i=0,95 do if r(ea(i,'hp'))>0 then alive=alive+1 end end;check(r(field('wave'))==2 and alive>=4 and alive<=12,'next round follows the elapsed-time and cleared-crowd thresholds');shot('rolling-wave');w(field('scene'),0);w(field('mode'),0);w(field('map'),0);w(field('menu'),2);w(settings('skin'),0);w(field('dirty'),1);p1={}
 elseif f==7000 then shot('character-sarge');p1={right=true}
 elseif f==7040 then p1={};check(r(settings('skin'))==1,'selection cycles to Orange');shot('character-scout')
 elseif f==7080 then p1={right=true}
 elseif f==7120 then p1={};check(r(settings('skin'))==2,'selection cycles to Green');shot('character-doc')
 elseif f==7160 then p1={right=true}
 elseif f==7200 then p1={};check(r(settings('skin'))==3,'selection cycles to Purple');shot('character-rook')
 elseif f==7240 then p1={start=true}
 elseif f==7280 then p1={}
 elseif f==7360 then check(r(field('scene'))==1 and mathMode==0,'starting from character menu restores opaque gameplay');check(soundKeyOns>0,'SPC700 triggers sound voices ('..soundKeyOns..' key-ons)');check(dmaError==nil,dmaError or 'video DMA stays in blanking');finish('PASS compiled SNES ROM')
 end
 if f>6240 and f<6420 and not steerProof and u16(field('tick'))==8 and r(s.perf_stage)<9 then
  local xs={202,310,256,202,310,202,310,256};local ys={146,146,146,200,200,254,254,254};for i=0,7 do check(u16(ea(i,'x'))==xs[i+1] and u16(ea(i,'y'))==ys[i+1],'native movement direction '..i)end;steerProof=true
 end
 if f>5840 and f<6240 and not flowSaved and u16(s.flow_head)==u16(s.flow_tail) and u16(s.flow_tail)>700 and r(s.perf_stage)~=12 then
  local bytes={};for i=0,767 do bytes[#bytes+1]=string.char(r(s.flow+i))end;local h=io.open(root..'/build/flow-result.bin','wb');h:write(table.concat(bytes));h:close()
  bytes={};for i=0,767 do bytes[#bytes+1]=string.char(r(field('cells')+i))end;h=io.open(root..'/build/flow-cells.bin','wb');h:write(table.concat(bytes));h:close();flowSaved=true
 end
 if f>980 and f<1060 then
  if r(ea(0,'kx'))>0 and r(ea(0,'stun'))>0 then knockSeen=true end
  enemyMax=math.max(enemyMax,u16(ea(0,'x')))
  for i=0,o.fx_count-1 do local a=field('fx')+i*o.fx_size;if r(a+6)>0 and r(a+7)==1 then particleSeen=true end end
 end
 if f>6580 and f<6960 then w(pa(0,'inv'),90)end
 if f>=2520 and f<3120 then
  if s.perf_stage then local stage=r(s.perf_stage);profile[stage]=(profile[stage] or 0)+1 end
  w(pa(0,'inv'),90);w(pa(1,'inv'),90)
  if u16(s.render_clusters)>=2 then groupsSeen=true end;if u16(s.render_grouped)>maxGrouped then maxGrouped=u16(s.render_grouped) end
 end
 end)
 if not ok then shot('failure');finish('FAIL frame '..f..': '..tostring(err)) end
end,emu.eventType.endFrame)
