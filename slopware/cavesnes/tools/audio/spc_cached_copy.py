"""Unrolled, tick-serviced SPC RAM copy for preloaded music rows."""
def assembly():
    lines=['HarnessCachedCopy:',' mov a, !HarnessCopyBlocks',' or a, !HarnessCopyBlocks+1',
           ' bne HarnessCopyValid',' or STATUS, #$10',' jmp !CommandRet','HarnessCopyValid:',
           ' mov a, !HarnessCopyBlocks',' mov stream_volL, a',
           ' mov a, !HarnessCopyBlocks+1',' mov stream_volR, a',
           ' mov a, SPC_PORT2',' mov y, SPC_PORT3']
    for i in range(9):
        lines += [f' mov !HarnessCopyRead{i}+1, a',f' mov !HarnessCopyRead{i}+2, y']
        if i!=8:lines += [' inc a',f' bne HarnessCopySource{i}',' inc y',f'HarnessCopySource{i}:']
    lines += [' mov a, xfer_address',' mov y, xfer_address+1']
    for i in range(9):
        lines += [f' mov !HarnessCopyWrite{i}+1, a',f' mov !HarnessCopyWrite{i}+2, y']
        if i!=8:lines += [' inc a',f' bne HarnessCopyDest{i}',' inc y',f'HarnessCopyDest{i}:']
    lines += [' mov y, #0',' mov m2, #8','HarnessCopyBlock:']
    for i in range(9):lines += [f'HarnessCopyRead{i}:',' mov a, !$8000+y',f'HarnessCopyWrite{i}:',' mov !$9000+y, a']
    lines += [' mov a, y',' clrc',' adc a, #9',' mov y, a',' bcc HarnessCopyNoWrap',' inc xfer_address+1']
    for i in range(9):lines += [f' inc !HarnessCopyRead{i}+2',f' inc !HarnessCopyWrite{i}+2']
    lines += ['HarnessCopyNoWrap:',' dbnz m2, HarnessCopyKeepGoing',
              ' call !HarnessTransferMusic',' call !SFX_Update',' mov m2, #8',
              'HarnessCopyKeepGoing:',' decw stream_volL',' beq HarnessCopyDone',' jmp !HarnessCopyBlock',
              'HarnessCopyDone:',' mov m0, y',' clrc',' adc xfer_address, m0',' adc xfer_address+1, #0',' jmp !CommandRet',
              'HarnessCopyBlocks:',' .DW 0']
    return '\n'.join(lines)+'\n'
