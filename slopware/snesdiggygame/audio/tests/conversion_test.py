"""Preservation checks against independently retained source audit and PCM WAVs."""
import array, copy, json, math, struct, sys, unittest, wave
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from xm import read_xm
from brr import prepare, encode, decode, encode_filter_zero
from convert import convert, encode_sequence, RESEARCH
from samples import resample,pre_emphasize,prepare_sample,sample_settings
from events import encode_rows, decode_rows
from arrange import apply_arrangement

class ConversionTests(unittest.TestCase):
    def test_shared_preamp_preserves_instrument_balance(self):
        a=dict(pcm=[12000,-18000,8000,6000]*8,length=32,bits=16,loop_start=0,loop_length=32,loop_type=1,relative_note=0,finetune=0)
        b={**a,'pcm':[x//3 for x in a['pcm']]}
        loud,lr=pre_emphasize(a,1,.4);quiet,qr=pre_emphasize(b,1,.4)
        self.assertEqual(lr['gain'],qr['gain'])
        self.assertLessEqual(max(abs(x-3*y) for x,y in zip(loud['pcm'],quiet['pcm'])),2)
        self.assertEqual(pre_emphasize(a,0,.4)[0]['pcm'],[round(x*.4) for x in a['pcm']])
        with self.assertRaisesRegex(ValueError,'headroom'):pre_emphasize(a,1,1)
        for bad in (0,-1,2,True,float('nan')):
            with self.assertRaises(ValueError):pre_emphasize(a,1,bad)

    def test_predictive_brr_quality_and_history_independent_loops(self):
        pcm=[round(15000*math.sin(2*math.pi*i/64)) for i in range(256)]
        old,_=encode_filter_zero(pcm,64);new,loop=encode(pcm,64)
        self.assertEqual(len(old),len(new))
        decoded=decode(new)
        error=lambda data:sum((a-b)**2 for a,b in zip(pcm,decode(data)))
        self.assertLess(error(new),error(old)/4)
        self.assertEqual(decode(new[loop:],(decoded[-1],decoded[-2])),decoded[64:])
        self.assertEqual(decode(new[loop:],(28000,-28000)),decoded[64:])
        self.assertTrue(any(new[i]&12 for i in range(0,len(new),9)))

    def test_pre_emphasis_frequency_response_bypass_and_headroom(self):
        def sample(pcm):
            return dict(pcm=pcm,length=len(pcm),bits=16,loop_start=0,loop_length=len(pcm),loop_type=1,relative_note=-12,finetune=32)
        dc=sample([4000]*32);self.assertEqual(pre_emphasize(dc,1)[0],dc)
        tone=sample([0,4000,0,-4000]*32);original=copy.deepcopy(tone)
        self.assertEqual(pre_emphasize(tone,0)[0],tone)
        boosted,report=pre_emphasize(tone,1)
        self.assertEqual(tone,original)
        self.assertEqual(boosted['relative_note'],tone['relative_note'])
        self.assertEqual(boosted['finetune'],tone['finetune'])
        self.assertGreater(max(boosted['pcm']),1.4*4000)
        # Independent nominal Gaussian low-pass model at quarter sample rate:
        # compensation must reduce its attenuation, without changing phase.
        def gaussian(p):return [(.19*p[(i-1)%len(p)]+.62*x+.19*p[(i+1)%len(p)]) for i,x in enumerate(p)]
        mse=lambda values:sum((x-y)**2 for x,y in zip(values,tone['pcm']))
        self.assertLess(mse(gaussian(boosted['pcm'])),mse(gaussian(tone['pcm']))/4)
        loud=sample([32767,-32768]*16);limited,r=pre_emphasize(loud,1)
        self.assertLess(r['gain'],1);self.assertLessEqual(max(map(abs,limited['pcm'])),28672)
        self.assertAlmostEqual(limited['pcm'][0]/r['gain'],-limited['pcm'][1]/r['gain'],delta=4)
        for bad in (-.1,1.1,float('nan'),True,'yes'):
            with self.assertRaises(ValueError):pre_emphasize(tone,bad)

    def test_pre_emphasis_periodic_loop_and_inherited_policy(self):
        cycle=[1200,-3000,900,4000,-1700,2200,0]
        sample=dict(pcm=[123,-321,100]+cycle,length=10,bits=16,loop_start=3,loop_length=7,loop_type=1,relative_note=0,finetune=0)
        result,_=pre_emphasize(sample,1)
        tiled={**sample,'pcm':cycle*5,'length':35,'loop_start':0,'loop_length':35}
        periodic,_=pre_emphasize(tiled,1)
        self.assertEqual(result['pcm'][3:],periodic['pcm'][14:21])
        self.assertEqual((len(result['pcm']),result['loop_start'],result['loop_length']),(10,3,7))
        policy=json.loads((ROOT/'sample-policy.json').read_text())
        settings=sample_settings(policy,'ognomo-7basement','5:0')
        self.assertEqual(settings['downsample'],4);self.assertEqual(settings['pre_emphasis'],1)
        policy['tracks']['ognomo-7basement']['5:0']['pre_emphasis']=0
        self.assertEqual(sample_settings(policy,'ognomo-7basement','5:0')['pre_emphasis'],0)

    def test_my_street_arpeggio_retains_all_source_events_and_globals(self):
        m=read_xm(RESEARCH/'sources/my-street/extracted/my street.xm')
        config=json.loads((ROOT/'arrangements/my-street.json').read_text())
        arranged,audit=apply_arrangement(m,config)
        self.assertEqual(arranged['patterns'],m['patterns'])
        self.assertEqual(arranged['orders'],m['orders'])
        self.assertEqual(len(config['slots']),6)
        self.assertEqual(arranged['channels'],8)
        self.assertEqual(audit['discarded_tail_events'],[])
        self.assertEqual(sorted(map(int,audit['note_triggers_by_source'])),list(range(1,9)))
        self.assertEqual(config['restart_global_volume'],64)
        self.assertEqual(arranged['patterns'][37][36][6][3:],[14,0x60])
        self.assertEqual(arranged['patterns'][37][46][6][3:],[14,0x63])
        self.assertEqual(arranged['patterns'][37][46][7][3:],[17,0])

    def test_all_selected_source_pcm_and_note_audits(self):
        audit={r['sha256']:r for r in json.loads((RESEARCH/'module-audit.json').read_text())}
        for selected in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
            m=read_xm(RESEARCH/selected['source']);reference=audit[selected['sha256']]
            self.assertEqual(m['sha256'],selected['sha256'])
            self.assertEqual(m['orders'],reference['orders'])
            counts={}
            for p in set(m['orders']):
                for row in m['patterns'][p]:
                    for ch,event in enumerate(row,1):
                        if 1<=event[0]<=96:counts[str(ch)]=counts.get(str(ch),0)+1
            self.assertEqual(counts,reference['notes_per_channel'])
            for sample in reference['samples']:
                actual=m['instruments'][sample['instrument']-1]['samples'][sample['index']-1]
                if sample['frames']:
                    with wave.open(str(RESEARCH/sample['wav']),'rb') as f:
                        pcm=array.array('h',f.readframes(f.getnframes()))
                    self.assertEqual(actual['pcm'],list(pcm))

    def test_complete_native_pattern_roundtrip(self):
        for selected in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
            track=selected['id'];m=read_xm(RESEARCH/selected['source'])
            b=encode_sequence(m)
            if track in ('devhell2','devhell1'):
                report=convert(track)
                self.assertEqual(b,(ROOT/'build/converted'/track/'sequence.dcn').read_bytes())
                self.assertGreater(report['brr_bytes'],0)
            channels,speed,bpm,restart,orders,patterns=struct.unpack_from('<6H',b,4)
            self.assertEqual((channels,speed,bpm,restart),(m['channels'],m['speed'],m['bpm'],m['restart']))
            self.assertEqual(list(b[16:16+orders]),m['orders'])
            for p in range(patterns):
                pos=struct.unpack_from('<I',b,16+orders+4*p)[0]
                rows=struct.unpack_from('<H',b,pos)[0];pos+=2;decoded=[]
                for _ in range(rows):
                    count=b[pos];pos+=1;row=[[0]*5 for _ in range(channels)]
                    for _ in range(count):
                        row[b[pos]]=list(b[pos+1:pos+6]);pos+=6
                    decoded.append(row)
                self.assertEqual(decoded,m['patterns'][p])

    def test_downsampling_antialias_and_pitch(self):
        for factor in (2,4,8):
            def source(frequency):
                pcm=[round(10000*math.sin(2*math.pi*frequency*i)) for i in range(1024)]
                return dict(pcm=pcm,length=len(pcm),bits=16,loop_start=0,loop_length=len(pcm),
                    loop_type=1,relative_note=12,finetune=-16)
            original=source(1/128);preserved=copy.deepcopy(original)
            low,report=resample(original,factor)
            self.assertEqual(original,preserved)
            expected=[round(10000*math.sin(2*math.pi*i*factor/128)) for i in range(1024//factor)]
            self.assertLess(max(abs(a-b) for a,b in zip(low['pcm'],expected)),4)
            high,_=resample(source(0.375),factor)
            self.assertLess(max(abs(x) for x in high['pcm']),4)
            rate_ratio=2**((low['relative_note']-original['relative_note'])/12)
            self.assertAlmostEqual(rate_ratio,1/factor)
            self.assertEqual(low['finetune'],original['finetune'])
            self.assertAlmostEqual(low['loop_length']/rate_ratio,original['loop_length'])

    def test_compact_events_preserve_every_source_field(self):
        for selected in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
            module=read_xm(RESEARCH/selected['source'])
            for rows in module['patterns']:
                packed=encode_rows(rows)
                self.assertEqual(decode_rows(packed,len(rows),module['channels']),rows)
                with self.assertRaises(ValueError):decode_rows(packed[:-1],len(rows),module['channels'])
        # Every possible field mask and channel index, including effect-only globals.
        rows=[]
        for mask in range(1,32):
            rows.append([[i+1 if mask&(1<<i) else 0 for i in range(5)] for _ in range(8)])
        self.assertEqual(decode_rows(encode_rows(rows),31,8),rows)

    def test_seven_basement_arrangement_preserves_all_triggers(self):
        original=read_xm(RESEARCH/'sources/magic-box/ognomo_-_7basement.xm')
        config=json.loads((ROOT/'arrangements/ognomo-7basement.json').read_text())
        adapted,audit=apply_arrangement(original,config)
        # Independent event census including original row, pitch, instrument,
        # volume and effect. The only musical change permitted here is tail length.
        source=[];actual=[]
        for order,p in enumerate(original['orders']):
            for r,row in enumerate(original['patterns'][p]):
                source.extend((order,r,tuple(e)) for e in row if 1<=e[0]<=96)
        for order,p in enumerate(adapted['orders']):
            for r,row in enumerate(adapted['patterns'][p]):
                self.assertEqual(len(row),6)
                actual.extend((order,r,tuple(e)) for e in row if 1<=e[0]<=96)
        self.assertEqual(sorted(source),sorted(actual))
        self.assertEqual(audit['source_note_triggers'],len(source))
        self.assertEqual(adapted['speed'],original['speed']);self.assertEqual(adapted['bpm'],original['bpm'])
        self.assertGreater(len(audit['handoffs']),100)
        self.assertEqual(len(audit['discarded_tail_events']),4)
        # Shared source channels 2/3 deliberately alternate; a collision must fail.
        bad=copy.deepcopy(original);bad['patterns'][0][32][2]=[37,3,0,0,0]
        with self.assertRaisesRegex(ValueError,'simultaneous'):apply_arrangement(bad,config)
        # A global command on a replaced tail must never disappear in a merge.
        bad=copy.deepcopy(original);bad['patterns'][1][33][4]=[0,0,0,0x10,64]
        with self.assertRaisesRegex(ValueError,'global command must be retained'):apply_arrangement(bad,config)
        bad=copy.deepcopy(original);bad['patterns'][1][34][5]=[0,0,0,1,0]
        with self.assertRaisesRegex(ValueError,'effect memory'):apply_arrangement(bad,config)

    def test_sitar_policy_preserves_attack_and_loop_duration(self):
        m=read_xm(RESEARCH/'sources/magic-box/ognomo_-_7basement.xm')
        source=m['instruments'][4]['samples'][0]
        sample,report=resample(source,4)
        self.assertEqual((len(sample['pcm']),sample['loop_start'],sample['loop_length']),(15680,11680,4000))
        self.assertEqual(sample['relative_note'],source['relative_note']-24)
        prepared,loop,_=prepare(sample);brr,loop_byte=encode(prepared,loop)
        self.assertEqual((len(brr),loop_byte),(8820,6570))
        self.assertEqual(brr[-9]&3,3)
        bad=copy.deepcopy(source);bad['loop_start']+=1
        with self.assertRaisesRegex(ValueError,'no silent rounding'):resample(bad,4)

    def test_loop_alignment_preserves_exact_infinite_pcm_stream(self):
        for prefix in (0,1,15,17):
            for length in (1,7,16,100,200):
                original=list(range(prefix))+[100+i for i in range(length)]
                sample={'pcm':original,'loop_type':1,'loop_start':prefix,'loop_length':length}
                pcm,loop,_=prepare(sample)
                self.assertEqual(loop%16,0);self.assertEqual(len(pcm)%16,0)
                def at(data,start,i):return data[i] if i<len(data) else data[start+(i-start)%(len(data)-start)]
                for i in range(1500):self.assertEqual(at(original,prefix,i),at(pcm,loop,i))
                encoded,offset=encode(pcm,loop)
                self.assertEqual(offset,loop//16*9)
                self.assertEqual(encoded[-9]&3,3)

    def test_known_brr_filter_zero_vector(self):
        pcm=[x*4096 for x in range(-8,8)]
        encoded,_=encode_filter_zero(pcm,None)
        self.assertEqual(encoded,bytes([0xc1,0x89,0xab,0xcd,0xef,0x01,0x23,0x45,0x67]))
        self.assertEqual(decode(encoded),pcm)

if __name__=='__main__':unittest.main()
