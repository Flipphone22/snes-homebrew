local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/pacing-symbols.lua');local cpu=emu.memType.cpu
local frame,last,intervals,worst=0,nil,{},0;local buildActive=false;local headPops,rowPops,maxHeads,maxRows=0,0,0,0;local costs={};local prior,stamp=0,0;local late={};local fallbackFrames,fallbackActors=0,0;local groupPops,maxGroups,texturePops,maxTextures=0,0,0,0
local forcedDeadline=nil;local forcedGuard=false
local function r(a)return emu.read(a,cpu)end;local function u(a)return r(a)+256*r(a+1)end
local function fail(msg)local f=assert(io.open(root..'/build/pacing-proof.json','w'));f:write(msg);f:close();emu.stop(1)end
local function record_presentation()
 local now=emu.getState().masterClock;if stamp>0 then costs[prior]=(costs[prior]or 0)+now-stamp end;stamp=now
 if frame>=3800 and u(s.g+4)>=32 then
  if last then local gap=frame-last;intervals[gap]=(intervals[gap]or 0)+1;worst=math.max(worst,gap);if gap~=2 then local parts={};for i=1,14 do parts[#parts+1]='\"'..i..'\":'..(costs[i]or 0)end;late[#late+1]='{\"tick\":'..u(s.g+4)..',\"gap\":'..gap..',\"costs\":{'..table.concat(parts,',')..'}}'end end;last=frame;costs={}
 end
end
if s.presented_frames then emu.addMemoryCallback(record_presentation,emu.callbackType.write,s.presented_frames,s.presented_frames,cpu)end
emu.addMemoryCallback(function(a,v)
 local now=emu.getState().masterClock
 if stamp>0 then costs[prior]=(costs[prior]or 0)+now-stamp end;prior=v;stamp=now
 if v==8 and not s.presented_frames then record_presentation()end
 if v==7 and frame>=200 and s.cluster_refresh_deferred then
  local alive=0;for i=0,95 do if r(s.g+1744+i*11)>0 then alive=alive+1 end end
  if frame>=3800 and alive~=96 then fail('FAIL crowd population changed: '..alive);return end
  local fallback=0
  for slot=0,7 do local at=s.clusters+slot*14;local count=r(at+12)
   if count>=4 and r(s.cluster_dirty+slot)~=0 then for member=0,count-1 do
    local id=r(at+4+member);if r(s.used+id)~=0 then fail('FAIL dirty composite suppressed individual actor '..id);return end;fallback=fallback+1
   end end
  end
  if fallback>0 then fallbackFrames=fallbackFrames+1;fallbackActors=fallbackActors+fallback end
 end
 if v==5 then texturePops=0 end
 -- Faster/slower pursuit can avoid natural deadline misses entirely. Exercise
 -- the optional-refresh guard once, outside the measured interval window.
 if v==5 and not forcedGuard and frame>=2600 and frame<2800 and s.cluster_refresh_deferred then
  local available=false
  for slot=0,7 do if r(s.clusters+slot*14+12)>=4 and r(s.clusters+slot*14+13)~=0 then emu.write(s.cluster_dirty+slot,1,cpu);available=true end end
  if available then
   forcedGuard=true;forcedDeadline=u(s.last_frame);local deadline=(u(s.frame_count)-4)%65536
   emu.write(s.last_frame,deadline%256,cpu);emu.write(s.last_frame+1,math.floor(deadline/256),cpu)
  end
 end
 if v==6 and forcedDeadline then emu.write(s.last_frame,forcedDeadline%256,cpu);emu.write(s.last_frame+1,math.floor(forcedDeadline/256),cpu);forcedDeadline=nil end
 if v==6 and s.cluster_refresh_deferred then maxTextures=math.max(maxTextures,texturePops);if texturePops>1 then fail('FAIL multiple texture refreshes in one update')end end
 if v==5 and buildActive then
  buildActive=false
  maxHeads=math.max(maxHeads,headPops);maxRows=math.max(maxRows,rowPops);maxGroups=math.max(maxGroups,groupPops);if headPops>2 or rowPops>48 or groupPops>1 then fail('FAIL search exceeded its work budget')end
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
if s.cluster_search_heads then
 emu.addMemoryCallback(function()headPops=0;rowPops=0;groupPops=0;buildActive=true end,emu.callbackType.exec,s.native_cluster_build+0x800000,s.native_cluster_build+0x800000,cpu)
 emu.addMemoryCallback(function(a,v)if buildActive and v<2 then headPops=headPops+1 end end,emu.callbackType.write,s.cluster_search_heads,s.cluster_search_heads,cpu)
 emu.addMemoryCallback(function(a,v)if buildActive and v<48 then rowPops=rowPops+1 end end,emu.callbackType.write,s.cluster_search_rows,s.cluster_search_rows,cpu)
 for slot=0,7 do local at=s.clusters+slot*14+12;emu.addMemoryCallback(function(a,v)if buildActive and v>=4 then groupPops=groupPops+1 end end,emu.callbackType.write,at,at,cpu)end
 emu.addMemoryCallback(function()texturePops=texturePops+1 end,emu.callbackType.write,s.cluster_refresh_slot,s.cluster_refresh_slot,cpu)
end
emu.addEventCallback(function()frame=frame+1;if frame==4399 then
 local f=assert(io.open(root..'/build/pacing-proof.json','w'));local parts={};for gap,n in pairs(intervals)do parts[#parts+1]='"'..gap..'":'..n end
 f:write('{"status":"measured","forced_deadline_guard":'..tostring(forcedGuard)..',"worst_interval_frames":'..worst..',"max_new_groups_per_update":'..maxGroups..',"max_texture_refreshes_per_update":'..maxTextures..',"fallback_frames":'..fallbackFrames..',"fallback_actor_draws":'..fallbackActors..',"deferred_refreshes":'..(s.cluster_refresh_deferred and u(s.cluster_refresh_deferred)or 0)..',"max_heads_per_update":'..maxHeads..',"max_bins_per_update":'..maxRows..',"late":['..table.concat(late,',')..'],"intervals":{'..table.concat(parts,',')..'}}');f:close()
end end,emu.eventType.endFrame)
local f=assert(io.open(root..'/tests/perf.lua'));local script=f:read('*a');f:close();script=script:gsub('/build/symbols.lua','/build/pacing-symbols.lua'):gsub('/build/perf%-result.txt','/build/pacing-perf-result.txt');assert(load(script))()
