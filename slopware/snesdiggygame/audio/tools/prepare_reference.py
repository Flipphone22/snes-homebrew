"""Reproduce the test-only FT2 automation reference from pinned BSD source."""
import hashlib, json, re, urllib.request
from pathlib import Path
REV='aeb2fd89187735df45fc12a0ae339acd344b883e'
OUT=Path(__file__).resolve().parents[1]/'tests/reference'

def main():
    OUT.mkdir(exist_ok=True)
    files={}
    for name in ('src/ft2_replayer.c','src/ft2_replayer.h','src/ft2_tables.c','LICENSE'):
        files[name]=urllib.request.urlopen(f'https://raw.githubusercontent.com/8bitbubsy/ft2-clone/{REV}/{name}',timeout=30).read()
    source=files['src/ft2_replayer.c'].decode();header=files['src/ft2_replayer.h'].decode();tables=files['src/ft2_tables.c'].decode()
    code=['/* Test reference extracted unmodified from ft2-clone '+REV+'.',
          ' * Copyright (c) 2016-2026 Olav Sorensen. BSD-3-Clause: see LICENSE.ft2. */',
          '#include <stdint.h>\n#include <stdbool.h>\n#include <assert.h>\n#include <stddef.h>',
          '#define ASSERT assert\n#define MAX_TAPS 8\n#define ENV_ENABLED 1\n#define ENV_SUSTAIN 2\n#define ENV_LOOP 4',
          'enum {CS_UPDATE_VOL=1,CF_UPDATE_PERIOD=2,CS_UPDATE_PAN=8,CS_USE_QUICK_VOLRAMP=16};',
          'static struct {int globalVolume,row,pBreakPos,numChannels;bool pBreakFlag;} song={64,0,0,8,false};']
    for typ in ('sample_t','instr_t','channel_t'):
        code.append(re.search(r'typedef struct '+typ+r'\n\{.*?^\} '+typ+r';',header,re.S|re.M)[0])
    code.append(re.search(r'const int8_t autoVibSineTab\[256\].*?^\};',tables,re.S|re.M)[0])
    code.append(re.search(r'const uint8_t vibratoTab\[32\].*?^\};',tables,re.S|re.M)[0])
    code.append('static channel_t channel[8];')
    code.append('static uint16_t period2NotePeriod(uint16_t p, int8_t n, channel_t *c) { assert(!"semitone portamento is outside this reference scope"); return p; }')
    for name in ('triggerInstrument','keyOff','updateVolPanAutoVib','pitchSlideUp','pitchSlideDown','portamento','doVibrato','vibrato','patternLoop','setGlobalVolume','globalVolSlide'):
        code.append(re.search(r'^(?:static )?void '+name+r'\([^\n]*\)\n\{.*?^\}',source,re.S|re.M)[0])
    (OUT/'ft2_automation.c').write_text('\n\n'.join(code)+'\n')
    (OUT/'LICENSE.ft2').write_bytes(files['LICENSE'])
    (OUT/'provenance.json').write_text(json.dumps({'repository':'https://github.com/8bitbubsy/ft2-clone',
        'revision':REV,'upstream_sha256':{k:hashlib.sha256(v).hexdigest() for k,v in files.items()},
        'extracted_sha256':hashlib.sha256((OUT/'ft2_automation.c').read_bytes()).hexdigest(),
        'scope':'Unmodified envelope, auto-vibrato, key-off, trigger, pitch-slide, linear-portamento, manual vibrato, global volume and pattern-loop functions; test-only bridge drives source XM events. Semitone portamento is outside scope and aborts if reached.'},indent=2)+'\n')

if __name__=='__main__':main()
