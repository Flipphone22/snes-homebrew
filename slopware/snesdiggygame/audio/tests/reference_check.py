"""Compare logical tracker state and real DSP writes with pinned FT2 automation."""
import csv, ctypes, json, math, os, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from xm import read_xm
from arrange import apply_arrangement

def read_trace(path, index):
    result={}
    with path.open() as f:
        for row in csv.DictReader(f):
            r={k:int(v) for k,v in row.items()}
            key=(r['track'],r['tick'],r[index])
            if key in result:raise AssertionError('duplicate trace key '+str(key))
            result[key]=r
    return result

def check(out,logical_only=False):
    gcc=Path(os.environ.get('AUDIO_REFERENCE_GCC','C:/msys64/mingw64/bin/gcc.exe'))
    library=out/'ft2-reference.dll'
    cmd=[str(gcc),'-O2','-shared','-o',str(library),str(ROOT/'tests/reference_bridge.c')]
    env=os.environ.copy();env['PATH']=str(gcc.parent)+';'+env['PATH']
    subprocess.run(cmd,check=True,env=env)
    ref=ctypes.CDLL(str(library));ref.ref_get.restype=ctypes.c_double
    actual=read_trace(out/'native-trace.csv','voice')
    hardware={} if logical_only else read_trace(out/'slot-trace.csv','slot')
    errors=[];compared=0;max_pitch=0;max_gain=0;hardware_compared=0
    research=ROOT.parent/'research/audio'
    selection={s['id']:s for s in json.loads((research/'music-selection.json').read_text())['music']}
    policy=json.loads((ROOT/'sample-policy.json').read_text())
    for track,name,base in [(3,'devhell2',0),(2,'devhell1',4),(1,'ognomo-7basement',8),(0,'my-street',16)]:
        if not any(tr==track for tr,t,v in actual):continue
        m=read_xm(research/selection[name]['source']);ref.ref_reset()
        arrangement=json.loads((ROOT/'arrangements'/f'{name}.json').read_text())
        m,_=apply_arrangement(m,arrangement)
        for id,ins in enumerate(m['instruments'],1):
            meta=[];points=[]
            for kind in ('volume','panning'):
                e=ins.get(kind+'_envelope',dict(flags=0,points=[],sustain=0,loop_start=0,loop_end=0))
                meta.extend([e['flags'],len(e['points']),e['sustain'],e['loop_start'],e['loop_end']])
                points.extend([v for point in e['points'] for v in point]+[0]*(24-len(e['points'])*2))
            vib=ins.get('vibrato',dict(type=0,sweep=0,depth=0,rate=0))
            s=ins['samples'][0] if ins['samples'] else dict(volume=0,panning=128,relative_note=0,finetune=0)
            factor=policy.get('tracks',{}).get(name,{}).get(f'{id}:0',policy['default'])['downsample']
            meta.extend([vib[k] for k in ('type','sweep','depth','rate')]+[ins.get('fadeout',0),s['volume'],s['panning'],s['relative_note']-12*int(math.log2(factor)),s['finetune']])
            ref.ref_instrument(id,(ctypes.c_int*len(meta))(*meta),(ctypes.c_int*48)(*points))
        last=max(t for tr,t,v in actual if tr==track);order=0;row=0
        pending=[False]*8;prior_triggers=[0]*8;prior_owner=[255]*6;prior_inst=[0]*6;keys=[0]*6
        for tick in range(1,last+1):
            sub=(tick-1)%m['speed']
            if sub==0:
                ref.ref_position(row)
                events=m['patterns'][m['orders'][order]][row]
                for voice,event in enumerate(events):ref.ref_row(voice,*event)
            ref.ref_step(sub);states=[]
            for voice in range(m['channels']):
                a=actual.get((track,tick,voice))
                if a is None:errors.append(f'{name} tick {tick} voice {voice}: missing logical trace');continue
                where=f'{name} tick {tick} voice {voice}'
                inst=int(ref.ref_get(voice,5));triggers=int(ref.ref_get(voice,8))
                if triggers!=prior_triggers[voice]:pending[voice]=True
                prior_triggers[voice]=triggers
                if (a['order'],a['row'],a['subtick'])!=(order,row,sub):errors.append(where+': sequence position mismatch')
                if a['global_volume']!=int(ref.ref_get(voice,9)):errors.append(where+': global volume mismatch')
                if a['instrument']!=(inst+base if inst else 0):errors.append(where+': playing instrument mismatch')
                if a['keyons']!=triggers or a['vib_speed']!=int(ref.ref_get(voice,7)):errors.append(where+': logical trigger/vibrato speed mismatch')
                pan=ref.ref_get(voice,4);vol=ref.ref_get(voice,2);final=ref.ref_get(voice,1)
                pitch=min(16383,round(8363*2**((4608-final)/768)*4096/32000)) if inst else 0
                gains=[64*vol*math.sqrt((256-pan)/128),64*vol*math.sqrt(pan/128)] if inst else [0,0]
                states.append((inst,pitch,gains))
                if not inst:continue
                compared+=1;period=int(ref.ref_get(voice,0))
                if logical_only:
                    if a['fade']!=int(ref.ref_get(voice,3)):errors.append(where+': fade state mismatch')
                    if a['vib_pos']!=int(ref.ref_get(voice,10)):errors.append(where+': auto-vibrato phase mismatch')
                pe=abs(a['pitch']-pitch) if a.get('needed',1) else 0
                ge=max(abs(a[k]-g) for k,g in zip(('vol_l','vol_r'),gains)) if a.get('needed',1) else 0
                max_pitch=max(max_pitch,pe);max_gain=max(max_gain,ge)
                if a['period']!=period or pe>1 or ge>2:
                    errors.append(where+f': period {a["period"]}/{period}, pitch {a["pitch"]}/{pitch}, gain {a["vol_l"]},{a["vol_r"]}/{gains}')
            if len(states)!=m['channels']:continue
            for slot in range(6):
                if logical_only:break
                h=hardware.get((track,tick,slot))
                if h is None:errors.append(f'{name} tick {tick}: missing DSP slot {slot}');continue
                if m['channels']<=6:pair=[slot]
                else:
                    definition=arrangement['slots'][slot]
                    pair=[n-1 for n in definition['sources']] if isinstance(definition,dict) else [definition-1]
                owner=pair[(tick-1)%len(pair)]
                # The arrangement's zero-gain preference uses quantized slot gain.
                a=actual[track,tick,owner]
                if len(pair)==2 and a['vol_l']==0 and a['vol_r']==0:owner=pair[1] if owner==pair[0] else pair[0]
                inst,pitch,gains=states[owner]
                if not inst:owner=255
                if h['owner']!=owner:errors.append(f'{name} tick {tick} slot {slot}: owner {h["owner"]}/{owner}')
                if owner==255:
                    if h['vol_l'] or h['vol_r']:errors.append(f'{name} tick {tick}: unused hardware voice audible')
                    prior_owner[slot]=255
                    continue
                if prior_owner[slot]==255 or prior_inst[slot]!=inst or (prior_owner[slot]==owner and pending[owner]):keys[slot]=(keys[slot]+1)%256
                prior_owner[slot]=owner;prior_inst[slot]=inst;pending[owner]=False
                if h['keyons']!=keys[slot]:errors.append(f'{name} tick {tick} slot {slot}: DSP key-on policy mismatch')
                if h['instrument']!=inst+base:errors.append(f'{name} tick {tick} slot {slot}: DSP sample mismatch')
                gain=h.get('music_gain',48)
                if h.get('mute',0)&(1<<slot):gain=0
                ge=max(abs(h[k]-min(127,g*gain/64)) for k,g in zip(('vol_l','vol_r'),gains))
                # Propagate the logical integer-gain tolerance through the bus
                # gain, including the final half-step rounding allowance.
                tolerance=max(2,2*gain/64+0.5)
                if abs(h['pitch']-pitch)>1 or ge>tolerance:errors.append(f'{name} tick {tick} slot {slot}: DSP pitch/gain mismatch')
                hardware_compared+=1
            if sub==m['speed']-1:
                jump=ref.ref_jump()
                if jump>=0:row=jump
                else:
                    row+=1
                    if row==len(m['patterns'][m['orders'][order]]):
                        row=0;order+=1
                        if order==len(m['orders']):
                            order=m['restart']
                            if arrangement.get('restart_global_volume'):ref.ref_global(arrangement['restart_global_volume'])
    report={'compared_voice_ticks':compared,'compared_hardware_voice_ticks':hardware_compared,
        'logical_only':logical_only,
        'max_pitch_register_error':max_pitch,'max_volume_register_error':max_gain,
        'error_count':len(errors),'first_errors':errors[:30],'compiler_command':cmd,
        'reference':json.loads((ROOT/'tests/reference/provenance.json').read_text()),
        'scope':('observed logical-context prefixes: sequence, effects, rendered pitch/gain, release fade and vibrato phase; hardware handoff assertions are separate' if logical_only else
            'complete source/arranged sequence, FT2 automation, slides, linear portamento, vibrato, global volume, pattern loops, delayed notes, plus authored six-slot arpeggio and actual DSP key-on/pitch/gain/sample writes')}
    (out/'reference-check.json').write_text(json.dumps(report,indent=2)+'\n')
    print('FT2 reference comparison:',compared,'logical voice ticks;',hardware_compared,'hardware voice ticks;',len(errors),'errors;',out,flush=True)
    if errors:raise AssertionError('\n'.join(errors[:10]))
    return report

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser();parser.add_argument('out',nargs='?',type=Path)
    parser.add_argument('--logical-only',action='store_true');args=parser.parse_args()
    check(args.out or Path((ROOT/'build/latest-native-run.txt').read_text().strip()),args.logical_only)
