"""Lossless pitch LUT storage: 16-entry anchors and packed positive deltas."""
import re

def compact(source):
    match=re.search(r'(LUT_FTAB:\n)((?:[ \t]*\.DW[^\n]*\n)+)',source)
    assert match
    values=[int(v,16) for v in re.findall(r'\$([0-9a-fA-F]+)',match[2])]
    assert len(values)==768
    anchors=[];packed=[]
    for base in range(0,768,16):
        anchors.append(values[base]);deltas=[]
        for n in range(1,16):
            delta=values[base+n]-values[base+n-1]-7
            assert 0<=delta<16
            deltas.append(delta)
        deltas.append(0)
        packed += [deltas[i]|deltas[i+1]<<4 for i in range(0,16,2)]
    table='LUT_FTAB:\nHarnessPitchAnchors:\n'
    table += '\n'.join(' .DW '+','.join(map(str,anchors[i:i+12])) for i in range(0,len(anchors),12))+'\n'
    table += 'HarnessPitchDeltas:\n'
    table += '\n'.join(' .DB '+','.join(map(str,packed[i:i+24])) for i in range(0,len(packed),24))+'\n'
    source=source[:match.start()]+table+source[match.end():]
    begin=source.index('\tasl\tm3',source.index('_fork_pitch_miss:\n'))
    end=source.index('\tpush\ta',begin)
    source=source[:begin]+'    call !HarnessPitchTable\n'+source[end:]
    decoder='''HarnessPitchTable:
 mov m6, a
 mov a, m3
 and a, #15
 mov m6+1, a
 mov a, m3
 xcn a
 and a, #15
 mov m3, a
 mov a, m6
 xcn a
 or a, m3
 asl a
 mov y, a
 mov a, !HarnessPitchAnchors+y
 mov m4, a
 mov a, !HarnessPitchAnchors+1+y
 mov m4+1, a
 mov a, y
 asl a
 asl a
 mov m3, a
 mov a, #(HarnessPitchDeltas>>8)
 adc a, #0
 mov m3+1, a
 clrc
 adc m3, #(HarnessPitchDeltas&255)
 adc m3+1, #0
 mov a, m6+1
 beq HarnessPitchDone
 mov y, #0
HarnessPitchPair:
 mov a, [m3]+y
 mov m6, a
 and a, #15
 clrc
 adc a, #7
 clrc
 adc a, m4
 mov m4, a
 adc m4+1, #0
 dec m6+1
 beq HarnessPitchDone
 mov a, m6
 xcn a
 and a, #15
 clrc
 adc a, #7
 clrc
 adc a, m4
 mov m4, a
 adc m4+1, #0
 inc y
 dbnz m6+1, HarnessPitchPair
HarnessPitchDone:
 mov a, m4+1
 ret
'''
    return source,decoder,values
