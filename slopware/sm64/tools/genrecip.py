#!/usr/bin/env python3
"""genrecip.py recip.bin roots.bin: 0xFFFFFFFF / (v + 1) - 65535 for v from 32768 to 65535; roots of v << 22, v from 256 to 1023"""
import math
import struct
import sys
open(sys.argv[1], 'wb').write(struct.pack('<32768H', *(0xFFFFFFFF // (v + 1) - 65535 for v in range(32768, 65536))))
open(sys.argv[2], 'wb').write(struct.pack('<768H', *(math.isqrt(v << 22) for v in range(256, 1024))))
