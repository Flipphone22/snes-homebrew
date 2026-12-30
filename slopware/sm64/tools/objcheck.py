#!/usr/bin/env python3
"""objcheck.py SCRIPT.keys PC.log: a test's '# expect' lines (Python, about the states s of its steps) hold?
s[i]: level x y z action health coins stars enemies door room ridden near solids"""
import re
import sys
from types import SimpleNamespace as N
s = []
foes = []       # step row state x y z of each enemy, shapes: step row x y z pitch yaw roll ridden of what moves, loot: step kind x y z
shapes, loot = [], []
clock = []
place = []      # step next (chest) wrong top dry drained lake water: game/places.inc
for l in open(sys.argv[2]):
    if l.startswith('clock'):       # step timing time power y floor: struct Shown in game/objects.h
        n = l.replace(':', '').split()
        clock.append(N(step=int(n[1]), timing=int(n[2]), time=int(n[3]), power=int(n[5]), y=int(n[6]), floor=int(n[8], 16)))
        continue
    if l.startswith('foe'):
        n = [int(v) for v in re.findall(r'-?\d+', l)]
        if 'shape' in l:
            shapes.append(N(step=n[0], row=n[1], x=n[2], y=n[3], z=n[4], pitch=n[11], yaw=n[12], roll=n[13], ridden=n[14]))
        elif 'place' in l:
            place.append(N(step=n[0], next=n[1], wrong=n[2], top=n[3], dry=n[4], drained=n[5], lake=n[6], water=n[7]))
        elif 'loot' in l:
            loot.append(N(step=n[0], kind=n[1], x=n[3], y=n[4], z=n[5]))
        else:
            foes.append(N(step=n[0], row=n[1], state=n[2], x=n[3], y=n[4], z=n[5]))
        continue
    v = [int(x, 16) for x in l.split()[7:]]
    if len(v) == 12:
        g = lambda x: x - 65536 * (x >> 15)
        s.append(N(level=v[0], x=g(v[1]), y=g(v[2]), z=g(v[3]), action=v[4] | v[5] << 16, health=v[6], coins=v[7], stars=v[8],
                   enemies=v[9] & 255, door=v[9] >> 8 & 1, room=v[9] >> 9, ridden=v[10], near=v[11] & 255, solids=v[11] >> 8))
def states(row):
    return {f.state for f in foes if f.row == row}


def reach(l, row, k):       # how far it goes: k: 'x', 'pitch'...
    v = [getattr(f, k) for f in l if f.row == row]
    return max(v) - min(v) if v else 0


acts = [a for a in (x.action for x in s)]
bad = []
for l in open(sys.argv[1], encoding='utf-8'):
    m = re.match(r'# expect (.*)', l)
    if m and not eval(m.group(1)):
        bad.append(m.group(1))
print('passed' if s and not bad else 'FAILED: ' + '; '.join(bad))
if '-v' in sys.argv:
    p = None
    for i, x in enumerate(s):
        k = (x.level, x.action, x.health >> 6, x.coins, x.stars, x.enemies, x.door, x.room, x.ridden, x.solids)
        if k != p:
            print(i, 'area %d at %d %d %d action %08x health %x coins %d stars %d enemies %d door %d room %d ridden %d near %d solid %d' % (x.level, x.x, x.y, x.z, x.action, x.health, x.coins, x.stars, x.enemies, x.door, x.room, x.ridden, x.near, x.solids))
        p = k
