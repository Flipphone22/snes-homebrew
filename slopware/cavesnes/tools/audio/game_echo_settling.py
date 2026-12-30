"""Let the game SPC service SFX while its echo delay line settles."""

def once(source,old,new):
    assert source.count(old)==1,('echo adaptation anchor',old)
    return source.replace(old,new,1)

def adapt(source):
    # Countdown0 is idle/cancelled,1 is due, and2+ is still settling.
    # Timer2 target0 advances once per4096 SPC cycles (128 DSP samples).
    # One extra tick covers the unknown divider phase at scheduling time.
    begin=source.index('\tmov\ta, y\t',source.index('SetupEcho:\n'))
    end=source.index('UpdateEchoVolume:\n',begin)
    source=source[:begin]+'''GameEchoDelayBegin:
    mov a, y
    and a, #15
    asl a
    asl a
    inc a
    inc a
    cmp a, !GameEchoCountdown
    bcs GameEchoSchedule
    mov a, !GameEchoCountdown
GameEchoSchedule:
    mov !GameEchoCountdown, a
    mov a, #1
    mov !GameEchoPlayRequested, a
    mov a, SPC_COUNTER2
    ret

'''+source[end:]
    # Volume commands are accepted during settling; keep EVOL muted until
    # the delay line is safe, even though main/SFX volume may change now.
    source=once(source,'UpdateEchoVolume:\n','''UpdateEchoVolume:
    mov a, !GameEchoCountdown
    bne GameEchoVolumeDone
''')
    end=source.index('Module_ResetChannels:\n')
    at=source.rfind('\tret',0,end)
    source=source[:at]+'GameEchoVolumeDone:\n'+source[at:]
    begin=source.index('Module_Start:\n');end=source.index('Module_Resume:\n',begin)
    body=source[begin:end]
    body=once(body,'\tmov\tmod_active, #1','\tmov\tmod_active, #0')
    body=body[:body.index('\t; start timer')]+'    ret\n\n'
    source=source[:begin]+body+source[end:]
    # Poll only in the main loop, where tracker scratch/registers are dead.
    # GameClockPreserved also calls GameTickFX with live tracker scratch.
    source=once(source,'main_loop:\n','''    mov a, STATUS
    and a, #$10
    bne main_loop
    mov SPC_PORT0, #$C7 ; boot-ready; playing remains STATUS_P
main_loop:
    call !GamePollEcho
''')
    source=once(source,'\tmov\tSPC_PORT1, #0','\tmov\tSPC_PORT0, #0\n\tmov\tSPC_PORT1, #0')
    # Stop cancels playback, not the hardware safety deadline. Repeated
    # starts also retain any longer outstanding settling interval.
    source=once(source,'ResetSound:\n    mov a, #0\n','ResetSound:\n    mov a, #0\n    mov !GameEchoPlayRequested, a\n')
    source=once(source,'GameStopMusic:\n','GameStopMusic:\n    mov a, #0\n    mov !GameEchoPlayRequested, a\n')
    # A new image must not erase an outstanding echo deadline. A reset has
    # no ordinary command ACK: the CPU keeps waiting for the IPL AA/BB pair.
    source=once(source,'CMD_RES:\n','''CMD_RES:
    mov a, !GameEchoCountdown
    beq GameRebootNow
    call !Module_Stop
    mov a, #2
    mov !GameEchoPlayRequested, a
    ret
GameRebootNow:
''')
    source=once(source,'''HarnessReset:
    call !Module_Stop
    mov SPC_PORT2, #0
    mov SPC_CONTROL, #$80
    jmp !$FFC0
''','''HarnessReset:
    call !Module_Stop
    mov SPC_PORT2, #0
    jmp !CMD_RES
''')
    source=once(source,'GameTickFX:\n    mov a, SPC_COUNTER2\n    mov !GameFXElapsed, a\n','''GameTickFX:
    mov a, SPC_COUNTER2
    mov !GameFXElapsed, a
    mov a, !GameEchoCountdown
    cmp a, #2
    bcc GameEchoClockDone
    setc
    sbc a, !GameFXElapsed
    bcc GameEchoClockDue
    bne GameEchoClockStore
GameEchoClockDue:
    mov a, #1
GameEchoClockStore:
    mov !GameEchoCountdown, a
GameEchoClockDone:
''')
    source=once(source,'GameEchoInitialized:\n','''GamePollEcho:
    mov a, !GameEchoCountdown
    cmp a, #1
    bne GameEchoPollDone
    dec a
    mov !GameEchoCountdown, a
    mov a, !GameEchoPlayRequested
    beq GameEchoPollDone
    cmp a, #2
    bne GameEchoStartRequested
    jmp !GameRebootNow
GameEchoStartRequested:
    dec a
    mov !GameEchoPlayRequested, a
    mov a, !MODULE+MOD_EDL
    beq GameEchoStayDisabled
    call !UpdateEchoVolume
GameEchoEnable:
    SETDSP( DSP_FLG, 0 );
    bra GameEchoBeginMusic
GameEchoStayDisabled:
    mov evol_l, #0
    mov evol_r, #0
GameEchoBeginMusic:
    or STATUS, #STATUS_P
    jmp !Module_Resume
GameEchoPollDone:
    ret
GameEchoCountdown:
    .DB 0
GameEchoPlayRequested:
    .DB 0
GameEchoInitialized:
''')
    # Share only byte-identical unsupported-command responses. Keep RET
    # stubs separate: their caller/stack contract differs from CommandRet.
    import re
    pattern=r'(?m)^[ \t]*or[ \t]+STATUS,[ \t]*#\$10[^\n]*\n[ \t]*jmp[ \t]+!CommandRet[^\n]*\n'
    count=0
    def reject(match):
        nonlocal count
        count+=1
        return 'GameRejectCommand:\n'+match[0] if count==1 else '    jmp !GameRejectCommand\n'
    source=re.sub(pattern,reject,source)
    assert count==5,('unsupported-command response layout changed',count)
    return source

if __name__=='__main__':
    from pathlib import Path
    import argparse,hashlib,json,re,subprocess
    root=Path(__file__).resolve().parents[2]
    out=root/'out/async-echo-driver';out.mkdir(exist_ok=True)
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,default=root/'out/audio-game/spc.asm');args=parser.parse_args()
    original=args.source.read_text()
    assert 'GameEchoCountdown:' not in original,'provide the generated source before echo adaptation'
    source=adapt(original);(out/'spc.asm').write_text(source)
    wla=root.parent/'reference/wla-build/binaries'
    subprocess.run([str(wla/'wla-spc700'),'-o',str(out/'spc.o'),str(out/'spc.asm')],check=True)
    (out/'spc.link').write_text('[objects]\n'+str(out/'spc.o')+'\n')
    subprocess.run([str(wla/'wlalink'),'-b','-S',str(out/'spc.link'),str(out/'spc.bin')],check=True)
    symbols={name:int(at,16)for at,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',(out/'spc.sym').read_text())}
    assert symbols['GameSpcLowEnd']<=0x1e00 and symbols['GameSpcHighEnd']<=0xffde
    report=dict(status='assembled-not-execution-validated',low_end=symbols['GameSpcLowEnd'],
        high_end=symbols['GameSpcHighEnd'],source_sha256=hashlib.sha256(source.encode()).hexdigest(),
        baseline_source_sha256=hashlib.sha256(original.encode()).hexdigest(),
        note='SPC layout only; CPU readiness protocol and actual-game timing validation still required.')
    (out/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report)
