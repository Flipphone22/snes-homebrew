from pathlib import Path
import argparse,os,re,struct,subprocess
ROOT=Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--sdk',type=Path,required=True);a=ap.parse_args();out=ROOT/'build'
    cc=a.sdk/'bin'/('mos-sim-spc700-clang.bat' if os.name=='nt' else 'mos-sim-spc700-clang')
    subprocess.run([str(x) for x in [cc,'-Os','-o','build/audio.spc','src/spc.c','platform/spc-start.s','-T','platform/spc-link.ld','-Wl,-Map,build/audio.map']],cwd=ROOT,check=True)
    raw=(out/'audio.spc').read_bytes();assert len(raw)==65920
    match=re.search(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+__payload_end', (out/'audio.map').read_text(),re.M);assert match
    end=int(match[1],16);entry=struct.unpack_from('<H',raw,0x25)[0];ram=raw[256:65792]
    payload=ram[0x20:0xf0]+ram[0x200:end];assert len(payload)<32768
    (out/'audio.bin').write_bytes(payload)
    (out/'audio.h').write_text(f'#define SPC_ENTRY {entry}u\n#define SPC_SIZE {end-512}u\n')
    (out/'audio.s').write_text('.section .audio,"a",@progbits\n.incbin "build/audio.bin"\n')
if __name__=='__main__':main()
