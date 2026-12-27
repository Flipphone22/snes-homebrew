local root=os.getenv('SNES_ZOMBIES_ROOT');local s=dofile(root..'/build/grid-reference-symbols.lua');local o=dofile(root..'/build/offsets.lua');local cpu=emu.memType.cpu
local frame,checks,incremental,rebuilds,moved=0,0,0,0,0
local headWrites,bulk,totalWrites,active=0,0,0,false
local stamp,clocks=0,0
local function r(a)return emu.read(a,cpu)end
local function u(a)return r(a)+256*r(a+1)end
local function before()
 if frame<200 then return end
 headWrites=0;active=true;stamp=emu.getState().masterClock
 if r(s.grid_stale)~=0 then rebuilds=rebuilds+1 elseif u(s.grid_moved_count)>0 then incremental=incremental+1;moved=moved+u(s.grid_moved_count)end
end
local function after()
 if frame<200 then return end
 clocks=clocks+emu.getState().masterClock-stamp
 local heads,nexts,prevs={},{},{}
 for i=0,191 do heads[i]=255 end
 for i=0,95 do local at=s.g+o.e+i*o.enemy_size;if r(at+o.e_hp)>0 then local cell=math.floor(u(at+o.e_y)/32)*16+math.floor(u(at+o.e_x)/32);if cell<192 then prevs[i]=255;if heads[cell]~=255 then prevs[heads[cell]]=i end;nexts[i]=heads[cell];heads[cell]=i end end end
 for i=0,191 do assert(r(s.enemy_head+i)==heads[i],'grid head differs from full rebuild: bin '..i..' frame '..frame)end
 if s.grid_predecessors then for i,v in pairs(prevs)do assert(r(s.grid_predecessors+i)==v,'grid predecessor differs for actor '..i..' frame '..frame)end end
 for i,v in pairs(nexts)do assert(r(s.enemy_next+i)==v,'grid collision order differs for actor '..i..' frame '..frame)end
 assert(u(s.grid_moved_count)==0,'pending movements not drained');checks=checks+1;active=false;totalWrites=totalWrites+headWrites;if headWrites>=192 then bulk=bulk+1 end
end
for _,bank in ipairs({0x800000,0x7e0000})do local at=s.native_enemy_grid+bank;emu.addMemoryCallback(before,emu.callbackType.exec,at,at,cpu);emu.addMemoryCallback(after,emu.callbackType.exec,at+4,at+4,cpu)end
emu.addEventCallback(function()frame=frame+1;if frame==2599 then assert(incremental>50 and moved>100,'incremental grid was not exercised');local f=assert(io.open(root..'/build/grid-reference-proof.json','w'));f:write('{"checks":'..checks..',"incremental_drains":'..incremental..',"rebuilt":'..rebuilds..',"moved":'..moved..',"bulk_rebuilds":'..bulk..',"head_writes":'..totalWrites..',"query_master_clocks":'..clocks..'}');f:close()end end,emu.eventType.endFrame)
local f=assert(io.open(root..'/tests/survival_perf.lua'));local t=f:read('*a');f:close();t=t:gsub('/build/survival%-symbols.lua','/build/grid-reference-symbols.lua'):gsub('/build/survival%-perf%-result.txt','/build/grid-reference-perf-result.txt');assert(load(t))()

emu.addMemoryCallback(function()if active then headWrites=headWrites+1 end end,emu.callbackType.write,s.enemy_head,s.enemy_head+191,cpu)
