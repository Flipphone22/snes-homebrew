"""Compile the resident arrangements into SPC lookup tables."""
import json, math
from pathlib import Path
from convert import convert, RESEARCH, ROOT
from xm import read_xm
from events import encode_rows
from arrange import apply_arrangement
from overlap_policy import compile_policy
from sfx_data import generate as generate_sfx

TRACKS=('devhell2','devhell1','ognomo-7basement','my-street')

def envelope_values(env):
    if not env['flags']&1:return [64]
    points=env['points'];out=[]
    if not points or points[0][0]!=0:raise ValueError('native envelope must start at tick 0')
    for (x,y),(xx,yy) in zip(points,points[1:]):
        if xx<=x:raise ValueError('native envelope points must increase')
        # FT2 interpolates with a truncated signed 8.8 step, then uses the high byte.
        delta=int((yy-y)*256/(xx-x))
        out.extend(max(0,min(64,(y*256+delta*t)>>8)) for t in range(xx-x))
    return out+[points[-1][1]]

def generate():
    generate_sfx()
    lines=['/* Generated from preserved source XM. Do not edit. */',f'#define NATIVE_SONGS {len(TRACKS)}']
    def emit(name,data,typ='uint8_t'):
        assembly_table=(name in ('native_env_flags','native_env_values','native_sine','native_pitch_table','native_pitch_delta',
                'native_vib_depth','native_vib_rate','native_vib_type','native_vib_sweep_lo','native_vib_sweep_hi') or
            name.startswith(('native_env_start_','native_env_end_','native_env_sustain_',
                'native_env_loop_start_','native_env_loop_end_','native_fadeout_')))
        linkage='const' if assembly_table else 'static const'
        lines.append(f'{linkage} {typ} {name}[{len(data)}]={{'+','.join(map(str,data))+'};')
        if typ in ('uint16_t','int16_t') and len(data)<=256:
            emit(name+'_lo',[v&255 for v in data]);emit(name+'_hi',[(v>>8)&255 for v in data])
    depth=json.loads((ROOT/'arrangements/depth.json').read_text())
    if depth['band_width_rows']!=48 or depth['endpoint_hysteresis_rows']!=4 or depth['entry_cue']!={'order':0,'row':0}:
        raise ValueError('depth engine currently supports 48-row bands, four-row hysteresis and start cues only')
    pairs=depth['pairs'];canonical=list(reversed(TRACKS))
    if len(pairs)!=3:raise ValueError('depth requires all three adjacent pairs')
    for i,pair in enumerate(pairs):
        if (pair['from'],pair['to'])!=tuple(canonical[i:i+2]) or sorted(pair['slots'])!=list(range(6)):
            raise ValueError('invalid depth pair or slot permutation')
        if not 4<=pair['start_row']<=65483 or (i and pair['start_row']<pairs[i-1]['start_row']+56):
            raise ValueError('depth bands must be ordered and leave room for endpoint hysteresis')
    emit('depth_band_start',[p['start_row'] for p in pairs],'uint16_t')
    emit('depth_slot_order',[s for p in pairs for s in p['slots']])
    _,_,down,up,_=compile_policy()
    emit('depth_lower_down',down)
    emit('depth_upper_up',up)
    offsets=[];orders=[];counts=[];speeds=[];bpms=[];restarts=[];bases=[]
    channels=[];slot_a=[];slot_b=[];restart_gain=[]
    pattern_offsets=[];pattern_rows=[];pattern_data=[]
    samples=[0];loops=[0];bank=[];instrument_base=[];instruments=[]
    sample_vol=[64];sample_pan=[128];sample_tune=[0];env_data=[];env_start=[0];env_end=[0]
    env_flags=[0];env_sustain=[0];env_loop_start=[0];env_loop_end=[0]
    vib_type=[0];vib_depth=[0];vib_rate=[0];vib_sweep=[0];fadeout=[0]
    selection={s['id']:s for s in json.loads((RESEARCH/'music-selection.json').read_text())['music']}
    for track in TRACKS:
        report=convert(track);m=read_xm(RESEARCH/selection[track]['source'])
        arrangement=json.loads((ROOT/'arrangements'/f'{track}.json').read_text())
        if arrangement.get('entry_order',0)!=0 or arrangement.get('entry_row',0)!=0:
            raise ValueError(f'{track}: native entry currently supports only initialized order 0 / row 0')
        m,_=apply_arrangement(m,arrangement);channels.append(m['channels'])
        restart_gain.append(arrangement.get('restart_global_volume',0))
        if m['channels']>6:
            for slot in arrangement['slots']:
                pair=slot['sources'] if isinstance(slot,dict) else [slot]
                slot_a.append(pair[0]-1 if pair[0] is not None else 255)
                slot_b.append(pair[1]-1 if len(pair)>1 else 255)
        else:
            slot_a.extend(i if slot is not None else 255 for i,slot in enumerate(arrangement['slots']))
            slot_b.extend([255]*6)
        if not m['linear']:raise ValueError('initial resident runtime requires XM linear periods')
        instrument_base.append(len(instruments))
        # Resolve original note maps before selecting resident sample entries.
        # The selected scores use one sample per instrument; fail if that changes.
        used=[set() for _ in m['instruments']];current=[0]*m['channels']
        for p in m['orders']:
            for row in m['patterns'][p]:
                for ch,(n,i,vol,fx,param) in enumerate(row):
                    if i:current[ch]=i
                    if 1<=n<=96 and current[ch]:
                        ins=m['instruments'][current[ch]-1]
                        if ins['samples']:used[current[ch]-1].add(ins['note_map'][n-1])
        brr=(ROOT/'build/converted'/track/'samples.brr').read_bytes();bank_base=len(bank);bank.extend(brr)
        # Bank metadata carries any explicit sample-rate/tuning adaptation.
        for ii,ins in enumerate(json.loads((ROOT/'build/converted'/track/'instruments.json').read_text())):
            if len(used[ii])>1:raise ValueError(f'{track} instrument {ii+1}: multiple used note-map samples require runtime mapping')
            if ins.get('panning_envelope',{}).get('flags',0)&1:raise ValueError('native panning envelope not implemented')
            index=next(iter(used[ii]),0);instruments.append(ins)
            if ins['samples']:
                s=ins['samples'][index]
                entry=next(x for x in report['samples'] if x['instrument']==ii+1 and x['sample']==index)
            else:s=dict(volume=0,panning=128,relative_note=0,finetune=0);entry={'bytes':0}
            if entry['bytes']:
                samples.append(bank_base+entry['start'])
                loops.append(bank_base+(entry['loop'] if entry['loop'] is not None else entry['start']))
            else:
                samples.append(len(bank));loops.append(len(bank));bank.extend([1,0,0,0,0,0,0,0,0])
            sample_vol.append(s['volume']);sample_pan.append(s['panning'])
            sample_tune.append(s['relative_note']*64+(s['finetune']//8)*4)
            env=ins.get('volume_envelope',dict(flags=0,points=[]));values=envelope_values(env)
            env_start.append(len(env_data));env_end.append(len(values)-1);env_data.extend(values)
            env_flags.append(env['flags']);points=env['points']
            for dest,key in [(env_sustain,'sustain'),(env_loop_start,'loop_start'),(env_loop_end,'loop_end')]:
                dest.append(points[env[key]][0] if env['flags']&1 else 0)
            vib=ins.get('vibrato',dict(type=0,depth=0,rate=0,sweep=0));vib_type.append(vib['type']);vib_depth.append(vib['depth'])
            vib_rate.append(vib['rate']);vib_sweep.append((vib['depth']<<8)//vib['sweep'] if vib['sweep'] else 0)
            fadeout.append(ins.get('fadeout',0))
        offsets.append(len(orders));counts.append(len(m['orders']));orders.extend(m['orders'])
        speeds.append(m['speed']);bpms.append(m['bpm']);restarts.append(m['restart']);bases.append(len(pattern_offsets))
        for rows in m['patterns']:
            pattern_offsets.append(len(pattern_data));pattern_rows.append(len(rows))
            pattern_data.extend(encode_rows(rows))
    emit('native_order_offsets',offsets,'uint16_t');emit('native_orders',orders)
    emit('native_order_counts',counts);emit('native_speeds',speeds);emit('native_bpms',bpms)
    emit('native_restarts',restarts);emit('native_pattern_bases',bases)
    emit('native_channels',channels);emit('native_slot_a',slot_a);emit('native_slot_b',slot_b)
    emit('native_restart_gain',restart_gain)
    emit('native_pattern_offsets',pattern_offsets,'uint16_t');emit('native_pattern_rows',pattern_rows,'uint16_t')
    emit('native_events',pattern_data);emit('native_instrument_bases',instrument_base)
    emit('native_brr',bank);emit('native_sample_starts',samples,'uint16_t');emit('native_sample_loops',loops,'uint16_t')
    emit('native_sample_vol',sample_vol);emit('native_sample_pan',sample_pan);emit('native_sample_tune',sample_tune,'int16_t')
    emit('native_env_values',env_data);emit('native_env_start',env_start,'uint16_t');emit('native_env_end',env_end,'uint16_t')
    for name,values in [('flags',env_flags),('sustain',env_sustain),('loop_start',env_loop_start),('loop_end',env_loop_end)]:
        emit('native_env_'+name,values,'uint16_t' if name!='flags' else 'uint8_t')
    emit('native_vib_type',vib_type);emit('native_vib_depth',vib_depth);emit('native_vib_rate',vib_rate)
    emit('native_vib_sweep',vib_sweep,'uint16_t');emit('native_fadeout',fadeout,'uint16_t')
    emit('native_sine',[round(-64*math.sin(i*math.pi/128)) for i in range(256)],'int8_t')
    emit('native_manual_sine',[0,24,49,74,97,120,141,161,180,197,212,224,235,244,250,253,255,253,250,244,235,224,212,197,180,161,141,120,97,74,49,24])
    # Quarter-semitone pitch table, interpolated to one linear-period unit.
    pitches=[min(16383,round(8363*2**((4608-i*16)/768)*4096/32000)) for i in range(481)]
    emit('native_pitch_table',pitches,'uint16_t')
    deltas=[a-b for a,b in zip(pitches,pitches[1:])]+[0]
    assert max(deltas)<256
    emit('native_pitch_delta',deltas)
    lines.append(f'#define NATIVE_SAMPLE_COUNT {len(samples)}')
    (ROOT/'build/native_data.h').write_text('\n'.join(lines)+'\n')
    manifest={'songs':TRACKS,'patterns_bytes':len(pattern_data),'samples_bytes':len(bank),'instruments':len(instruments),
        'source':'original XM samples and tracker events; generated envelopes use FT2 8.8 interpolation',
        'runtime_status':'four resident arrangements; native_test.py verifies complete-loop runtime behavior'}
    (ROOT/'build/native-data-report.json').write_text(json.dumps(manifest,indent=2)+'\n')

if __name__=='__main__':generate()
