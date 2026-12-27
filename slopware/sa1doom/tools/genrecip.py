#!/usr/bin/env python3
"""genrecip.py recip.bin: 0xFFFFFFFF / (v + 1) - 65535 for v from 32768 to 65535"""
import struct
import sys
open(sys.argv[1], 'wb').write(struct.pack('<32768H', *(0xFFFFFFFF // (v + 1) - 65535 for v in range(32768, 65536))))
