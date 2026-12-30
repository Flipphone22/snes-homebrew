#!/usr/bin/env python3
"""tables.py DIR: the renderer's tables (game/render.c says how they are used)"""
import math
import struct
import sys

d = sys.argv[1]


def words(name, l):
    open(d + '/' + name, 'wb').write(b''.join(struct.pack('<H', v & 0xFFFF) for v in l))


words('ztable.bin', [min(32767, (1 << 27) // max(z, 4096)) for z in range(16384)])
words('dytable.bin', [min(32767, (1 << 19) // max(y, 17)) for y in range(2048)])
words('steep.bin', [min(32767, f * 32768 // dy) if dy else 0 for dy in range(17) for f in range(32)])
words('sines.bin', [max(-32767, min(32767, round(32768 * math.sin(i * math.pi / 2048)))) for i in range(4096)])
# 64 characters from the space on, 8 x 8, 2 bits: 1 = white, 2 = its shadow. Drawn here, 5 x 7.
font = {
    'A': '0E11111F111111', 'B': '1E11111E11111E', 'C': '0E11101010110E', 'D': '1E11111111111E', 'E': '1F10101E10101F', 'F': '1F10101E101010',
    'G': '0E11101711110F', 'H': '1111111F111111', 'I': '0E04040404040E', 'J': '0702020202120C', 'K': '11121418141211', 'L': '1010101010101F',
    'M': '111B1515111111', 'N': '11191915131311', 'O': '0E11111111110E', 'P': '1E11111E101010', 'Q': '0E11111115120D', 'R': '1E11111E141211',
    'S': '0F10100E01011E', 'T': '1F040404040404', 'U': '1111111111110E', 'V': '11111111110A04', 'W': '1111111515150A', 'X': '11110A040A1111',
    'Y': '1111110A040404', 'Z': '1F01020408101F', '0': '0E11131519110E', '1': '040C040404040E', '2': '0E11010204081F', '3': '1F02040201110E',
    '4': '02060A121F0202', '5': '1F101E0101110E', '6': '0608101E11110E', '7': '1F010204080808', '8': '0E11110E11110E', '9': '0E11110F01020C',
    '.': '00000000000C0C', ':': '000C0C000C0C00', '-': '0000001F000000', '/': '00010204081000', "'": '0C040800000000', '!': '04040404040004', '%': '18190204081303',
    ',': '000000000C0408', '?': '0E110102040004', '"': '0A0A0000000000', '(': '02040808080402', ')': '08040202020408', '>': '080C0E0F0E0C08', '<': '02060E1E0E0602',
    '&': '0C12140815120D', '+': '0004041F040400', '=': '00001F001F0000', '*': '00150E1F0E1500', ';': '000C0C000C0408', '#': '0A0A1F0A1F0A0A', '$': '040F140E051E04'}
data = bytearray()
for c in range(32, 96):
    rows = bytes.fromhex(font.get(chr(c), '00' * 7)) + b'\0'
    for y in range(8):
        ink = rows[y] << 2
        shadow = (rows[y - 1] << 1 if y else 0) & ~ink
        data += bytes((ink, shadow))
open(d + '/font.bin', 'wb').write(data)
