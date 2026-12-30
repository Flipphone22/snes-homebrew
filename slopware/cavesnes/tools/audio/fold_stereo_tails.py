"""Prove an unheard stereo tail can be trimmed, retaining exact audible planes."""
from pathlib import Path
import hashlib,json,re,struct,subprocess
from itfile import ITFile
from bound_sample_lifetime import bound
ROOT=Path(__file__).resolve().parents[2]
def prepare(out):
    out.mkdir(parents=True,exist_ok=True)
    original=ROOT/'res/LivingWaterway.it';module=ITFile(original)
    cap,proof=bound(module,9)
    data=bytearray(module.data);sample=module.samples[8]
    header=struct.unpack_from('<I',data,192+module.orders+module.instrument_count*4+8*4)[0]
    address=struct.unpack_from('<I',data,header+72)[0];n=sample['length']
    assert sample['flags']==7 and sample['convert']==1 and cap<n
    left=bytes(data[address:address+2*n]);right=bytes(data[address+2*n:address+4*n])
    assert left[:cap*2]==right[:cap*2]
    differences=[i for i in range(n) if left[2*i:2*i+2]!=right[2*i:2*i+2]]
    assert differences and cap<min(differences)
    struct.pack_into('<I',data,header+48,cap)
    # Retain extension-chunk positions. Appending sample data after MPTX/MPTS
    # metadata can make other IT readers miss those playback settings.
    data[address:address+4*cap]=left[:2*cap]+right[:2*cap]
    source=out/'LivingWaterway.it';source.write_bytes(data)
    spc=out/'LivingWaterway.spc'
    p=subprocess.run([str(ROOT/'tools/smconv-faithful/smconv'),'-V','-o',str(spc),str(source)],capture_output=True,text=True)
    (out/'conversion.log').write_text(p.stdout+p.stderr);assert p.returncode==0,p.stdout+p.stderr
    budget=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',p.stdout)
    assert budget
    report=dict(name='LivingWaterway',status='prepared-not-executed',source_sha256=hashlib.sha256(original.read_bytes()).hexdigest(),
                retained_ride_frames=cap,original_ride_frames=n,first_stereo_difference_frame=min(differences),
                lifetime_proof=proof,audible_planes_identical_before_brr=True,
                spc_bytes=dict(zip(['module','sources','echo','free'],map(int,budget.groups()))),
                format='C4 folded-identical-stereo; older C3-only drivers must reject it')
    (out/'LivingWaterway.json').write_text(json.dumps(report,indent=2)+'\n')
    orders=module.order_list+[255]*(200-module.orders)
    successors=[]
    for i,p in enumerate(orders):
        following=i+1 if i+1<module.orders and orders[i+1]<254 else 0
        if p<254:
            jumps=[e['effect'][1] for r in module.patterns[p] for e in r if e.get('effect',(0,0))[0]==2]
            assert len(jumps)<=1
            if jumps:following=jumps[0]
        successors.append(following)
    (out/'loop-config.json').write_text(json.dumps(dict(slots=[],capacity=0,orders=orders,next_orders=successors,page_sizes=[],tick_hz=module.initial_tempo/2.5)))
    (out/'empty.pages').write_bytes(b'')
    return bytearray(spc.read_bytes()[256:65792]),report
if __name__=='__main__':print(json.dumps(prepare(ROOT/'out/audio-folded')[1],indent=2))
