from pathlib import Path
import sys,os,json,shutil,hashlib
sys.path.insert(0,'tests');from run_multicart_perf import ROOT,mapping,lua_symbols,run
label=sys.argv[1];out=ROOT/'build/full-pack-profile'/label;out.mkdir(parents=True,exist_ok=True)
base=ROOT/('build/before-horde-performance/optimized'if label=='baseline'else'build/optimized')
rom=out/'profile.sfc';shutil.copyfile(base/'SNESZombies.sfc',rom);lua_symbols(out/'symbols.lua',mapping(base/'SNESZombies.map'))
s=(ROOT/'tests/horde_present.lua').read_text();a=s.index('local records=');s=s[:a]+'''local profileStage,profileClock,profileTotals,profileBatch=nil,0,{},0
local function profileSave()
 local f=assert(io.open(out..'/clocks-'..stage..'.json','w'));local rows={}
 for k,v in pairs(profileTotals)do rows[#rows+1]='"'..k..'":'..v end
 f:write('{"batch_calls":'..profileBatch..',"stages":{'..table.concat(rows,',')..'}}');f:close()
end
'''+s[a:];s=s.replace('presents=0;maxMembers=0;maxVisible=0','presents=0;maxMembers=0;maxVisible=0;profileStage=nil;profileClock=0;profileTotals={};profileBatch=0')
a=s.index('emu.addEventCallback(function()');s=s[:a]+'''emu.addMemoryCallback(function(a,v)
 if stage==0 or finished or pendingSetup then return end
 local now=emu.getState().masterClock
 if profileClock>0 then profileTotals[profileStage]=(profileTotals[profileStage]or 0)+now-profileClock end
 profileStage=v;profileClock=now
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
emu.addMemoryCallback(function()if stage>0 and not pendingSetup then profileBatch=profileBatch+1 end end,emu.callbackType.exec,s.native_enemy_batch+0x800000,s.native_enemy_batch+0x800000,cpu)
'''+s[a:];s=s.replace('if presents>=12 then','if presents>=12 then\n  profileSave()')
script=out/'fixture.lua';script.write_text(s)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();env['SNES_HORDE_OUT']=out.as_posix();run(script,rom,env)
results=[]
for i in [1,2]:
 q=json.loads((out/('clocks-'+str(i)+'.json')).read_text());q['ordinary_horde_phase_clocks']=sum(q['stages'].get(str(k),0)for k in [4,5,6]);results.append(q)
report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'fixture_sha256':hashlib.sha256(script.read_bytes()).hexdigest(),'scope':'two 12-presentation packed fixtures; exact elapsed master clocks by phase, including any NMI interrupts','cases':results}
(out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
