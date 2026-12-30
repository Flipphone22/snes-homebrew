#!/usr/bin/env python3
"""known.py GBA ROM OBJS: LEVEL.known from LEVEL.colors: the colours the objects' shapes got in tools/import_world.py, by the shape's name; for tools/objects.py -finish"""
import os
import pickle
import sys
gba, rom, out = sys.argv[1:4]
sys.argv = ['known']
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models
import objects
import placed
objects.load(models.Models(gba, rom), placed.AREAS)
for n in placed.AREAS:
    a = objects.ALL[n]
    a.build()
    c = pickle.load(open(out + '/' + n + '.colors', 'rb'))
    assert len(c) == len(a.meshes) and all(len(x) == len(m['faces']) for x, m in zip(c, a.meshes)), n
    pickle.dump({repr(m['key']): x for x, m in zip(c, a.meshes)}, open(out + '/' + n + '.known', 'wb'))
