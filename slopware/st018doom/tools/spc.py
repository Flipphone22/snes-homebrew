"""The sound driver: a one-pass-per-label SPC700 assembler for the few instructions it uses, and
the driver itself. Plays Doom's PC speaker effects and one-voice songs, all of them in ARAM."""

# mnemonic: (opcode, operand kinds); b byte, w word, r relative. Bytes go out in this order.
OPS = {
    'mov a,#': (0xE8, 'b'), 'mov x,#': (0xCD, 'b'), 'mov y,#': (0x8D, 'b'),
    'mov dp,#': (0x8F, 'bb'),          # value, address
    'mov a,dp': (0xE4, 'b'), 'mov dp,a': (0xC4, 'b'), 'mov x,dp': (0xF8, 'b'), 'mov dp,x': (0xD8, 'b'),
    'mov y,dp': (0xEB, 'b'), 'mov dp,y': (0xCB, 'b'), 'mov a,[dp]+y': (0xF7, 'b'),
    'mov a,!abs+x': (0xF5, 'w'), 'mov x,a': (0x5D, ''), 'mov a,x': (0x7D, ''), 'mov y,a': (0xFD, ''),
    'mov a,y': (0xDD, ''), 'mov sp,x': (0xBD, ''), 'incw': (0x3A, 'b'), 'decw': (0x1A, 'b'),
    'movw ya,dp': (0xBA, 'b'), 'movw dp,ya': (0xDA, 'b'), 'addw ya,dp': (0x7A, 'b'),
    'dec dp': (0x8B, 'b'), 'inc x': (0x3D, ''), 'cmp a,#': (0x68, 'b'), 'cmp a,dp': (0x64, 'b'),
    'cmp x,#': (0xC8, 'b'), 'and a,#': (0x28, 'b'), 'lsr a': (0x5C, ''), 'asl a': (0x1C, ''),
    'or a,dp': (0x04, 'b'), 'beq': (0xF0, 'r'), 'bne': (0xD0, 'r'), 'bcc': (0x90, 'r'), 'bcs': (0xB0, 'r'),
    'bmi': (0x30, 'r'), 'bpl': (0x10, 'r'), 'bra': (0x2F, 'r'), 'call': (0x3F, 'w'), 'jmp': (0x5F, 'w'),
    'ret': (0x6F, ''), 'clrp': (0x20, ''),
}


def assemble(org, program):
    size = {'b': 1, 'w': 2, 'r': 1}
    labels, at = {}, org
    for item in program:
        if isinstance(item, str):
            labels[item] = at
        else:
            at += 1 + sum(size[k] for k in OPS[item[0]][1])
    out = bytearray()
    for item in program:
        if isinstance(item, str):
            continue
        code, kinds = OPS[item[0]]
        out.append(code)
        assert len(item) - 1 == len(kinds), item
        for kind, v in zip(kinds, item[1:]):
            v = labels.get(v, v)
            if kind == 'w':
                out += v.to_bytes(2, 'little')
            elif kind == 'b':
                out.append(v & 0xFF)
            else:
                d = v - (org + len(out) + 1)
                assert -128 <= d < 128, item
                out.append(d & 0xFF)
    return bytes(out)


ORG = 0x0200
TABLES = 0x0600       # pitch low, pitch high (128 each), song starts low, high (16 each)
DIRECTORY = 0x0800
SAMPLE = 0x0810
DATA = 0x0900
PIT = 1193182
MUSIC_VOLUME = 26

# direct page
SFX, SFXLEFT, SFXVOL = 0x00, 0x02, 0x04
SONG, SONGLEFT, START, NOTE, LOOP, PLAYING = 0x06, 0x08, 0x0A, 0x0C, 0x0D, 0x0E
SEEN, TMP, BASE = 0x0F, 0x10, 0x12
DSPA, DSPD = 0xF2, 0xF3
P0, P1, P2, P3 = 0xF4, 0xF5, 0xF6, 0xF7


def dsp(reg, value):
    return [('mov dp,#', reg, DSPA), ('mov dp,#', value, DSPD)]


def driver():
    p = [('clrp',), ('mov x,#', 0xEF), ('mov sp,x',), ('mov a,#', 0), ('mov x,#', 0)]
    for a in range(0x12):
        p.append(('mov dp,a', a))
    p += [('mov dp,#', DATA & 255, BASE), ('mov dp,#', DATA >> 8, BASE + 1)]
    p += dsp(0x6C, 0x20) + dsp(0x4C, 0) + dsp(0x5C, 0) + dsp(0x5D, DIRECTORY >> 8)
    p += dsp(0x0C, 0x7F) + dsp(0x1C, 0x7F) + dsp(0x2C, 0) + dsp(0x3C, 0) + dsp(0x4D, 0) + dsp(0x2D, 0)
    p += dsp(0x3D, 0x04)                                      # voice 2 is noise
    for v in (0, 1):                                          # squares, always on, silent at volume 0
        p += dsp(v * 16, 0) + dsp(v * 16 + 1, 0) + dsp(v * 16 + 4, 0) + dsp(v * 16 + 5, 0) + dsp(v * 16 + 7, 0x7F)
        p += dsp(v * 16 + 2, 0) + dsp(v * 16 + 3, 0x10)
    p += dsp(0x20, 40) + dsp(0x21, 40) + dsp(0x22, 0) + dsp(0x23, 0x10) + dsp(0x24, 0)
    p += dsp(0x25, 0x8F) + dsp(0x26, 0x18)                    # drums: at once up, then away
    p += [('mov dp,#', 57, 0xFA), ('mov dp,#', 0x01, 0xF1)]   # timer 0: 8000 / 57 = 140 Hz
    p += dsp(0x4C, 0x03) + [('mov dp,#', 0, P0)]

    p += ['main',
          ('mov a,dp', P0), ('cmp a,dp', SEEN), ('beq', 'time'),
          ('mov dp,a', SEEN), ('call', 'command'),
          ('mov a,dp', SEEN), ('mov dp,a', P0),
          'time', ('mov a,dp', 0xFD), ('beq', 'main'),
          ('call', 'effect'), ('call', 'music'), ('bra', 'main')]

    # port 3 below 128: an effect at that volume, ports 1 and 2 its offset;
    # else song port 1, 255 for none, looping with bit 0
    p += ['command', ('mov a,dp', P3), ('bmi', 'newsong'),
          ('lsr a',), ('mov dp,a', SFXVOL),
          ('mov a,dp', P1), ('mov y,dp', P2), ('addw ya,dp', BASE), ('movw dp,ya', SFX),
          ('mov y,#', 2), ('mov a,[dp]+y', SFX), ('mov dp,a', SFXLEFT),
          ('mov y,#', 3), ('mov a,[dp]+y', SFX), ('mov dp,a', SFXLEFT + 1),
          ('incw', SFX), ('incw', SFX), ('incw', SFX), ('incw', SFX), ('ret',),
          'newsong', ('and a,#', 1), ('mov dp,a', LOOP),
          ('mov a,#', 0), ('mov dp,a', PLAYING), ('mov dp,a', NOTE)]
    p += [('mov dp,#', 0x00, DSPA), ('mov dp,a', DSPD), ('mov dp,#', 0x01, DSPA), ('mov dp,a', DSPD)]
    p += [('mov x,dp', P1), ('cmp x,#', 16), ('bcs', 'nosong'),
          ('mov a,!abs+x', TABLES + 256), ('mov dp,a', START),
          ('mov a,!abs+x', TABLES + 272), ('mov dp,a', START + 1),
          ('mov dp,#', 1, PLAYING), ('call', 'rewind'),
          'nosong', ('ret',),
          'rewind', ('movw ya,dp', START), ('movw dp,ya', SONG),
          ('mov y,#', 0), ('mov a,[dp]+y', SONG), ('mov dp,a', SONGLEFT),
          ('mov y,#', 1), ('mov a,[dp]+y', SONG), ('mov dp,a', SONGLEFT + 1),
          ('incw', SONG), ('incw', SONG), ('ret',)]

    p += ['effect', ('mov a,dp', SFXLEFT), ('or a,dp', SFXLEFT + 1), ('beq', 'effectout'),
          ('decw', SFXLEFT), ('mov y,#', 0), ('mov a,[dp]+y', SFX), ('incw', SFX),
          ('mov x,a',), ('beq', 'effectquiet'),
          ('mov dp,#', 0x12, DSPA), ('mov a,!abs+x', TABLES), ('mov dp,a', DSPD),
          ('mov dp,#', 0x13, DSPA), ('mov a,!abs+x', TABLES + 128), ('mov dp,a', DSPD),
          ('mov a,dp', SFXVOL),
          'effectvol', ('mov dp,#', 0x10, DSPA), ('mov dp,a', DSPD), ('mov dp,#', 0x11, DSPA), ('mov dp,a', DSPD),
          ('ret',),
          'effectout', ('mov a,#', 0), ('bra', 'effectvol'),
          'effectquiet', ('mov a,#', 0), ('bra', 'effectvol')]

    p += ['music', ('mov a,dp', PLAYING), ('bne', 'musicon'), ('ret',),
          'musicon', ('mov a,dp', NOTE), ('beq', 'pair'), ('dec dp', NOTE), ('beq', 'pair'), ('ret',),
          'pair', ('mov a,dp', SONGLEFT), ('or a,dp', SONGLEFT + 1), ('bne', 'pairs'),
          ('mov a,dp', LOOP), ('bne', 'again'),
          ('mov dp,a', PLAYING), ('bra', 'musicvol'),
          'again', ('call', 'rewind'),
          'pairs', ('decw', SONGLEFT), ('mov y,#', 1), ('mov a,[dp]+y', SONG), ('mov dp,a', NOTE),
          ('mov y,#', 0), ('mov a,[dp]+y', SONG), ('mov x,a',), ('incw', SONG), ('incw', SONG),
          ('mov a,x',), ('bmi', 'drum'), ('cmp a,#', 0), ('beq', 'musicvol'),
          ('mov dp,#', 0x02, DSPA), ('mov a,!abs+x', TABLES), ('mov dp,a', DSPD),
          ('mov dp,#', 0x03, DSPA), ('mov a,!abs+x', TABLES + 128), ('mov dp,a', DSPD),
          ('mov a,#', MUSIC_VOLUME),
          'musicvol', ('mov dp,#', 0x00, DSPA), ('mov dp,a', DSPD), ('mov dp,#', 0x01, DSPA), ('mov dp,a', DSPD),
          ('ret',),
          'drum', ('and a,#', 3), ('mov x,a',), ('mov dp,#', 0x6C, DSPA),
          ('mov a,!abs+x', TABLES + 288), ('mov dp,a', DSPD),
          ('mov dp,#', 0x4C, DSPA), ('mov dp,#', 0x04, DSPD), ('bra', 'pair')]
    return assemble(ORG, p)


def image(data, song_offsets, divisors):
    """ARAM from ORG on: driver, tables, sample and the WAD's sounds and songs."""
    code = driver()
    assert ORG + len(code) <= TABLES
    pitches = [0] + [min(0x3FFF, round(PIT / d * 16 / 32000 * 4096)) for d in divisors[1:]]
    songs = [DATA + o for o in song_offsets] + [DATA + song_offsets[-1]] * (16 - len(song_offsets))
    ram = bytearray(DATA - ORG)
    ram[:len(code)] = code
    t = TABLES - ORG
    ram[t:t + 128] = bytes(p & 255 for p in pitches)
    ram[t + 128:t + 256] = bytes(p >> 8 for p in pitches)
    ram[t + 256:t + 272] = bytes(s & 255 for s in songs)
    ram[t + 272:t + 288] = bytes(s >> 8 for s in songs)
    ram[t + 288:t + 292] = bytes([0x2E, 0x38, 0x3F, 0x3A])    # noise: kick, snare, cymbal, other
    d = DIRECTORY - ORG
    ram[d:d + 4] = bytes([SAMPLE & 255, SAMPLE >> 8] * 2)
    s = SAMPLE - ORG
    ram[s:s + 9] = bytes([0xB3]) + b'\x77' * 4 + b'\x99' * 4  # a square of 16 samples, looping
    assert DATA + len(data) <= 0xFFC0
    return bytes(ram) + data
