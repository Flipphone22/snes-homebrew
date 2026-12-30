"""Skip only provably unchanged held-note DSP calculations."""
def assembly():
    code='''HarnessTryHeld:
 mov a, !HarnessHoldEnabled
 beq HarnessHoldNo
 mov a, mod_tick
 beq HarnessHoldNo
 mov a, t_flags
 bne HarnessHoldNo
 mov a, !BITS+x
 and a, sfx_mask
 bne HarnessHoldNo
 mov a, !HarnessHoldValid+x
 beq HarnessHoldNo
 mov a, mod_gvol
 cmp a, !HarnessHoldGlobal+x
 bne HarnessHoldNo
 mov a, module_vol
 cmp a, !HarnessHoldModule+x
 bne HarnessHoldNo
 mov a, ch_flags+x
 and a, #CF_VCMD
 beq HarnessHoldCommand
 mov a, ch_vcmd+x
 cmp a, #65
 bcs HarnessHoldNo
HarnessHoldCommand:
 mov a, ch_flags+x
 and a, #CF_CMD
 beq HarnessHoldEnvelope
 mov a, ch_command+x
 beq HarnessHoldEnvelope
 cmp a, #24
 bne HarnessHoldNo
 bra HarnessHoldEnvelope
HarnessHoldEarlyNo:
 clrc
 ret
HarnessHoldEnvelope:
 mov a, ch_flags+x
 and a, #CF_KEYON|CF_FADE
 cmp a, #CF_KEYON
 beq HarnessHoldSustain
 and a, #CF_FADE
 beq HarnessHoldNo
 ; A terminal envelope and zero instrument fadeout are also constant,
 ; including released notes. Preserve all nonterminal fade/envelope work.
 mov y, #INS_FADEOUT
 mov a, [p_instr]+y
 inc y
 or a, [p_instr]+y
 bne HarnessHoldNo
 mov y, #INS_ENVLEN
 mov a, [p_instr]+y
 beq HarnessHoldNo
 setc
 sbc a, #8
 cmp a, ch_env_node+x
 bne HarnessHoldNo
 mov y, #INS_ENVLOOPEND
 mov a, [p_instr]+y
 cmp a, ch_env_node+x
 beq HarnessHoldNo
 mov a, ch_env_tick+x
 or a, !ForkEnvTickHigh+x
 bne HarnessHoldNo
 bra HarnessHoldNode
HarnessHoldSustain:
 mov y, #INS_ENVLEN
 mov a, [p_instr]+y
 beq HarnessHoldYes
 mov y, #INS_ENVSUS
 mov a, [p_instr]+y
 cmp a, ch_env_node+x
 bne HarnessHoldNo
HarnessHoldNode:
 mov a, ch_env_node+x
 clrc
 adc a, #INS_ENVDATA
 mov y, a
 mov a, [p_instr]+y
 cmp a, ch_env_y_h+x
 bne HarnessHoldNo
 mov a, ch_env_y_l+x
 bne HarnessHoldNo
HarnessHoldYes:
 setc
 ret
HarnessHoldNo:
 clrc
 ret
HarnessHoldEnabled:
 .DB 1
HarnessHoldValid:
 .DSB 8,0
HarnessHoldGlobal:
 .DSB 8,0
HarnessHoldModule:
 .DSB 8,0
'''
    first,rest=code.split('HarnessHoldEnvelope:\n',1)
    return first.replace('HarnessHoldNo','HarnessHoldEarlyNo')+'HarnessHoldEnvelope:\n'+rest
