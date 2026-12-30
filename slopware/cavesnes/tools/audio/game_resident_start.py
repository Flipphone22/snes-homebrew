"""SPC entry for a cooperatively uploaded module, preserving live SFX.

Caller contract: stop music, disable timer0/echo writes, upload checked module
data and config without touching pinned FX, then write stream_size=1 before
PLAY. This transform alone does not implement the CPU loader or qualify it.
"""
from game_echo_settling import once
import re

def adapt(source):
    source=once(source,'CMD_PAUSE:\n;********************************************************\n\tcall !Module_Stop\n\tjmp !CommandRet\n',
                '')
    source=re.sub(r'\bCMD_PAUSE\b','CMD_STOP',source)
    # These three entries have only absolute command-table/JMP references.
    # Keep local conditional-branch error stubs at their original locations.
    for name in ['CMD_SSIZE','HarnessBadBurst','HarnessCachedCopy']:
        source=once(source,name+':\n    jmp !GameRejectCommand\n','')
        references=[line for line in source.splitlines()if re.search(r'\b'+name+r'\b',line)]
        assert references and all('.DW ' in line or 'jmp !' in line for line in references),(name,references)
        source=re.sub(r'\b'+name+r'\b','GameRejectCommand',source)
    # Initial marker is exactly1 (packer checked), then0. A is overwritten
    # by the FIR coefficient load before its next use on this path.
    source=once(source,'    mov a, #0\n    mov !GameEchoInitialized, a\n    bra GameEchoMemoryReady\n',
                '    dec !GameEchoInitialized\n    bra GameEchoMemoryReady\n')
    source=once(source,'CMD_PLAY:\n;********************************************************\n\tcall !Module_Stop\n',
                'CMD_PLAY:\n;********************************************************\n    bbs stream_size.0, GameResidentPlay\n\tcall !Module_Stop\nGameResidentPlay:\n')
    source=once(source,'    mov a, stream_size\n    bne _fork_bad_format\n',
                '    cmp stream_size, #2\n    bcs _fork_bad_format\n')
    source=once(source,'\tmov\tmod_position, a\n\tcall !ResetSound\n\tcall !Module_ResetChannels\n',
                '\tmov\tmod_position, a\n    bbs stream_size.0, GameResidentChannels\n\tcall !ResetSound\nGameResidentChannels:\n    lsr stream_size\n    mov stream_initial, sfx_mask\n    mov mod_bpm, #0\n\tcall !Module_ResetChannels\n')
    # A borrowed voice remains dry when the new song's echo is enabled.
    begin=source.index('SetupEcho:\n');end=source.index('GameEchoDelayBegin:\n',begin)
    body=source[begin:end]
    body=once(body,'\tmov\ta, !MODULE+MOD_EON\t;\n\tmov\tSPC_DSPD, a\t\t;\n',
              '\tmov\ta, !MODULE+MOD_EON\t;\n    call !GameSetEcho\n')
    return source[:begin]+body+source[end:]

if __name__=='__main__':
    from pathlib import Path
    import argparse,hashlib,json,re,subprocess
    root=Path(__file__).resolve().parents[2]
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,required=True);args=parser.parse_args()
    out=root/'out/resident-start-driver';out.mkdir(exist_ok=True)
    original=args.source.read_text();source=adapt(original);(out/'spc.asm').write_text(source)
    wla=root.parent/'reference/wla-build/binaries'
    subprocess.run([str(wla/'wla-spc700'),'-o',str(out/'spc.o'),str(out/'spc.asm')],check=True)
    (out/'spc.link').write_text('[objects]\n'+str(out/'spc.o')+'\n')
    subprocess.run([str(wla/'wlalink'),'-b','-S',str(out/'spc.link'),str(out/'spc.bin')],check=True)
    symbols={name:int(at,16)for at,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',(out/'spc.sym').read_text())}
    assert symbols['GameSpcLowEnd']<=0x1e00 and symbols['GameSpcHighEnd']<=0xffde
    report=dict(status='assembled-not-execution-validated',low_end=symbols['GameSpcLowEnd'],high_end=symbols['GameSpcHighEnd'],
        source_sha256=hashlib.sha256(source.encode()).hexdigest(),baseline_source_sha256=hashlib.sha256(original.encode()).hexdigest(),
        scope='Resident start entry only. CPU ownership/transport and playback validation remain required.')
    (out/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
