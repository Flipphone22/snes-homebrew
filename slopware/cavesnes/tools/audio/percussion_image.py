"""Assemble a native melody plus a continuously streamed percussion voice."""
from pathlib import Path
import hashlib,json,re,struct,subprocess
from itfile import ITFile
from gaussian_policy import inspect
ROOT=Path(__file__).resolve().parents[2]
BASE=0x1e00

def prepare(name,apu,directory=None):
    directory=Path(directory) if directory is not None else ROOT/'out/audio-percussion'/name
    encoded=json.loads((directory/'encoded.json').read_text());plan=json.loads((directory/'plan.json').read_text())
    assert encoded['status']=='encoded-not-playback-qualified'
    assert encoded.get('percussion_channels',plan['report']['percussion_channels'])==plan['report']['percussion_channels']
    source=ROOT/'res'/(name+'.it');m=ITFile(directory/'melody.it')
    assert hashlib.sha256(source.read_bytes()).hexdigest()==encoded['source_sha256']
    target=directory/'melody.spc'
    p=subprocess.run([str(ROOT/'tools/smconv-faithful/smconv'),'-V','-o',str(target),str(directory/'melody.it')],capture_output=True,text=True)
    assert p.returncode==0,p.stdout+p.stderr
    gaussian=inspect(p.stdout+p.stderr)
    (directory/'melody-conversion.log').write_text(p.stdout+p.stderr)
    match=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',p.stdout)
    budget=dict(zip(['module','sources','echo','free'],map(int,match.groups())))
    assert budget['echo']==256,'bus echo routing needs an explicit proof'
    image=bytearray(target.read_bytes()[256:65792]);directories=set()
    for i in range(m.sample_count):
        meta=image[BASE+0x1e8+i]+256*image[BASE+0x228+i]
        fields=[meta+4]
        if image[meta+8]<64:fields.append(meta+8)
        fields += [meta+11+j*4 for j in range(image[meta+9]) if image[meta+11+j*4]<64]
        for at in fields:directories.add(image[at]);image[at]+=1
    assert max(directories)<63,'bus reserves source directory zero'
    original=bytes(image[0x200:0x300])
    for index in directories:image[0x204+index*4:0x208+index*4]=original[index*4:index*4+4]
    half=encoded['row_brr_bytes'];begin=BASE+budget['module']+budget['sources']
    ring=[begin+i*half for i in range(8)]
    rows=(directory/'percussion.brr-rows').read_bytes()
    image[begin:begin+half*8]=rows[:half*8]
    struct.pack_into('<HH',image,0x200,ring[0],ring[1])
    image[BASE+0x26c]&=0x7f
    budget['sources']+=half*8;budget['free']-=half*8
    assert budget['free']>=32
    resident_rows=[]
    used=max(i for i,p in enumerate(m.order_list) if p<254)+1
    overlay=BASE+0x20+used+1
    s=apu['symbols']
    code=['.MEMORYMAP',' DEFAULTSLOT 0',' SLOTSIZE $10000',' SLOT 0 $0000','.ENDME',
          '.ROMBANKMAP',' BANKSTOTAL 1',' BANKSIZE $10000',' BANKS 1','.ENDRO',
          '.BANK 0 SLOT 0',f'.ORG ${overlay:04x}','.SECTION "BUS" FORCE',
          ' mov a, !'+str(s['HarnessMusicPhase']),' cmp a, #255',' bne BusVolume']
    for reg,value in [(0x70,127),(0x71,127),(0x72,0),(0x73,16),(0x74,0),(0x75,0)]:
        code += [f' mov $f2, #{reg}',f' mov $f3, #{value}']
    code += [f' mov a, #{ring[1]&255}',' mov !$0202, a',f' mov a, #{ring[1]>>8}',' mov !$0203, a']
    for label,value in [('HarnessMusicPhase',0),('HarnessStreamGeneration',0)]:
        code += [f' mov a, #{value}',f' mov !{s[label]}, a']
    code += [' mov $f2, #$4c',' mov $f3, #$80',' mov y, #64',
             'BusKonLatch:',' dbnz y, BusKonLatch',' mov a, #128',f' mov !{s["HarnessStreamMask"]}, a',
             f' inc !{s["HarnessMusicTrigger"]}',f' call !{s["HarnessMusicPublish"]}','BusVolume:',
             ' mov $f2, #$77',f' mov a, {s["module_vol"]}',' lsr a',' mov $f3, a',' ret','.ENDS']
    assembly=directory/'bus.asm';assembly.write_text('\n'.join(code)+'\n')
    wla=ROOT.parent/'reference/wla-build/binaries'
    subprocess.run([str(wla/'wla-spc700'),'-o',str(directory/'bus.o'),str(assembly)],check=True)
    (directory/'bus.link').write_text('[objects]\n'+str(directory/'bus.o')+'\n')
    subprocess.run([str(wla/'wlalink'),'-b',str(directory/'bus.link'),str(directory/'bus.bin')],check=True)
    blob=(directory/'bus.bin').read_bytes()
    assert overlay+len(blob)<=BASE+0xe8,'bus overlay overlaps pattern pointers'
    image[overlay:overlay+len(blob)]=blob
    at=s['HarnessBusEntry'];image[at:at+3]=bytes([0x5f,overlay&255,overlay>>8])
    bursts=2 if half//9>255 else 1
    blocks=half//9//bursts;assert blocks*bursts*9==half and 0<blocks<256
    report=dict(mode=128,ring=ring,half_bytes=half,burst_blocks=blocks,bursts=bursts,melody_gaussian=gaussian,
                chunk_count=len(encoded['sequence']),loop_chunk=encoded['loop_chunk'],
                offsets=encoded['sequence'],pool_file=str(directory/'percussion-pool.bin'),
                label='MusicBus_'+name,rom_base=0,overlay_address=overlay,overlay_bytes=len(blob),
                resident_rows=resident_rows,spc_bytes=budget,source_sha256=encoded['source_sha256'])
    (directory/'image.json').write_text(json.dumps(report,indent=2)+'\n')
    orders=m.order_list+[255]*(200-len(m.order_list));next_orders=[0]*200
    for a,b in zip(plan['first_pass'],plan['first_pass'][1:]+[plan['first_pass'][plan['report']['loop_start_row']]]):
        if a['order']!=b['order']:next_orders[a['order']]=b['order']
    playback=dict(slots=[],capacity=0,orders=orders,next_orders=next_orders,page_sizes=[],tick_hz=m.initial_tempo/2.5)
    (directory/'loop-config.json').write_text(json.dumps(playback,indent=2)+'\n')
    return image,report

if __name__=='__main__':
    apu=json.loads((ROOT/'out/audio-harness/apu.json').read_text())
    for name in ['Toroko','White','LabyrinthFight']:prepare(name,apu)
