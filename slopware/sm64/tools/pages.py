"""python3 pages.py DATA: the title's, the file select's three and the cake's pages, each as a level's part for tools/crunch.c (game/items.c, unpack_there): where it goes in RAM, kind 14, how long, 0, itself"""
import os, re, struct, sys
d = sys.argv[1]
b = open(d + '/screens.bin', 'rb').read()        # tools/screens.py: the files' pages, the sound's, the stars'
cuts = [int(re.search(r'SCREEN_%s (\d+)' % k, open(os.path.dirname(os.path.abspath(__file__)) + '/../game/screens.h').read()).group(1)) for k in ('SOUND', 'STARS')]
for name, at, q in (('screens0', 0x421600, b[:cuts[0]]), ('screens1', 0x41C800, b[cuts[0]:cuts[1]]), ('screens2', 0x430000, b[cuts[1]:]),
                    ('cake', 0x421600, open(d + '/cake.lz.raw', 'rb').read()), ('title', 0x430000, open(d + '/title.bin', 'rb').read())):
    assert (at & 0xFFFF) + len(q) <= 65536, name
    open(d + '/' + name + '.parts', 'wb').write(struct.pack('<II', 14 << 24 | at, len(q)) + q)
