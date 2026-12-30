#!/usr/bin/env python3
"""objects.py GBA ROM OUTDIR [LEVEL...]: the objects of the areas for the cartridge and for the tools that prepare the levels.
OUTDIR/LEVEL.scene (a pickle, for tools/import_world.py): scenery that never moves and closed doors as triangles, the meshes'
colours, which display list belongs to which rooms; OUTDIR/LEVEL.marks (tools/build_world.c): what is drawn as a small flat
picture and where, to be put in order with the polygons; and after import_world.py has given colours (LEVEL.colors),
objects.py ... -finish writes LEVEL.objs, what game/objects.c reads (struct Placed, Mesh... there).
OUTDIR/omitted.txt: every kind of object that is not in the game, with how many there are."""
import glob
import math
import os
import pickle
import re
import struct
import sys

import models
import placed

COIN, RED, BLUE, STAR, TREE, POLE, DOOR, WARPDOOR, STARDOOR, WARP, FADE, PLATFORM, SOLID, GOOMBA, BOBOMB, REDSTAR, SECRET, SECRETSTAR, SWITCH, SIGNPOST, CHOMP, LEVER, KING, BOSSSTAR, BOX, XBOX, ONEUP, TRIGGER, HEART, PURPLE, CAPSWITCH, FLAME, DIAMOND, TOAD, MINE, CLAM, SEAWEED, CHEST, SHELL, MOLEHOLE, SPINDRIFT, AMP, FLYGUY, SCUTTLE, PIRANHA, SKEETER, BOO, SNUFIT, BULLY, SPITTER = range(1, 51)
KOOPA, CHUCKYA, HEAVEHO, BLIZZARD, MOLE, MRI, SWOOP, POKEY, LAKITU, SPINY, BALL, BOMBER, THROWER, FIREBALL, FIREPLANT, CRATE, BUBBA, BIGBOO, WIGGLER, EYEROK, BOWSER = range(SPITTER + 1, SPITTER + 22)
PENGUIN, KRACER, MIPS, UKIKI, HOOT, YOSHI, KLEPTO, MANTA, JETRING, UNAGI, SUSHI, BUB, SCHOOL, BUTTERFLY, BIRDS, TWEESTER, WHIRL, WINDY, BOOKEND, CHAIR, PIANO, BOOKMAN, BULLET, MONEYBAG, BOULDER, SNOWBALL, SNOWHEAD, CAMLAKITU, SLIDER, LOOSE, CANNON, GOAL, NOISE, DRAIN_, PIPE = range(BOWSER + 1, BOWSER + 36)
STILL, SPIN, SLIDE, SEESAW, TRACK, ELEVATOR, SQUARE, SINK, TILT, THERE, ARROW, FLOAT, FERRIS, ROLL, PITCH, STOPGO, UPDOWN, SWING, CHECKER, DROP, OUT, WAVE = range(22)
HAND, PENDULUM, WING, DRAW, SQUISH, MOUND, BOMP, BAR, PILLAR, PUSHBOX, STAIRS, TOX, TUMBLE, DONUT, THWOMP, HGRINDEL, BOARD, LOG, TRAPFLOOR, BBHTILT, CONTROL, OCTA, VOLTRAP, SPINDEL, BOOKSHELF, LIFT, WHOMP, WOOD, COFFIN, PUZZLE, PYRAMID, SHIPBOX, DRAIN, ARENA, DORRIE, FALLS, CANNONS, CLOCKWORK, PRESS, GATE, LID, HULL, HANDBOX = range(22, 65)
HIGHER = 100     # a star out of a box is over it
PICTURE = dict(FLAME=64, BLUE_FLAME=65, DIAMOND=66, TOAD=67, MINE=68, CLAM=69, SEAWEED=70, CHEST=71, SHELL=72)    # tools/cutouts.py
# stars that somebody leaves: whose, which of the level's, where
LEFT = dict(wf=[('WhompKingBoss', 0, 180, 3880, 340)], ccm=[('SnowmansHead', 4, -4700, -1024, 1890), ('TuxiesMother', 1, 3167, -4300, 5108)], ccm2=[('RacingPenguin', 2, -7339, -5700, -6774)],
            thi=[('FirePiranhaPlant', 0, -6300, -1850, -6300), ('Koopa', 2, 7100, -1300, -6000)], thi3=[('WigglerHead', 5, 0, 2048, 0)], ssl=[('Klepto', 0, -5550, 300, -930)], ssl3=[('EyerokBoss', 3, 0, -900, -3700)],
            bob=[('Koopa', 1, 3030, 4500, -4600)], pss=[('Slide', 1, -6358, -4300, 4700)], jrb=[('Unagi', 1, 6833, -3654, 2230), ('TreasureChestsJRB', 2, -1800, -2500, -1700)],
            ttm=[('UkikiCage', 1, 2500, -1200, 1300)], ddd=[('MantaRay', 4, -3180, -3600, 120), ('TreasureChestsDDD', 1, -1900, -4000, -1400)], ddd2=[('JetStreamRingSpawner', 3, 3400, -3200, -500)],
            sl=[('BigChillBully', 1, 130, 1600, -4335)], lll=[('BigBully', 0, 0, 950, -6800), ('BigBullyWithMinions', 1, 3700, 600, -5500)],
            bbh=[('GhostHuntBigBoo', 0, 980, 1100, 250), ('BalconyBigBoo', 4, 700, 3200, 1900), ('MerryGoRoundBooManager', 1, -1600, -2100, 205), ('MrI', 5, 1370, 2000, -320)])
CHESTS = dict(TreasureChestsShip=[(400, -350, -2700, 0), (650, -350, -940, -0x6001), (-550, -350, -770, 0x5FFF), (100, -350, -1700, 0)],
              TreasureChestsJRB=[(-1700, -2812, -1150, 0x7FFF), (-1150, -2812, -1550, 0x7FFF), (-2400, -2812, -1800, 0x7FFF), (-1800, -2812, -2100, 0x7FFF)],
              TreasureChestsDDD=[(-4500, -5119, 1300, -0x6001), (-1800, -5119, 1050, 0x1FFF), (-4500, -5119, -1100, 9102), (-2400, -4607, 125, 16019)])
# scenery that may go, stay away in some acts, or is only stood on. b of its row: what it is, for the game; 0: it only stays
PROPS = dict(RockSolid=0, PillarBase=0, Tower=0, BulletBillCannon=0, LLLHexagonalMesh=0, SunkenShipPart=0, SunkenShipPart2=0, ShipPart3=0, InSunkenShip=0, InSunkenShip2=0, InSunkenShip3=0,
             TowerDoor=1, WFBreakableWallRight=2, WFBreakableWallLeft=2, UkikiCage=3, BowsersSub=4, BowserSubDoor=4, HiddenStaircaseStep=6, MoatGrills=7, HiddenAt120Stars=8,
             THIHugeIslandTop=9, THITinyIslandTop=9)        # 10: the lid of a cannon; 11: until the submarine's star is taken; 12: from then on
PAINTINGS = dict(castle_inside=[0, 1, 2, 3], castle_inside2=[8, 9, 10, 11, 12, 13], castle_inside3=[4, 5, 6, 7], hmc=[0], ttm=[0])     # sPaintingGroups
VERTS, SLOTS = 2336, 60     # game/render.h: a mesh's corners come after the level's
STAIRSHAPES = [[('bits_seg7_collision_0701' + c, 'MODEL_BITS_STAIRCASE' + m) for c, m in (('B734', '_FRAME4'), ('B59C', '_FRAME3'), ('B404', '_FRAME2'), ('B26C', '_FRAME1'), ('B0D4', ''))],
               [('bitdw_seg7_collision_0700' + c, 'MODEL_BITDW_STAIRCASE' + m) for c, m in (('FD9C', ''), ('FC7C', '_FRAME1'), ('FB5C', '_FRAME2'), ('FA3C', '_FRAME3'), ('F91C', '_FRAME4'))],
               [('rr_seg7_collision_070' + c, 'MODEL_RR_TRICKY_TRIANGLES' + m) for c, m in (('2A6B4', '_FRAME4'), ('2A32C', '_FRAME3'), ('29FA4', '_FRAME2'), ('29C1C', '_FRAME1'), ('29924', ''))]]
SEESAWS = 'bitdw_seg7_collision_0700F70C bits_seg7_collision_0701ADD8 bits_seg7_collision_0701AE5C bob_seg7_collision_bridge bitfs_seg7_collision_07015928 rr_seg7_collision_07029750 rr_seg7_collision_07029858 vcutm_seg7_collision_0700AC44'.split()
SLIDES = 'bits_seg7_collision_0701A9A0 bits_seg7_collision_0701AA0C bitfs_seg7_collision_07015714 bitfs_seg7_collision_07015768 rr_seg7_collision_070295F8 rr_seg7_collision_0702967C - bitdw_seg7_collision_0700F688'.split()
TRACKS = 'rr_seg7_trajectory_0702EC3C rr_seg7_trajectory_0702ECC0 ccm_seg7_trajectory_0701669C bitfs_seg7_trajectory_070159AC hmc_seg7_trajectory_0702B86C lll_seg7_trajectory_0702856C lll_seg7_trajectory_07028660 rr_seg7_trajectory_0702ED9C rr_seg7_trajectory_0702EEE0'.split()
ONTRACK = 'rr_seg7_collision_07029038 ccm_seg7_collision_070163F8 checkerboard_platform_seg8_collision_0800D710 bitfs_seg7_collision_070157E0'.split()
ELEVATORS = [(-51, 0, 0), (-461, 0, 0), (-512, 0, 0), (-2611, 0, 0), (-2360, 0, 0), (214, 0, 0), (-50, 1945, 1)]
WARPED = ('bhvWarp', 'bhvWarpPipe', 'bhvFadingWarp', 'bhvDoorWarp', 'bhvStarDoor')
LAYOUT = dict(CASTLE='castle_inside')


def sins(a):
    return math.sin(a * math.pi / 32768)


def coss(a):
    return math.cos(a * math.pi / 32768)


class Ground:
    """floors of an area's collision, with their rooms"""
    def __init__(self, d, name):
        lev, area = d.split(name)
        base = '%s/levels/%s/areas/%d/' % (d.root, lev, area)
        rooms = placed.read(base + 'room.inc.c')
        rooms = [int(x) for x in re.findall(r'\b\d+\b', rooms[rooms.index('{'):])] if rooms else None
        v, self.f, i, kind = [], [], 0, ''
        for c, a in placed.calls(placed.read(base + 'collision.inc.c')):
            if c == 'COL_VERTEX':
                v.append(tuple(int(x) for x in a))
            elif c == 'COL_TRI_INIT':
                kind = a[0]
            elif c in ('COL_TRI', 'COL_TRI_SPECIAL'):
                p = [v[int(x)] for x in a[:3]]
                n = models.cross(models.sub(p[1], p[0]), models.sub(p[2], p[1]))
                l = math.sqrt(sum(x * x for x in n))
                if l and n[1] / l > .01:
                    self.f.append((min(q[0] for q in p), max(q[0] for q in p), min(q[2] for q in p), max(q[2] for q in p), p, [x / l for x in n], rooms[i] if rooms and i < len(rooms) else 0, kind))
                i += 1

    def at(self, x, y, z, any_kind=False):
        """height, room, kind of the highest floor not above y + 78"""
        best = (-20000, 0, '')
        for x0, x1, z0, z1, p, n, room, kind in self.f:
            if x < x0 or x > x1 or z < z0 or z > z1 or 'INTANGIBLE' in kind and not any_kind:
                continue
            if any((p[i][2] - z) * (p[(i + 1) % 3][0] - p[i][0]) - (p[i][0] - x) * (p[(i + 1) % 3][2] - p[i][2]) < 0 for i in range(3)):
                continue
            h = p[0][1] - (n[0] * (x - p[0][0]) + n[2] * (z - p[0][2])) / n[1]
            if h <= y + 78 and h > best[0]:
                best = (h, room, kind)
        return best


def area_index(M, level, area):
    """LEVEL_X and an area to its place in tools/levels.txt; None: not in the game"""
    n = level[6:].lower()
    n = LAYOUT.get(level[6:], n)
    names = [n + (str(area) if area > 1 else '')]
    if n == 'castle_inside' and area == 1:
        names = ['castle_inside']
    for x in names:
        if x in placed.AREAS:
            return placed.AREAS.index(x)
    return None


class Area:
    def __init__(self, M, name):
        self.M, self.name = M, name
        self.lev, self.area = M.d.split(name)
        self.ship = set()
        self.objs, self.warps = M.d.area(name)
        self.ground = Ground(M.d, name)
        self.rows, self.tris, self.marks, self.meshes, self.dest, self.left = [], [], [], [], [], {}
        self.groups, self.acts, self.once = 0, [], set()
        self.rooms()

    def rooms(self):
        """display list -> cluster (1 on), room -> bits of the clusters that are to be seen from it"""
        src = placed.read('%s/levels/%s/areas/%d/geo.inc.c' % (self.M.root, self.lev, self.area)) + placed.read('%s/levels/%s/geo.c' % (self.M.root, self.lev))
        self.cluster, self.seen = {}, [0]
        lay = dict(re.findall(r'const GeoLayout (\w+)\[\] = \{(.*?)\n\};', src, re.S))
        for b in lay.values():
            if 'geo_switch_area' not in b:
                continue
            b = b[b.index('geo_switch_area'):]
            cases = [re.findall(r'GEO_DISPLAY_LIST\(\s*\w+\s*,\s*(\w+)\s*\)', lay[c]) for c in re.findall(r'GEO_BRANCH\(1, (\w+)\)', b[:b.index('GEO_CLOSE_NODE')])]
            where = {}
            for i, c in enumerate(cases):
                for x in c:
                    where.setdefault(x, set()).add(i)
            kinds = []
            for x, s in where.items():
                if s not in kinds:
                    kinds.append(s)
                self.cluster[x] = kinds.index(s) + 1
            for c in cases:
                self.seen.append(sum(1 << k - 1 for k in {self.cluster[x] for x in c}))

    def room_of(self, x, y, z):
        """the cluster at a place: the one that all rooms of the floor there share, if it is one; else 0"""
        r = self.ground.at(x, y + 100, z)[1]
        if not r or r >= len(self.seen):
            return 0
        s = self.seen[r]
        return s.bit_length() if s & (s - 1) == 0 else 0

    def add(self, kind, p, x, y, z, yaw=0, mesh=255, move=0, a=0, b=0):
        self.rows.append([kind, p & 255, int(round(x)), int(round(y)), int(round(z)), int(yaw) & 65535, mesh, move, int(a), int(b)])
        return len(self.rows) - 1

    def mark(self, i, x, y, z, w, h0, h1, kind):
        self.marks.append((i, kind, int(round(x)), int(round(y)), int(round(z)), w, h0, h1, self.room_of(x, y, z)))

    def mesh(self, o, col=None, scale=(1, 1, 1), draw=True, least=0, tolerance=.12, geo=None, stand=True, thin=False, dx=0, case=0, tilt=None):
        key = (geo or o['geo'], col, scale, draw, case) + ((tilt,) if tilt else ())
        for i, m in enumerate(self.meshes):
            if m['key'] == key:
                return i
        m = dict(key=key, faces=[], tris=[])
        g = geo or o['geo'] or self.M.common.get(self.M.d.value(o['model']))
        if draw:
            flat = self.M.flat(self.M.triangles(self.lev, g, case), least=least, tolerance=tolerance, skins='-finish' in sys.argv)     # the worlds are built with the plain ones
            wider = self.wider([v for f in flat for v in f[0]]) if thin else None
            for p, c, double, n in flat:
                if thin:
                    p = [wider(v) for v in p]
                p = [tuple(int(round(v[k] * scale[k])) + (dx if k == 0 else 0) for k in range(3)) for v in p]
                if thin:
                    p, double = [(x, y, 0) for x, y, z in p], True
                n = self.M.I.face_normal(p)
                if n and (not thin or n[2] > .9):
                    m['faces'].append((p, c, double, n))
        if col:
            v, t = self.M.collision(col)
            for kind, *ix in t:
                p = [tuple(int(round(v[i][k] * scale[k])) for k in range(3)) for i in ix]
                if tilt:
                    p = [tuple(int(round(k)) for k in turned(q, *tilt)) for q in p]
                n = self.M.I.face_normal(p)
                if n:
                    m['tris'].append((p, n, kind))
        elif stand:
            for p, c, double, n in m['faces']:
                for k in range(1, len(p) - 1):
                    m['tris'].append(([p[0], p[k], p[k + 1]], n, 'SURFACE_DEFAULT'))
        self.meshes.append(m)
        return len(self.meshes) - 1

    def lying(self, i, turn):
        """a mesh once more, the next number, as it is when it has fallen over: other faces are floors then"""
        m = self.meshes[i]
        key = ('lying',) + m['key']
        if any(q['key'] == key for q in self.meshes):
            return
        n = dict(key=key, faces=[([turn(q) for q in p], c, d, turn(k)) for p, c, d, k in m['faces']], tris=[([turn(q) for q in p], turn(k), kind) for p, k, kind in m['tris']])
        assert len(self.meshes) == i + 1
        self.meshes.append(n)

    @staticmethod
    def wider(points, by=6):
        """doors: a little over their frame, else what is behind shows between the two, by rounding"""
        xs, top = [v[0] for v in points], max(v[1] for v in points)
        a, b = min(xs), max(xs)
        return lambda v: [v[0] + by * ((v[0] > b - 1) - (v[0] < a + 1)), v[1] + by * (v[1] > top - 1), v[2]]

    def scenery(self, o, least=0, scale=1.0, group=0, want=None, case=0, double=False, thin=False, dx=0, lean=0, tall=None, tilt=None):
        """its triangles go into the world"""
        g = o['geo'] or self.M.common.get(self.M.d.value(o['model']))
        s, c = sins(o['yaw']), coss(o['yaw'])
        room = 0 if group else self.room_of(o['x'], o['y'], o['z'])
        every = list(self.M.triangles(self.lev, g, case))
        wider = self.wider([v['pos'] for t in every for v in t['v']]) if thin else list
        for t in every:
            p = [[v[0] * scale + dx, v[1] * (scale if tall is None else tall), v[2] * scale] for v in (wider(v['pos']) for v in t['v'])]
            if thin:
                p = [[v[0], v[1], 0] for v in p]
            if lean:
                p = [[v[0], v[1] * coss(lean) - v[2] * sins(lean), v[1] * sins(lean) + v[2] * coss(lean)] for v in p]
            if tilt:
                p = [turned(q, *tilt) for q in p]
            n = self.M.I.face_normal(p)
            if n is None or models.area(p) < least or want and not want(n, p):
                continue
            q = [[o['x'] + v[0] * c + v[2] * s, o['y'] + v[1], o['z'] + v[2] * c - v[0] * s] for v in p]
            t = dict(t, v=[dict(v, pos=x) for v, x in zip(t['v'], q)], group=group, room=room)
            if double or thin:
                t['state'] = dict(t['state'], cull=False)
            self.tris.append(t)

    def plain(self, pts, color, double=True, group=0, room=0):
        for k in range(1, len(pts) - 1):
            self.tris.append(dict(plain=color, v=[dict(pos=list(map(float, q))) for q in (pts[0], pts[k], pts[k + 1])], double=double, group=group, room=room, layer='LAYER_OPAQUE'))

    def post(self, x, y0, y1, z, r, color):
        room = self.room_of(x, y0 + 50, z)
        self.plain([(x - r, y0, z), (x + r, y0, z), (x + r, y1, z), (x - r, y1, z)], color, room=room)
        self.plain([(x, y0, z - r), (x, y0, z + r), (x, y1, z + r), (x, y1, z - r)], [c * .8 for c in color], room=room)

    def left_star(self, b):
        for q in LEFT.get(self.name, []):
            if q[0] == b and (b, 'left') not in self.once:
                self.once.add((b, 'left'))
                x, y, z = q[2:]
                self.mark(self.add(BOSSSTAR, q[1], x, y, z), x, y, z, 50, -50, 50, STAR)
                return len(self.rows) - 1
        return -1

    def prop(self, o, what, more=0):
        """scenery, and what is stood on. a: how far that reaches from its place, b: what it is, + 256 * its own number"""
        group = 0
        if what:
            self.groups += 1
            group = self.groups
        tilt = None
        if 'SunkenShip' in o['bhv'] and o['bhv'][-1] != '3':       # it lies as it fell
            tilt = tuple(self.M.d.num(a[1]) for n, a in self.M.bhv['bhvSunkenShipSetRotation'] if n == 'SET_INT')
            assert len(tilt) == 3 and not o['yaw']
        if o['geo'] or self.M.common.get(self.M.d.value(o['model'])):
            self.scenery(o, group=group, tilt=tilt)
        own = next((a[0] for n, a in self.M.bhv.get(o['bhv'], []) if n == 'LOAD_COLLISION_DATA'), None)
        if not own and not what:
            return
        m = self.mesh(o, own, draw=False, tilt=tilt) if own else 255
        r = max([max(abs(v[0]), abs(v[2])) for t in self.meshes[m]['tris'] for v in t[0]] + [0]) if own else 0
        self.add(SOLID, group, o['x'], o['y'], o['z'], o['yaw'], m, STILL, r, (what if what < 100 else 0) + 256 * (more & 127))

    def press(self, kind, o, col, y, s, down, a=0, b=0, case=0):
        """a switch: the level shows it as it is, group p, and pressed down, group p + 1; the meshes, one after the other, are what is between. down: their heights"""
        for h in (s, down[-1]):
            self.groups += 1
            self.scenery(dict(o, y=y), scale=s, group=self.groups, case=case, tall=h)
        m = [self.mesh(o, col, (s, h, s), draw=0 < i < len(down), case=case) for i, h in enumerate((s,) + down)]
        assert m == list(range(m[0], m[0] + len(m)))
        return self.add(kind, self.groups - 1, o['x'], y, o['z'], o['yaw'], m[0], PRESS, a, b)

    def leaves(self, o, w, h, d, col, color):
        """a gate of two leaves of three bars that swing open; the groups: shut, open. w: half of its width; h(x): its height there; d: how wide a bar is; a: to which side"""
        x, y, z, yaw = o['x'], o['y'], o['z'], o['yaw']
        for side in (-1, 1):
            hx, hz = x - side * w * coss(yaw), z + side * w * sins(yaw)
            shut = yaw + (0x8000 if side < 0 else 0) & 0xFFFF
            bars = [[(a, 0, 0), (a + d, 0, 0), (a + d, int(h(w - a - d)), 0), (a, int(h(w - a)), 0)] for a in (int((i + .5) * w / 3 - d / 2) for i in range(3))]
            for t in (shut, shut - side * 0x4000):
                self.groups += 1
                for q in bars:
                    self.plain([(hx + p[0] * coss(t), y + p[1], hz - p[0] * sins(t)) for p in q], color, group=self.groups)
            v, t = self.M.collision(col)
            tris = [[tuple(v[i]) for i in ix] for kind, *ix in t]
            self.meshes.append(dict(key=('leaf', col, side), faces=[(q, list(color), True, (0, 0, 1)) for q in bars], tris=[(p, self.M.I.face_normal(p), 'SURFACE_DEFAULT') for p in tris if self.M.I.face_normal(p)]))
            self.add(PLATFORM, self.groups - 1, int(round(hx)), y, int(round(hz)), shut, len(self.meshes) - 1, GATE, side)

    def bars(self, o, w, h, n, d, color):
        """a gate of n upright bars that can be taken away: the row of what stops him, on both sides. w: half of its width; h(x): its height there; d: half as thick"""
        x, y, z, yaw = o['x'], o['y'], o['z'], o['yaw']
        s, c = sins(yaw), coss(yaw)
        self.groups += 1
        for i in range(n):
            a, b = -w + (2 * i + .5) * w / n, -w + (2 * i + 1.5) * w / n
            self.plain([(x + q * c, y + v, z - q * s) for q, v in ((a, 0), (b, 0), (b, h(b)), (a, h(a)))], color, group=self.groups)
        top = max(h(-w), h(0), h(w))
        m = dict(key=('bars', w, top, d), faces=[], tris=[])
        for k in (d, -d):
            q = [(-w, 0, k), (w, 0, k), (w, int(top), k), (-w, int(top), k)][::1 if k > 0 else -1]
            for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
                m['tris'].append((list(t), self.M.I.face_normal(t), 'SURFACE_DEFAULT'))
        self.meshes.append(m)
        return self.add(SOLID, self.groups, x, y, z, yaw, len(self.meshes) - 1, STILL)

    def coin(self, kind, x, y, z, drop=True):
        if drop:
            h = self.ground.at(x, y, z)[0]
            if abs(y - h) <= 500 or kind == COIN and h > -10000 and y - h < 1000:
                y = h
        self.mark(self.add(kind, 0, x, y, z), x, y, z, 32, 0, 64, kind)

    def warp_to(self, node):
        """a place among the destinations, or None"""
        w = self.warps.get(node)
        if not w:
            return None
        _, level, area, to, _ = w
        i = area_index(self.M, level, area)
        if i is None:
            return None
        there = ALL[placed.AREAS[i]]
        o = [o for o in there.objs if 'Warp' in o['bhv'] and isinstance(o['param'], int) and o['param'] >> 16 & 255 == to and (o['x'], o['y'], o['z']) != (0, 0, 0)]
        o = next((q for q in o if q['bhv'] == 'bhvDoorWarp'), o[0] if o else None)
        if not o:
            return None
        x, y, z, yaw, kind = o['x'], o['y'], o['z'], o['yaw'], 0
        if o['bhv'] == 'bhvDoorWarp':       # the door itself: which side he comes out at depends on how he opened the other (init_door_warp)
            kind = 11
        elif o['bhv'] in ('bhvWarpPipe', 'bhvWarp'):
            kind = 1 if o['bhv'] == 'bhvWarpPipe' else 0
            if kind:                        # out of the pipe, to its front
                y += 260
        elif o['bhv'] == 'bhvLaunchStarCollectWarp':     # thrown out of the hole
            kind = 4
        elif 'Air' in o['bhv'] or 'Painting' in o['bhv'] or 'Launch' in o['bhv'] or 'Flying' in o['bhv']:
            kind = 2
        elif 'Swimming' in o['bhv']:
            kind = 3
        return self.to_place((i, kind, int(round(x)), int(round(y)), int(round(z)), yaw & 65535))

    def to_place(self, d):
        if d not in self.dest:
            self.dest.append(d)
        return self.dest.index(d)

    def star_of(self, b):
        """the row of the star it leaves"""
        self.left_star(b)
        return max([i for i, q in enumerate(self.rows) if q[0] == BOSSSTAR and any(e[0] == b and tuple(e[2:]) == tuple(q[2:5]) for e in LEFT.get(self.name, []))] + [-1])

    def build(self):
        d = self.M.d
        ground = self.ground
        self.left_star('Slide'); acts = 63
        for o in self.objs:
            b, x, y, z, yaw, par = o['bhv'][3:], o['x'], o['y'], o['z'], o['yaw'], o['param'] if isinstance(o['param'], int) else 0
            b1, b2, hi = par >> 24 & 255, par >> 16 & 255, par >> 16 & 65535
            for i in range(len(self.acts), len(self.rows)):         # what the last one has put there
                self.acts.append(acts)
            acts = o['acts'] if o['acts'] & 31 != 31 else 63
            if b == 'KingBobomb':
                acts = 63               # until his star is taken: game/objects.c
            floor = ground.at(x, y + 200, z)
            if b in ('YellowCoin', 'OneCoin'):
                self.coin(COIN, x, y, z)
            elif b == 'RedCoin':
                self.coin(RED, x, y, z, False)
            elif b == 'HiddenBlueCoin':
                self.coin(BLUE, x, y, z, False)
            elif b == 'CoinFormation':
                shape, flying = b2 & 7, b2 & 16
                pts = {0: [(0, 0, 160 * (i - 2)) for i in range(5)], 1: [(0, 128 * i, 0) for i in range(5)],
                       2: [(sins(i << 13) * 300, 0, coss(i << 13) * 300) for i in range(8)], 3: [(coss(i << 13) * 200, sins(i << 13) * 200 + 200, 0) for i in range(8)],
                       4: [(0, 0, -150), (0, 0, -50), (0, 0, 50), (0, 0, 150), (-50, 0, 100), (-100, 0, 50), (50, 0, 100), (100, 0, 50)]}[min(shape, 4)]
                for px, py, pz in pts:
                    X, Z = x + px * coss(yaw) + pz * sins(yaw), z + pz * coss(yaw) - px * sins(yaw)
                    if not flying:
                        h = ground.at(X, y + 300, Z)[0]
                        if abs(h - y) > 250:
                            continue
                        self.coin(COIN, X, h, Z, False)
                    else:
                        self.coin(COIN, X, y + py, Z, False)
            elif b == 'Star':
                self.mark(self.add(STAR, b1, x, y, z), x, y, z, 50, -50, 50, STAR)
            elif b in ('HiddenRedCoinStar', 'BowserCourseRedCoinStar', 'HiddenStar'):
                k = SECRETSTAR if b == 'HiddenStar' else REDSTAR
                # yaw: how high the pale star lies that shows where it will be (bhvRedCoinStarMarker), 0: none
                self.mark(self.add(k, b1, x, y, z, int(ground.at(x, y + 78, z)[0]) + 60 if k == REDSTAR and self.name[:3] != 'jrb' else 0), x, y, z, 50, -50, 50, STAR)
            elif b == 'HiddenStarTrigger':
                self.add(SECRET, 0, x, y, z)
            elif b == 'BlueCoinSwitch':
                q = dict(o, geo=('geo', 'blue_coin_switch_geo'))     # 20 lower each step: 78, 58, 38, 18
                self.groups += 1
                self.scenery(q, scale=3.0, group=self.groups)
                m = [self.mesh(q, 'blue_coin_switch_seg8_collision_08000E98', (3, h / 26, 3), draw=h < 78) for h in (78, 58, 38, 18)]
                assert m == list(range(m[0], m[0] + 4))
                self.add(SWITCH, self.groups, x, y, z, yaw, m[0], PRESS)
            elif b == 'Tree':
                kind = {'bubbly': 0, 'spiky_': 1, 'snow_t': 2, 'palm_t': 3}.get(o['geo'][1][:6] if o['geo'] else '', 1)
                self.mark(self.add(TREE, kind, x, y, z), x, y, z, (180, 128, 128, 200)[kind], 0, (640, 512, 512, 620)[kind], TREE)
            elif b in ('PoleGrabbing', 'GiantPole', 'DDDPole'):
                h = {'PoleGrabbing': b2 * 10 or 1500, 'GiantPole': 2100, 'DDDPole': 800}[b]
                if b != 'PoleGrabbing':
                    self.post(x, y, y + h, z, 14 if b == 'GiantPole' else 25, (.75, .68, .5))
                self.add(POLE, min(h // 10, 255), x, y, z)
            elif b == 'MessagePanel':
                y = floor[0] if floor[0] > -10000 else y
                self.mark(self.add(SIGNPOST, 20, x, y, z, yaw, self.mesh(o, 'wooden_signpost_seg3_collision_0302DD80', draw=False), STILL, a=b2), x, y, z, 50, 0, 105, SIGNPOST)       # tools/cutouts.py: picture 4 + 20; a: what it says: tools/dialogs.py
            elif b == 'WoodenPost':
                h = floor[0] if floor[0] > -10000 else y
                self.scenery(dict(o, y=h), 900, .5)
            elif b == 'ChainChomp':
                h = ground.at(x, y + 200, z)[0]
                post = dict(o, y=h, geo=('geo', 'wooden_post_geo'))
                self.add(PLATFORM, 1, x, h, z, yaw, self.mesh(post, 'poundable_pole_collision_06002490', (.5, .5, .5), tolerance=.3), STILL)
                self.chomps = getattr(self, 'chomps', []) + [self.add(CHOMP, 0, x, h, z, yaw, a=len(self.rows) - 1, b=-1)]
            elif b == 'KingBobomb':         # and his star, which comes when he is beaten
                self.mark(self.add(BOSSSTAR, b1, 2000, 4500, -4500), 2000, 4500, -4500, 50, -50, 50, STAR)
                self.add(KING, 0, x, ground.at(x, y + 200, z)[0], z, yaw, a=len(self.rows) - 1)
            elif b == 'ChainChompGate':
                self.gate = self.bars(o, 512, lambda q: 640, 8, 16, (.52, .49, .49))
            elif b == 'OpenableGrill':
                if b2:
                    self.leaves(o, 410, lambda q: 717, 75, 'hmc_seg7_collision_0702B65C', (.55, .2, .16))
                else:
                    self.leaves(o, 320, lambda q: 384 + 2 * min(128, 320 - abs(q)), 40, 'bob_seg7_collision_gate', (.52, .49, .49))
            elif b == 'FloorSwitchGrills':
                self.press(PURPLE, o, 'purple_switch_seg8_collision_0800C7A8', y, 1.5, (1.067, .633, .2), b=0)
            elif b in ('BobombBuddy', 'BobombBuddyOpensCannon'):
                h = ground.at(x, y + 200, z)[0]
                if h > -10000:
                    self.mark(self.add(SIGNPOST, 30, x, h, z, yaw, a=-1 if b != 'BobombBuddy' else b2), x, h, z, 50, 0, 122, SIGNPOST)       # tools/cutouts.py: picture 4 + 30; a -1: he opens the cannon
            elif b in ('CannonClosed', 'Cannon', 'WaterBombCannon'):       # a: the row of its lid; the group: the cannon, which is there when that is open
                lid, g = -1, 0
                if b == 'CannonClosed':
                    lid = len(self.rows)
                    self.prop(dict(o, y=y + 4), 10)
                if b != 'WaterBombCannon' or acts != 63:      # not seen while he is in it, or in other acts
                    self.groups += 1
                    g = self.groups
                shoots = b == 'WaterBombCannon' and b2 == 0        # its barrel moves: game/talk.inc, gun
                for name in ('cannon_base_geo', 'cannon_barrel_geo')[:1 if shoots else 2]:
                    self.scenery(dict(o, y=y - 340 * (b != 'WaterBombCannon'), yaw=yaw if b == 'WaterBombCannon' else b2 << 8, geo=('geo', name)), group=g, lean=0x1C00 if b == 'WaterBombCannon' and 'barrel' in name else 0)        # it rests at the bottom of its hole
                cannon = self.add(CANNON, g, x, y, z, yaw, a=-2 if shoots else lid, b=-1 if b == 'WaterBombCannon' else b2)
                if shoots:
                    self.add(PLATFORM, 1, x, y, z, yaw, self.mesh(o, geo=('geo', 'cannon_barrel_geo'), stand=False), CANNONS, cannon, 1)
                if b != 'WaterBombCannon':          # what comes up out of it: only then. b: 0 the base, 1 the barrel; 2: the lid, that slides away
                    for k, name in enumerate(('cannon_base_geo', 'cannon_barrel_geo')):
                        self.add(PLATFORM, k, x, y, z, b2 << 8, self.mesh(o, geo=('geo', name), stand=False), CANNONS, cannon, k)
                    if lid >= 0:
                        self.add(PLATFORM, 2, x, y + 4, z, yaw, self.mesh(o, stand=False), CANNONS, cannon, 2)
            elif b == 'KoopaRaceEndpoint':
                h = ground.at(x, y + 200, z)[0]
                self.scenery(dict(o, y=h, geo=('geo', 'koopa_flag_geo')), double=True)
                self.add(POLE, 70, x, h, z)
                self.add(GOAL, 0, x, h, z)
            elif b == 'SunkenShipPart':
                pass                    # nobody sees it: bhv_sunken_ship_part_loop hides it
            elif b in PROPS:
                n = len(self.tris)
                self.prop(o, PROPS[b] or 100 * (acts != 63), b2)
                if b == 'ShipPart3':        # it rocks: tools/pack.py says which corners these are
                    self.ship.update(tuple(int(round(k)) for k in v['pos']) for t in self.tris[n:] for v in t['v'])
                if b == 'InSunkenShip3':
                    self.rows[-1] = tuple(PLATFORM if i == 0 else HULL if i == 7 else v for i, v in enumerate(self.rows[-1]))
                if b == 'UkikiCage':
                    self.left_star(b)
            elif b == 'SignOnWall':
                self.add(SIGNPOST, 0, x, y, z, yaw, a=b2)
            elif b == 'PenguinRaceFinishLine' or b == 'PenguinRaceShortcutCheck':
                self.add(GOAL, 1 if b[11] == 'F' else 2, x, y, z)
            elif b == 'PlaysMusicTrackWhenTouched':
                self.add(TRIGGER, 2, x, y, z)
            elif b == 'CCMTouchedStarSpawn':
                self.add(TRIGGER, 3, x, y, z, a=self.add(BOSSSTAR, 0, 2500, -4350, 5750))
            elif b == 'ExitPodiumWarp' and self.warp_to(b2) is not None:
                self.scenery(dict(o, y=floor[0]))
                self.add(SOLID, 0, x, floor[0], z, yaw, self.mesh(o, 'ttm_seg7_collision_podium_warp', draw=False), STILL, 300)
                self.add(WARP, 0, x, floor[0] + 60, z, yaw, a=self.warp_to(b2), b=120)
            elif b == 'InitializeChangingWaterLevel':
                self.add(DRAIN_, 1, x, y, z)
            elif b in ('WaterfallSoundLoop', 'VolcanoSoundLoop', 'SandSoundLoop', 'BirdsSoundLoop', 'AmbientSounds'):
                self.add(NOISE, dict(W=0, V=1, S=2, B=3, A=4)[b[0]], x, y, z, a=b2)
            elif b == 'StaticObject':
                pass                    # tools/import_world.py has them
            elif b == 'MontyMoleHole':
                h = ground.at(x, y + 200, z)[0]
                self.scenery(dict(o, y=h + 3), scale=1.5, double=True)
                self.add(MOLEHOLE, 0, x, h, z)
            elif b == 'Flame':
                self.mark(self.add(FLAME, PICTURE['BLUE_FLAME' if 'BLUE' in str(o['model']) else 'FLAME'] - 4, x, y, z), x, y, z, 60, -175, 175, FLAME)
            elif b == 'WaterLevelDiamond':
                self.mark(self.add(DIAMOND, PICTURE['DIAMOND'] - 4, x, y, z), x, y, z, 70, 0, 200, DIAMOND)
            elif b == 'ToadMessage':
                self.mark(self.add(TOAD, PICTURE['TOAD'] - 4, x, y, z, yaw, a=b1, b=self.add(BOSSSTAR, 0, x, y + 160, z) if b1 in (82, 76, 83) else -1), x, y, z, 50, 0, 130, TOAD)
            elif b == 'BowserBomb':
                self.mark(self.add(MINE, PICTURE['MINE'] - 4, x, y, z), x, y, z, 160, -176, 180, MINE)
            elif b == 'ClamShell':
                h = ground.at(x, y + 200, z)[0]
                self.mark(self.add(CLAM, PICTURE['CLAM'] - 4, x, h, z, yaw), x, h, z, 120, 10, 130, CLAM)
            elif b == 'SeaweedBundle':
                y = ground.at(x, y + 200, z)[0]
                self.mark(self.add(SEAWEED, PICTURE['SEAWEED'] - 4, x, y, z), x, y, z, 150, 0, 300, SEAWEED)
            elif b == 'KoopaShellUnderwater':
                self.mark(self.add(SHELL, PICTURE['SHELL'] - 4, x, y, z), x, y, z, 60, 0, 80, SHELL)
            elif b in CHESTS:
                star = self.left_star(b)
                for k, (px, py, pz, w) in enumerate(CHESTS[b]):
                    q = dict(o, x=px, y=py, z=pz, yaw=w & 0xFFFF, geo=('geo', 'treasure_chest_base_geo'))
                    self.scenery(q)
                    self.add(CHEST, 0, px, py, pz, w, a=k + 1, b=star)
                    self.add(PLATFORM, 0, int(round(px - 77 * sins(w & 0xFFFF))), py + 102, int(round(pz - 77 * coss(w & 0xFFFF))), w, self.mesh(q, geo=('geo', 'treasure_chest_lid_geo'), stand=False), LID, k + 1)
            elif b == 'CastleFlagWaving':
                self.scenery(o, double=True)
            elif b in ('BreakableBox', 'HiddenObject'):     # a: the coins in it, b: it is there only for a while
                s = 1.5 if b == 'BreakableBox' and b2 == 3 else 1.0
                self.groups += 1
                self.scenery(o, scale=s, want=lambda n, p: n[1] > -.5, group=self.groups)
                self.add(BOX, self.groups, x, y, z, yaw, self.mesh(o, 'breakable_box_seg8_collision_08012D70', (s, s, s), draw=False), STILL, {1: 3, 2: 5}.get(b2, 0) if b == 'BreakableBox' else -(b2 == 1), int(b == 'HiddenObject'))
            elif b in ('FloorSwitchHiddenObjects', 'FloorSwitchAnimatesObject'):
                self.press(PURPLE, o, 'purple_switch_seg8_collision_0800C7A8', y, 1.5, (1.067, .633, .2), b=1 if b == 'FloorSwitchAnimatesObject' else 2)
            elif b == 'CapSwitch':
                base = dict(o, geo=('dl', 'cap_switch_base_seg5_dl_05003120', 'LAYER_OPAQUE'))
                self.scenery(base, scale=.5)
                self.add(SOLID, 0, x, y, z, yaw, self.mesh(base, 'capswitch_collision_05003448', (.5, .5, .5), draw=False), STILL, 150)
                self.press(CAPSWITCH, o, 'capswitch_collision_050033D0', y + 71, .5, (.4, .3, .2, .1), a=b2, case=b2)
            elif b == 'ExclamationBox':     # a: what is in it, b: the row of its star
                star = -1
                if b2 in (8, 10, 11, 12, 13, 14):
                    star = self.add(BOSSSTAR, {8: 0, 10: 1, 11: 2, 12: 3, 13: 4, 14: 5}[b2], x, y + HIGHER, z)
                    self.mark(star, x, y + HIGHER, z, 50, -50, 50, STAR)
                self.mark(self.add(XBOX, 51 - 4 + min(b2, 3), x, y, z, yaw, self.mesh(o, 'exclamation_box_outline_seg8_collision_08025F78', (2, 2, 2), draw=False), STILL, b2, star), x, y, z, 60, 0, 110, XBOX)
            elif b in ('1Up', 'Hidden1Up'):      # a: how many places he must have been at before
                i = self.add(ONEUP, 55 - 4, x, y, z, a=b2 if b == 'Hidden1Up' else 0, b=b2 if b == '1Up' else 0)     # b: only once he has that key of Bowser's
                self.mark(i, x, y, z, 40, 0, 80, ONEUP)
                if b == 'Hidden1Up':
                    self.hidden = getattr(self, 'hidden', []) + [i]
            elif b == 'Hidden1UpTrigger':
                self.add(TRIGGER, 0, x, y, z, a=-1)
            elif b == 'RecoveryHeart':
                self.mark(self.add(HEART, 56 - 4, x, y, z), x, y, z, 50, -50, 50, HEART)
            elif b in ('Door', 'DoorWarp', 'StarDoor'):
                star = b == 'StarDoor'
                dx = 0 if star else -75             # what their animation adds to the layout's -300: x * .25
                self.groups += 1
                self.scenery(o, 12000, group=self.groups, want=lambda n, p: n[2] > .9, thin=True, dx=dx)     # one side for both
                m = self.mesh(o, 'inside_castle_seg7_collision_star_door' if star else 'door_seg3_collision_0301CE78', least=12000, tolerance=.3, thin=True, dx=dx)
                rooms = [ground.at(x + k * sins(yaw), y + 60, z + k * coss(yaw))[1] for k in (0, 200, -200)]
                bits = 0
                for r in rooms:
                    bits |= self.seen[r] if r < len(self.seen) else 0
                to = self.warp_to(b2) if b == 'DoorWarp' else None
                if b == 'DoorWarp' and to is None:
                    self.left['DoorWarp that leads nowhere in the game'] = self.left.get('DoorWarp that leads nowhere in the game', 0) + 1
                self.add(STARDOOR if star else WARPDOOR if to is not None else DOOR, self.groups, x, y, z, yaw, m, rooms[0], to if to is not None else 0, b1)       # b: the stars it wants; a warp door: 1 the second key, 2 the first
                self.doorbits = getattr(self, 'doorbits', {})
                self.doorbits[self.groups] = bits & 0xFFFFFFFF
            elif b in ('Warp', 'WarpPipe', 'FadingWarp'):
                if b == 'WarpPipe':
                    self.scenery(o, 700)
                    self.add(SOLID, 0, x, y, z, yaw, self.mesh(o, 'warp_pipe_seg3_collision_03009AC8', draw=False), STILL)
                to = self.warp_to(b2)
                if to is None:
                    self.left[b + ' that leads nowhere in the game'] = self.left.get(b + ' that leads nowhere in the game', 0) + 1
                    continue
                radius = {'WarpPipe': 70, 'FadingWarp': 85}.get(b) or (b1 * 10 if 0 < b1 < 255 else 10000 if b1 else 50)
                self.add(FADE if b == 'FadingWarp' else WARP, 0, x, y + (205 if b == 'WarpPipe' else 0), z, yaw, a=to, b=radius)
            elif b == 'Goomba' or b == 'GoombaTripletSpawner':
                size = b2 & 3
                pts = [(0, 0)] if b == 'Goomba' else [(500 * coss(k * 65536 // ((b2 >> 2 & 63) + 3)), 500 * sins(k * 65536 // ((b2 >> 2 & 63) + 3))) for k in range((b2 >> 2 & 63) + 3)]
                for px, pz in pts:
                    h = ground.at(x + px, y + 200, z + pz)[0]
                    if h > -10000 and abs(h - y) < 600:
                        self.add(GOOMBA, min(size, 2), x + px, h, z + pz, yaw)
            elif b == 'Bobomb':
                h = ground.at(x, y + 200, z)[0]
                if h > -10000:
                    self.add(BOBOMB, b2 & 1, x, h, z, yaw)
            elif self.foe(o, b, b1, b2, hi):
                pass
            elif self.person(o, b, b1, b2, hi):
                pass
            elif not self.platform(o, b, b1, b2, hi, ground):
                self.left_star(b)
                self.left[b] = self.left.get(b, 0) + 1
        self.acts += [acts] * (len(self.rows) - len(self.acts))
        for i in getattr(self, 'chomps', []):
            self.rows[i][9] = self.gate
        lost = [r for r in self.rows if r[0] == MOLE and r[2:5] == [0, 0, 0]]
        for r, (px, py, pz) in zip(lost, ((-2250, -1023, -2200), (-2000, -2559, -2800))):     # they find a hole near him, wherever they are; here only what is near counts
            r[2:5] = [px, py, pz]
        for r in self.rows:                 # each such place belongs to the nearest hidden mushroom
            if r[0] == TRIGGER and not r[1] and getattr(self, 'hidden', []):
                r[8] = min(self.hidden, key=lambda i: sum((r[k] - self.rows[i][k]) ** 2 for k in (2, 3, 4)))
            if r[0] == PLATFORM and r[7] == STAIRS:
                r[9] = 1 + min((i for i, q in enumerate(self.rows) if q[0] == PURPLE), key=lambda i: sum((r[k] - self.rows[i][k]) ** 2 for k in (2, 3, 4)))
            if r[0] == BOX and r[9]:        # and such a box to the nearest switch: 1 + its row. a -1: nobody breaks it
                r[9] = 1 + min((i for i, q in enumerate(self.rows) if q[0] == PURPLE), key=lambda i: sum((r[k] - self.rows[i][k]) ** 2 for k in (2, 3, 4)))
        if self.name == 'castle_grounds':       # the opening's pipe: game/ending.inc shows it
            self.add(PIPE, 0, -1328, 60, 4664, 0x8000, self.mesh(dict(geo=('geo', 'warp_pipe_geo'), model=None)))
        self.paintings()
        self.surfaces()

    def path(self, name=None, pts=None):
        """a line of places from the level's data: its number"""
        self.paths = getattr(self, 'paths', [])
        if name:
            for f in ('levels/%s/areas/%d/trajectory.inc.c' % (name.split('_seg')[0].replace('inside_castle', 'castle_inside'), k) for k in (1, 2, 3)):
                m = re.search(name + r'\[\]\s*=\s*\{(.*?)\};', placed.read(self.M.root + '/' + f), re.S)
                if m:
                    pts = [tuple(self.M.d.num(v) for v in a)[1:4] for c, a in placed.calls(m.group(1)) if c == 'TRAJECTORY_POS']
        pts = [tuple(q) for q in pts]
        if pts not in self.paths:
            self.paths.append(pts)
        return self.paths.index(pts)

    def foe(self, o, b, b1, b2, hi):
        """enemies: a row each, with what they need to know"""
        x, y, z, yaw = o['x'], o['y'], o['z'], o['yaw']
        h = self.ground.at(x, y + 200, z)[0]
        low = h if h > -10000 else y            # those that walk
        kind = dict(Spindrift=SPINDRIFT, Scuttlebug=SCUTTLE, PiranhaPlant=PIRANHA, SmallBully=BULLY, Chuckya=CHUCKYA, HeaveHo=HEAVEHO, Pokey=POKEY, Bubba=BUBBA).get(b)
        if kind:
            self.add(kind, 0, x, low, z, yaw)
        elif b == 'ScuttlebugSpawn':
            self.add(SCUTTLE, 1, x, y, z, yaw)              # it falls out of its hole
        elif b in ('Skeeter', 'Snufit', 'FireSpitter', 'Swoop', 'EnemyLakitu', 'BouncingFireball'):
            self.add(dict(Skeeter=SKEETER, Snufit=SNUFIT, FireSpitter=SPITTER, Swoop=SWOOP, EnemyLakitu=LAKITU, BouncingFireball=FIREBALL)[b], 0, x, y, z, yaw)
        elif b in ('FlyGuy', 'Flamethrower', 'MontyMole'):
            self.add(dict(FlyGuy=FLYGUY, Flamethrower=THROWER, MontyMole=MOLE)[b], b2, x, y, z, yaw)
        elif b in ('CirclingAmp', 'HomingAmp'):
            self.add(AMP, 9 if b == 'HomingAmp' else (2, 3, 4, 0)[b2 & 3], x, y, z, yaw)
        elif b in ('Boo', 'GhostHuntBoo'):
            self.add(BOO, int(b != 'Boo'), x, y, z, yaw)
        elif b == 'CourtyardBooTriplet':
            for px, pz in ((0, 50), (210, 110), (-210, 110)):
                self.add(BOO, 0, x + px, y, z + pz, yaw)
        elif b == 'Koopa' and b2 not in (2, 3):
            self.add(KOOPA, b2, x, low, z, yaw)
        elif b == 'MrBlizzard':
            self.add(BLIZZARD, b2 & 3, x, low, z, yaw)
        elif b in ('MrI', 'FirePiranhaPlant'):  # b: the star's row
            large = int(b2 != 0)
            star = self.star_of(b) if large else -1
            self.add(MRI if b == 'MrI' else FIREPLANT, large, x, y if b == 'MrI' else low, z, yaw, b=star)
        elif b in ('BigBully', 'BigChillBully', 'BigBullyWithMinions'):         # game/bosses.inc from here on; b: the star's row
            k = dict(BigBully=1, BigChillBully=2, BigBullyWithMinions=3)[b]
            star = self.star_of(b)
            if k == 3:
                for px, pz in ((4454, -5426), (3840, -6041), (3226, -5426)):
                    self.add(BULLY, 4, px, 307, pz, 0)
            self.add(BULLY, k, x, y if k == 3 else low, z, yaw, b=star)
            if k == 1:
                self.platform(dict(o, x=0, y=154, z=-5631), 'LLLTumblingBridge', 0, 0, 0)
        elif b in ('GhostHuntBigBoo', 'BalconyBigBoo'):
            self.add(BIGBOO, 2 * (b[0] == 'B'), x, y, z, yaw, b=self.star_of(b))
        elif b == 'MerryGoRoundBooManager':     # a: how many must be gone before it comes
            star = self.star_of(b)
            for k in (0, 0, 1, 2, 3):
                self.add(BOO, 3, x, y, z, yaw, a=k)
            self.add(BIGBOO, 1, x, y, z, yaw, b=star)
        elif b == 'BooWithCage':
            to = self.warp_to(b2)
            self.add(BIGBOO, 3, x, y, z, yaw, a=-1 if to is None else to)
        elif b == 'BooInCastle':
            self.add(BIGBOO, 4, x, y, z, yaw)
        elif b == 'WigglerHead':
            self.add(WIGGLER, 0, x, low, z, yaw, b=self.star_of(b))
        elif b == 'EyerokBoss':
            star = self.star_of(b)
            for k in (0, 1):
                self.add(EYEROK, k, x + 500 - 1000 * k, y, z + 300, 0, b=star)
            for k in (0, 1):                    # what he can stand on: the fist, the open hand, 1.5 times as in the original
                m, n = (self.mesh(o, 'ssl_seg7_collision_0702' + c, (1.5, 1.5, 1.5), draw=False) for c in ('8274', '82F8'))
                assert n == m + 1
                self.add(PLATFORM, k, x + 500 - 1000 * k, y, z + 300, 0, m, HANDBOX, 1000)
        elif b == 'Bowser':                     # a: where he goes when he has the key
            to = self.warp_to(0xF0)
            if to is None:
                to = self.to_place((area_index(self.M, 'LEVEL_CASTLE_GROUNDS', 1), 2, 0, 900, -1710, 0x8000))
            self.add(BOWSER, int(self.lev[-1]) - 1, x, 1229 if self.lev[-1] == '2' else low, z, yaw, a=to)     # the second stands on a platform that tilts
        elif b == 'WhompKingBoss':
            m = self.mesh(o, 'whomp_seg6_collision_06020A0C', (2, 2, 2), draw=False)
            self.lying(m, lambda q: (q[0], -q[2], q[1]))
            self.add(PLATFORM, 1 | self.whomp() << 1, x, y, z, yaw, m, WHOMP, 1000, self.star_of(b))
        elif b == 'WaterBombSpawner':
            self.add(BOMBER, hi, x, y, z)
        elif b in ('BoBBowlingBallSpawner', 'TTMBowlingBallSpawner', 'THIBowlingBallSpawner'):
            line = ('bob_seg7_metal_ball_path0', 'ttm_seg7_trajectory_070170A0', 'bob_seg7_metal_ball_path1', None, None)[b2]
            line = self.path(line) if line else self.path(pts=[(-4786, 101, -2166), (-5000, 81, -2753), (-5040, 33, -3846), (-4966, 38, -4966), (-4013, -259, -4893), (-2573, -1019, -4780), (-1053, -1399, -4806), (760, -1637, -4833), (2866, -2047, -4886), (3386, -6546, -4833)] if b2 == 3 else
                                                              [(-1476, 29, -680), (-1492, 14, -1072), (-1500, 3, -1331), (-1374, -17, -1527), (-1178, -83, -1496), (-292, -424, -1425), (250, -491, -1433), (862, -613, -1449), (1058, -1960, -1449)])
            self.add(BALL, b2, x, y, z, a=(20, 10, 20, 25, 10)[b2], b=line)
        elif b == 'PitBowlingBall':
            self.add(BALL, 9, x, y, z, a=28, b=-1)
        elif b in ('JumpingBox', 'BreakableBoxSmall'):
            self.add(CRATE, int(b == 'JumpingBox'), x, low, z, yaw)
        else:
            return False
        return True

    def person(self, o, b, b1, b2, hi):
        """the characters, and what else goes about: game/people.inc"""
        x, y, z, yaw = o['x'], o['y'], o['z'], o['yaw']
        h = self.ground.at(x, y + 200, z)[0]
        low = h if h > -10000 else y
        plain = dict(Hoot=(HOOT, 0, 0), Yoshi=(YOSHI, 0, 1), SushiShark=(SUSHI, 0, 0), ManyBlueFishSpawner=(SCHOOL, 0, 0), FewBlueFishSpawner=(SCHOOL, 1, 0), FishGroup=(WHIRL, 2, 0), TankFishGroup=(SCHOOL, 4, 0),
                     FishSpawner=(SCHOOL, b2 & 3, 0), Butterfly=(BUTTERFLY, 0, 0), TripletButterfly=(BUTTERFLY, 1 | b2 & 4, 1), Bird=(BIRDS, 0, 0), Tweester=(TWEESTER, b2, 1), Whirlpool=(WHIRL, 0, 0), JetStream=(WHIRL, 1, 0),
                     Cloud=(WINDY, 0, 0), SLSnowmanWind=(WINDY, 1, 0), FlyingBookend=(BOOKEND, 0, 0), BookendSpawn=(BOOKEND, 1, 0), HauntedBookshelfManager=(BOOKMAN, 0, 0), HauntedChair=(CHAIR, b2, 1), MadPiano=(PIANO, 0, 1),
                     BulletBill=(BULLET, 0, 0), MoneybagHidden=(MONEYBAG, 0, 1), BigBoulderGenerator=(BOULDER, 0, 0), MovingBlueCoin=(SLIDER, 1, 0), SLWalkingPenguin=(PENGUIN, 4, 1), SmallPenguin=(PENGUIN, int(b2 != 0), 1))
        plain['1UpSliding'] = (SLIDER, 0, 0); plain['Hidden1UpInPoleSpawner'] = (SLIDER, 4, 0)
        if b in plain:
            k, size, down = plain[b]
            self.add(k, size, x, low if down else y, z, yaw, self.mesh(o, geo=('geo', 'hmc_geo_000548'), scale=(1.5, 1.5, 1.5), stand=False) if k == BOULDER else 255)
        elif b == 'ChirpChirp':
            for k in range(3):
                self.add(BUB, 0, x + 100 * k - 100, y, z + 150 * (k & 1), yaw)
        elif b == 'TuxiesMother':
            self.add(PENGUIN, 2, x, low, z, yaw, b=self.star_of(b))
        elif b == 'RacingPenguin':
            self.add(PENGUIN, 3, x, low, z, yaw, a=self.path('ccm_seg7_trajectory_penguin_race'), b=self.star_of(b))
        elif b == 'Koopa':                      # the others: foe()
            self.add(KRACER, b2 - 2, x, low, z, yaw, a=self.path(('bob', 'thi')[b2 - 2] + '_seg7_trajectory_koopa'), b=self.star_of(b))
        elif b == 'Mips':                       # his two stars have no place until he gives them
            star = [self.add(BOSSSTAR, k, x, y, z) for k in (3, 4)][0]
            self.add(MIPS, 0, x, low, z, yaw, a=[self.path('inside_castle_seg7_trajectory_mips_%d' % k) for k in range(10)][0], b=star)
        elif b == 'Ukiki':
            path = [(1011, 2306, -285), (1151, 2304, -510), (1723, 1861, -964), (2082, 1775, -1128), (2489, 1717, -1141), (2662, 1694, -1140), (2902, 1536, -947), (2946, 1536, -467), (2924, 1536, 72), (2908, 1536, 536), (2886, 1536, 783)]
            self.add(UKIKI, b2, x, low, z, yaw, a=0 if b2 else self.path(pts=path), b=-1 if b2 else self.star_of('UkikiCage'))
        elif b == 'Klepto':
            self.add(KLEPTO, b2, x, y, z, yaw, b=self.star_of(b) if b2 else -1)
        elif b == 'MantaRay':
            path = [(-4500, -1380, -40), (-4120, -2240, 740), (-3280, -3080, 1040), (-2240, -3320, 720), (-1840, -3140, -280), (-2320, -2480, -1100), (-3220, -1600, -1360), (-4180, -1020, -1040), (-4500, -1380, -40)]
            self.add(MANTA, 0, x, y, z, yaw, self.ring(), a=self.path(pts=path), b=self.star_of(b))
        elif b == 'JetStreamRingSpawner':
            self.add(JETRING, 0, x, y, z, yaw, self.ring(), b=self.star_of(b))
        elif b == 'Unagi':
            self.add(UNAGI, b2, x, y, z, yaw, a=self.path('jrb_seg7_trajectory_unagi_%d' % (2 if b2 == 1 else 1)), b=self.star_of(b) if b2 == 1 else -1)
        elif b == 'SnowmansBottom':
            self.add(SNOWBALL, 0, x, low, z, yaw, a=self.path('ccm_seg7_trajectory_snowman'))
        elif b == 'SnowmansHead':
            self.add(SNOWHEAD, 0, x, y, z, yaw, b=self.star_of(b))
        elif b == 'CameraLakitu' and b2:
            self.add(CAMLAKITU, 0, x, y, z, yaw)
        elif b == 'Dorrie':                     # its body, and its head when that is down; the looks: a picture
            up, down = (self.mesh(o, 'dorrie_seg6_collision_0600' + k, draw=False) for k in ('F644', 'FBB8'))
            assert down == up + 1
            self.dorrie(o)
            self.add(PLATFORM, 0, x + 2000, y, z, yaw, up, DORRIE)
        else:
            return False
        return True

    def dorrie(self, o):
        """the next five meshes: her body and tail; her fins, once as they are at the beginning of her stroke, once as in its middle; her neck and her head, from where they turn: game/moves.inc, dorrie_drawn"""
        import cutouts
        import numpy as np
        start, middle = (cutouts.corners(self.M, ('geo', 'dorrie_geo'), cutouts.animation(self.M.root, 'dorrie', '0600E9BC', k), lev=self.lev) for k in (0, 30))
        assert len(start) == 314

        def part(name, poses, ranges, at=None):
            at = np.zeros(3) if at is None else start[at]['m'][:3, 3]
            tris = [dict(poses[i], v=[dict(v, pos=[float(x) for x in p[:3] - at]) for v, p in zip(poses[i]['v'], poses[i]['p'])]) for r in ranges for i in range(*r)]
            m = dict(key=('dorrie', name), faces=[], tris=[], still=True)
            for p, c, double, n in self.M.flat(tris, least=60, tolerance=.12, skins='-finish' in sys.argv):
                m['faces'].append((p, c, double, n))
            self.meshes.append(m)
            return m
        part('body', start, [(0, 50), (220, 266)])
        fins = part('fins', start, [(266, 314)])
        to = {}
        for a, b in zip(start[266:], middle[266:]):
            for p, q in zip(a['p'], b['p']):
                to.setdefault(tuple(int(round(float(x))) for x in p[:3]), tuple(int(round(float(x))) for x in q[:3]))
        self.meshes.append(dict(key=('dorrie', 'stroke'), faces=[([to[q] for q in p], c, d, n) for p, c, d, n in fins['faces']], tris=[], still=True, order=fins))
        part('neck', start, [(50, 120)], 50)
        part('head', start, [(120, 220)], 120)

    def ring(self):
        """a ring of water, eight times as large: seen through, and the next number not. game/people.inc, ring_drawn"""
        if any(m['key'] == ('ring', 1) for m in self.meshes):
            return next(i for i, m in enumerate(self.meshes) if m['key'] == ('ring', 1))
        import cutouts
        tris = [dict(t, v=[dict(v, pos=[8 * float(x) for x in p[:3]]) for v, p in zip(t['v'], t['p'])]) for t in cutouts.corners(self.M, ('geo', 'water_ring_geo'), lev=self.lev)]
        faces = [(p, c, double, n) for p, c, double, n in self.M.flat(tris, tolerance=.12)]
        for clear in (1, 0):
            self.meshes.append(dict(key=('ring', clear), faces=list(faces), tris=[], still=True, clear=clear))
        return len(self.meshes) - 2

    def whomp(self):
        """as large as the king, from the middle of its foot: as it walks, its arms on their way up, and up. game/moves.inc, whomp_drawn"""
        for i, m in enumerate(self.meshes):
            if m['key'] == ('whomp', 0):
                return i
        import cutouts
        import numpy as np

        def pose(name, k):
            return cutouts.corners(self.M, ('geo', 'whomp_geo'), cutouts.animation(self.M.root, 'whomp', name, k), lev=self.lev)

        def unit(m):
            return m[:3, :3] / np.cbrt(np.linalg.det(m[:3, :3]))
        stands = unit(pose('060202DC', 0)[0]['m'])
        for k in (0, 8, 14):
            tris = pose('060202DC', k)
            r, at = stands @ unit(tris[0]['m']).T, tris[0]['m'][:3, 3]
            tris = [dict(t, v=[dict(v, pos=[2 * float(x) for x in r @ (np.array(p[:3], float) - at)]) for v, p in zip(t['v'], t['p'])]) for t in tris]
            self.meshes.append(dict(key=('whomp', k), faces=[tuple(q) for q in self.M.flat(tris, tolerance=.12, skins='-finish' in sys.argv)], tris=[], still=True))
        return len(self.meshes) - 3

    def platform(self, o, b, b1, b2, hi, ground=None):
        """what moves and can be stood on"""
        x, y, z, yaw = o['x'], o['y'], o['z'], o['yaw']
        own = next((a[0] for n, a in self.M.bhv.get('bhv' + b, []) if n == 'LOAD_COLLISION_DATA'), None)
        size = 1
        for n, a in self.M.bhv.get('bhv' + b, []):      # what its script does to it before it begins
            if n == 'DROP_TO_FLOOR' and ground is not None:
                h = ground.at(x, y + 200, z)[0]
                y = h if h > -10000 else y
            elif n == 'ADD_FLOAT' and a[0] in ('oPosY', 'oPosZ'):
                y, z = y + (a[0] == 'oPosY') * self.M.d.num(a[1]), z + (a[0] == 'oPosZ') * self.M.d.num(a[1])
            elif n == 'SCALE':
                size = self.M.d.num(a[1].split('/')[-1]) / 100

        def put(move, col=None, a=0, c=0, p=0, scale=(size, size, size), at=None, w=yaw, geo=None):
            px, py, pz = at or (x, y, z)
            self.add(PLATFORM, p, px, py, pz, w, self.mesh(o, col or own, scale, geo=geo), move, a, c)
            return True
        if b in ('Thwomp', 'Thwomp2', 'Grindel'):       # a: how long it rises
            return put(THWOMP, a=b2)
        if b == 'HorizontalGrindel':
            return put(HGRINDEL)
        if b == 'SmallWhomp':                           # drawn as a picture
            m = self.mesh(o, own, draw=False)
            self.lying(m, lambda q: (q[0], -q[2], q[1]))
            self.add(PLATFORM, self.whomp() << 1, x, y, z, yaw, m, WHOMP, 200 if self.lev == 'bits' else 700)
            return True
        if b == 'SeesawPlatform':
            return put(SEESAW, SEESAWS[b2])
        if b == 'SlidingPlatform2':
            k = (hi & 0x380) >> 7
            vertical = 5 <= k <= 6
            w = yaw if vertical or not hi & 0x40 else yaw + 0x8000
            return put(SLIDE, SLIDES[k], 50 * (hi & 63), 10 if vertical else 15, (1 if not hi & 0x40 else 2) if vertical else 0, w=w)
        if b == 'PlatformOnTrack':
            kind, path = (hi >> 4) & 7, TRACKS[hi & 15]
            pts = []
            for f in ('levels/%s/areas/%d/trajectory.inc.c' % (path.split('_seg')[0], k) for k in (1, 2, 3)):
                m = re.search(path + r'\[\]\s*=\s*\{(.*?)\};', placed.read(self.M.root + '/' + f), re.S)
                if m:
                    pts = [tuple(self.M.d.num(v) for v in a) for c, a in placed.calls(m.group(1)) if c == 'TRAJECTORY_POS']
            if not pts or kind > 3:
                return False
            if kind == 0:       # the carpets are made by code: a board
                g = self.mesh(dict(o, geo=None), None, geo=('geo', 'checkerboard_platform_geo'), scale=(1, .4, 1.4))
            else:
                g = self.mesh(o, ONTRACK[kind], (1, 2 if kind == 2 else 1, 1))
            self.paths = getattr(self, 'paths', [])
            self.paths.append([p[1:4] for p in pts])
            self.add(PLATFORM, (hi >> 7) & 7 | (0, 8, 16, 0)[kind], *pts[0][1:4], yaw, g, TRACK, len(self.paths) - 1, 0)
            return True
        if b == 'OctagonalPlatformRotating':
            return put(SPIN, ('bits_seg7_collision_0701AA84', 'rr_seg7_collision_07029508')[b2 & 1], (300, -300, 600, -600)[b1 & 3])
        if b == 'RotatingPlatform':
            s = 1.5 if b2 else 1
            return put(SPIN, ('wf_seg7_collision_rotating_platform', 'wdw_seg7_collision_070186B4')[b2 & 1], ((b1 ^ 128) - 128) << 4, scale=(s, s, s))
        if b == 'MerryGoRound':
            return put(SPIN, a=0x80)
        if b in ('LLLRotatingHexagonalPlatform', 'LLLRotatingHexagonalRing'):
            return put(SPIN, a=0x100, c=int(b == 'LLLRotatingHexagonalRing'))
        if b == 'LLLRotatingBlockWithFireBars':         # c 2: two arms of flames, 3: a flamethrower
            return put(SPIN, a=-0x100, c=2)
        if b == 'RRRotatingBridgePlatform':
            return put(SPIN, a=-0x80, c=3)
        if b == 'WFRotatingWoodenPlatform':
            return put(STOPGO, a=0x100, c=126, p=60)
        if b == 'SquarishPathMoving':
            return put(SQUARE, p=b2 & 3)
        if b == 'CheckerboardElevatorGroup':
            if b2 == 0:
                b2 = 65
            k = b1 & 1
            off, s = (145, 235)[k], ((.7, 1.5, .7), (1.2, 2, 1.2))[k]
            for i in (0, 1):
                w = -off if i == 0 else off
                put(CHECKER, 'checkerboard_platform_seg8_collision_0800D710', b2, off, i, s, (x + w * sins(yaw), y + i * b2 * 10, z + w * coss(yaw)), geo=('geo', 'checkerboard_platform_geo'))
            return True
        if b in ('HMCElevatorPlatform', 'RRElevatorPlatform', 'MeshElevator'):
            low, high, flag = ELEVATORS[b2]
            if not flag:
                high = y
            return put(ELEVATOR, a=low, c=high, p=2 if flag else 1 if b[0] == 'R' else 0)
        if b == 'ArrowLift':
            return put(ARROW)
        if b in ('WDWSquareFloatingPlatform', 'WDWRectangularFloatingPlatform', 'JRBFloatingPlatform'):
            return put(FLOAT, a=64)
        if b == 'FerrisWheelAxle':
            k = b2 & 1
            put(ROLL, ('bits_seg7_collision_0701ACAC', 'bitdw_seg7_collision_0700F7F0')[k], 400)
            g = [self.M.d.value(n) for n in ('MODEL_BITS_BLUE_PLATFORM', 'MODEL_BITDW_BLUE_PLATFORM')][k]
            geo = self.models.get(g)
            for i in range(4):
                put(FERRIS, ('bits_seg7_collision_0701AC28', 'bitdw_seg7_collision_0700F898')[k], i * 0x4000, 400, geo=geo)
            return True
        if b in ('BitFSTiltingInvertedPyramid', 'LLLTiltingInvertedPyramid'):
            return put(TILT)
        if b == 'ActivatedBackAndForthPlatform':
            k = (hi & 0x300) >> 8
            return put(THERE, ('bits_seg7_collision_0701AD54', 'bitfs_seg7_collision_070157E0', 'bitfs_seg7_collision_07015124')[k], 50 * (hi & 127) - (12 if k == 2 else 0), 0, (1 if hi & 128 else 0) | (2 if k == 0 else 0))
        if b == 'BitFSSinkingPlatforms':
            return put(WAVE, a=58, c=0x100)
        if b == 'BitFSSinkingCagePlatform':
            return put(WAVE, a=300, c=0x100, p=b2)
        if b in ('LLLSinkingRectangularPlatform', 'LLLSinkingSquarePlatforms', 'LLLSinkingRockBlock'):
            return put(WAVE, a=51 if b[10] == 'R' else 58, c=0x100, p=16 if 'Rect' in b and not yaw else 0)
        if b == 'WDWExpressElevator':
            return put(DROP, a=132 * 20, c=20, p=1)
        if b == 'PyramidElevator':
            return put(DROP, a=y - 128, c=10, p=0)
        if b == 'SSLMovingPyramidWall':
            return put(UPDOWN, a=512, c=5, p=b2)
        if b == 'TTCElevator':
            return put(CLOCKWORK, a=100 * hi or 500, p=0)
        if b == 'TTCPitBlock':
            return put(CLOCKWORK, ('ttc_seg7_collision_07015754', 'ttc_seg7_collision_070157D8')[b2 & 1], p=1)
        if b == 'TTCCog':
            return put(CLOCKWORK, ('ttc_seg7_collision_07015584', 'ttc_seg7_collision_07015650')[b2 >> 1 & 1], -1 if b2 & 1 else 1, p=2)
        if b == 'TTCRotatingSolid':
            return put(CLOCKWORK, ('ttc_seg7_collision_07014F70', 'ttc_seg7_collision_07015008')[b2 & 1], 3 if b2 else 4, p=3)
        if b == 'TTCTreadmill':
            small = b2 & 1
            i = self.mesh(o, ('ttc_seg7_collision_070152B4', 'ttc_seg7_collision_070153E0')[small])
            if not any(q['key'] == ('arrows', small) for q in self.meshes):        # its surface: levels/ttc/areas/1/movtext.inc.c. The arrows are the next mesh and move: game/objects.c
                e, d, n = ((512, 549, 12), (308, 344, 7))[small]
                for (y0, z0), (y1, z1), c in (((0, e), (0, 1 - e), (.96, .72, .02)), ((-35, d), (0, e), (.8, .58, .02)), ((-86, d), (-35, d), (.62, .43, .02)), ((0, 1 - e), (-35, 2 - d), (.62, .43, .02)), ((-35, 2 - d), (-86, 2 - d), (.42, .29, .02))):
                    p = [(-229, y0, z0), (230, y0, z0), (230, y1, z1), (-229, y1, z1)]
                    self.meshes[i]['faces'].append((p, c, False, self.M.I.face_normal(p)))
                step, arrows = (2 * e - 1) / n, []
                for k in range(n - 1):
                    at = e - (k + 1) * step
                    p = [(0, 1, int(round(at - .12 * step))), (154, 1, int(round(at - .8 * step))), (-154, 1, int(round(at - .8 * step)))]
                    arrows.append((p, (.98, .98, .05), False, self.M.I.face_normal(p)))
                assert len(self.meshes) == i + 1 and arrows[0][3][1] > .9, arrows[0]
                self.meshes.append(dict(key=('arrows', small), faces=arrows, tris=[]))
            return put(CLOCKWORK, ('ttc_seg7_collision_070152B4', 'ttc_seg7_collision_070153E0')[small], p=4)
        if b == 'TTCSpinner':
            return put(CLOCKWORK, p=5)
        if b == 'SwingPlatform':
            return put(SWING, a=0x2000, c=4)
        if b == 'WFSlidingPlatform':
            return put(OUT, a=510, c=(10, 15, 20)[min(b2 - 1, 2) if b2 else 0], at=(x + 2, y, z), w=yaw - 0x4000)
        def model(name):
            return self.models.get(self.M.d.value(name)) or self.M.common.get(self.M.d.value(name))

        def piece(move, name, col, px, py, pz, w=yaw, hidden=True, **k):
            """a piece that the level shows until it moves: a group of its own"""
            g = model(name)
            self.groups += 1
            self.scenery(dict(o, x=px, y=py, z=pz, yaw=w, geo=g), group=self.groups)
            self.add(PLATFORM, self.groups, px, py, pz, w, self.mesh(dict(o, geo=g), col, geo=g, stand=bool(col)), move, k.get('a', 0), k.get('c', 0))

        def still(name, col, px, py, pz, w):
            """scenery that is not of the level"""
            q = dict(o, x=px, y=py, z=pz, yaw=w, geo=model(name))
            self.scenery(q)
            self.add(SOLID, 0, px, py, pz, w, self.mesh(q, col, draw=False), STILL, max(max(abs(v[0]), abs(v[2])) for t in self.meshes[self.mesh(q, col, draw=False)]['tris'] for v in t[0]))

        def rel(dx, dz):
            return x + dx * coss(yaw) + dz * sins(yaw), z + dz * coss(yaw) - dx * sins(yaw)

        def seen(move, a=0, c=0, p=0, scale=(1, 1, 1), at=None, w=yaw, geo=None):
            """only to look at"""
            px, py, pz = at or (x, y, z)
            self.add(PLATFORM, p, px, py, pz, w, self.mesh(o, None, scale, geo=geo, stand=False), move, a, c)
            return True
        if b == 'TTCMovingBar':
            return put(CLOCKWORK, a=10 * b2, p=6)
        if b == 'TTC2DRotator':             # the gears are only to look at
            return put(CLOCKWORK, a=0x444, p=7) if not b2 else seen(CLOCKWORK, a=0xCCC, p=7)
        if b == 'TTCPendulum':
            return put(CLOCKWORK, a=6500, p=8)
        if b == 'DecorativePendulum':       # 8 a step faster each step, from 256: 4096 wide
            return seen(PENDULUM, a=4096)
        if b in ('ClockHourHand', 'ClockMinuteHand'):
            return seen(ROLL, a=-0x20 if b[5] == 'H' else -0x180)
        if b == 'RRCruiserWing':
            return seen(WING, p=b2)
        if b == 'FallingPillar':
            piece(PILLAR, 'MODEL_JRB_FALLING_PILLAR', None, x, y, z)
            return True
        if b == 'PushableMetalBox':
            return put(PUSHBOX)
        if b == 'AnimatesOnFloorSwitchPress':       # five shapes, one after the other. a: how long they are there, b: 1 + the switch's row, when all is known
            first = len(self.meshes)
            for col, name in STAIRSHAPES[b2]:
                i = self.mesh(o, col, geo=model(name))
            assert i == first + 4
            five = self.meshes[first:first + 5]
            if any(len({q for f in m['faces'] for q in f[0]}) > SLOTS for m in five) and not all(m.get('split') for m in five):     # what all five have stands there by itself, in as many shapes as it needs
                def pieces(m):
                    of = {}

                    def root(q):
                        while of.setdefault(q, q) != q:
                            q = of[q]
                        return q
                    for f in m['faces']:
                        for q in f[0][1:]:
                            of[root(q)] = root(f[0][0])
                    out = {}
                    for f in m['faces']:
                        out.setdefault(root(f[0][0]), []).append(f)
                    return {tuple((min(q[k] for f in l for q in f[0]), max(q[k] for f in l for q in f[0])) for k in range(3)): l for l in out.values()}
                each = [pieces(m) for m in five]
                stays = [k for k in each[0] if all(k in e for e in each)]
                same = [f for k in stays for f in each[0][k]]
                for m, e in zip(five, each):
                    m['faces'], m['split'] = [f for k, l in e.items() if k not in stays for f in l], True
                part, seen = [], set()
                for f in same + [None]:
                    if f is None or len(seen | set(f[0])) > SLOTS:
                        self.meshes.append(dict(key=(five[0]['key'], 'part', len(self.meshes)), faces=part, tris=[]))
                        self.add(PLATFORM, 0, x, y, z, yaw, len(self.meshes) - 1, STILL)
                        part, seen = [], set()
                    if f:
                        part.append(f)
                        seen |= set(f[0])
            self.add(PLATFORM, 0, x, y, z, yaw, first, STAIRS, (250, 200, 200)[b2], -1)
            return True
        if b == 'ToxBox':
            return put(TOX, p=b2)
        if b == 'TiltingBowserLavaPlatform':
            piece(ARENA, 'MODEL_BOWSER_2_TILTING_ARENA', 'bowser_2_seg7_collision_tilting_platform', x, y, z, 0)
            return True
        if b in ('SmallBomp', 'LargeBomp'):
            return put(BOMP, a=30 if b[0] == 'S' else 10)
        if b in ('TumblingBridge', 'LLLTumblingBridge', 'BBHTumblingBridge'):
            k = {'T': b2, 'L': 2, 'B': 1}[b[0]]
            start, wide, name, col = ((-512, 128, 'MODEL_WF_TUMBLING_BRIDGE_PART', 'wf_seg7_collision_tumbling_bridge'), (-412, 103, 'MODEL_BBH_TUMBLING_PLATFORM_PART', 'bbh_seg7_collision_07026B1C'),
                                      (-512, 128, 'MODEL_LLL_FALLING_PLATFORM', 'lll_seg7_collision_0701D21C'), (-512, 128, 'MODEL_BITFS_TUMBLING_PLATFORM_PART', 'bitfs_seg7_collision_07015288'))[k]
            for i in range(9):
                q = start + wide * i
                px, pz = rel(q, 0) if k == 3 else rel(0, q)
                piece(TUMBLE, name, col, px, y + (450 - 150 * (i // 3 + 1) if k == 2 else 0), pz, c=int(k == 2))   # that one comes when the bully is gone
            return True
        if b == 'FallingBowserPlatform':
            c = ['4B94', '4C18', '4C9C', '4D20', '4DA4', '4E28', '4EAC', '4F30', '4FB4', '5038'][b2 - 1]
            piece(FALLS, 'MODEL_BOWSER_3_FALLING_PLATFORM_%d' % b2, 'bowser_3_seg7_collision_0700' + c, x, y, z, c=b2 - 1)
            return True
        if b == 'DonutPlatformSpawner':
            t, corners = placed.read(self.M.root + '/src/game/behaviors/donut_platform.inc.c'), []
            for q in re.findall(r'\{\s*(0x\w+),\s*(0x\w+),\s*(0x\w+)\s*\}', t):
                first = len(self.tris)
                piece(DONUT, 'MODEL_RR_DONUT_PLATFORM', 'rr_seg7_collision_donut_platform', *[(int(v, 16) ^ 0x8000) - 0x8000 for v in q])
                for c in (v for t in self.tris[first:] for v in t['v']):        # neighbours are 1 or 2 apart: they have the same corners then
                    c['pos'] = next((k for k in corners if max(abs(i - j) for i, j in zip(k, c['pos'])) <= 3), c['pos'])
                    corners.append(c['pos'])
            return True
        if b == 'KickableBoard':
            return put(BOARD)
        if b == 'LLLDrawbridgeSpawner':
            put(DRAW, 'lll_seg7_collision_drawbridge', at=(x + 640 * coss(yaw), y, z + 640 * sins(yaw)))
            return put(DRAW, 'lll_seg7_collision_drawbridge', at=(x - 640 * coss(yaw), y, z - 640 * sins(yaw)), w=yaw + 0x8000)
        if b in ('LLLRollingLog', 'TTMRollingLog'):
            return put(LOG, a=5120, c=6016, p=32, w=0x3FFF) if b[0] == 'L' else put(LOG, a=3970, c=3654, p=16, w=8810)
        if b == 'CastleFloorTrap':
            g = model('MODEL_CASTLE_BOWSER_TRAP')
            for d in (-358, 358):
                px, pz = rel(d, 0)
                put(TRAPFLOOR, 'inside_castle_seg7_collision_floor_trap', at=(px, y, pz), w=yaw + (0x8000 if d > 0 else 0), geo=g)
            return True
        if b == 'BBHTiltingTrapPlatform':
            return put(BBHTILT)
        if b == 'ControllablePlatform':     # with its four arrows
            i = self.mesh(o, own)
            k = self.mesh(o, 'hmc_seg7_collision_controllable_platform_sub', geo=model('MODEL_HMC_METAL_ARROW_PLATFORM'))
            k = self.meshes.pop()
            for down in range(5):       # as it is, and with one of them pressed 10 down
                m = self.meshes[i] if not down else dict(self.meshes[i], key=('arrows', down), faces=own_faces)
                own_faces = m['faces']
                m['faces'] = list(own_faces)
                for j, (dx, dz) in enumerate(((0, 204), (0, -204), (204, 0), (-204, 0))):
                    turn = (lambda q: (q[0], q[1], q[2])) if dz > 0 else (lambda q: (-q[0], q[1], -q[2])) if dz else (lambda q: (q[2], q[1], -q[0])) if dx > 0 else (lambda q: (-q[2], q[1], q[0]))
                    for pts, c, d, n in k['faces']:
                        if n[1] > .5:
                            m['faces'].append(([tuple(v + e for v, e in zip(turn(q), (dx, 45 if down != j + 1 else 35, dz))) for q in pts], c, d, turn(n)))
                if down:
                    self.meshes.append(m)
            self.add(PLATFORM, 0, x, y, z, yaw, i, CONTROL)
            return True
        if b == 'SquishablePlatform':
            return put(SQUISH)
        if b == 'LLLMovingOctagonalMeshPlatform':       # a: steps one way, b: where to
            return put(OCTA, a=960, c=0x4000 if not b2 else 0, p=b2)
        if b == 'LLLVolcanoFallingTrap':
            return put(VOLTRAP)
        if b == 'Spindel':
            return put(SPINDEL)
        if b == 'HauntedBookshelf':
            return put(BOOKSHELF)
        if b == 'TowerPlatformGroup':
            for i in range(8):              # four stay where they are
                w = i * 0x2000
                at = (x + 704 * sins(w), y + 100 * i, z + 704 * coss(w))
                if i == 7:
                    put(LIFT, 'wf_seg7_collision_platform', at=at, w=w, geo=model('MODEL_WF_TOWER_SQUARE_PLATORM_ELEVATOR'))
                elif i & 1:
                    put(SLIDE, 'wf_seg7_collision_platform', a=378, c=3, at=at, w=0x4000 - w, geo=model('MODEL_WF_TOWER_SQUARE_PLATORM'))
                else:
                    still('MODEL_WF_TOWER_SQUARE_PLATORM', 'wf_seg7_collision_platform', *at, w)
            return True
        if b == 'SnowMoundSpawn':
            for t in (64, 128, 192, 224, 256):
                s = 2 if t == 256 else 1
                put(MOUND, 'sl_seg7_collision_sliding_snow_mound', a=256 - t, scale=(s, s, 1), geo=model('MODEL_SL_SNOW_TRIANGLE'))
            return True
        if b == 'WDWExpressElevatorPlatform':
            self.prop(o, 0)
            return True
        if b == 'LLLFloatingWoodBridge':
            for i in (1, 2, 3):
                px, pz = rel((i - 2) * 300, 0)
                put(WOOD, 'lll_seg7_collision_wood_piece', a=i * 0x1000, at=(px, y - 100, pz), geo=model('MODEL_LLL_WOOD_BRIDGE'))
            return True
        if b == 'CoffinSpawner':
            for i, (dx, dz) in enumerate(((412, -150), (762, -150), (1112, -150), (412, 150), (762, 150), (1112, 150))):
                px, pz = rel(dx, dz)
                (lambda *q: piece(COFFIN, *q)) (*('MODEL_BBH_WOODEN_TOMB', 'bbh_seg7_collision_coffin', px, y, pz, 0x8000 if dz > 0 else 0)) if i & 1 else still('MODEL_BBH_WOODEN_TOMB', 'bbh_seg7_collision_coffin', px, y, pz, 0x8000 if dz > 0 else 0)
            return True
        if b == 'LLLBowserPuzzle':
            t = placed.read(self.M.root + '/src/game/behaviors/bowser_puzzle_piece.inc.c')
            lists = [re.sub(r'[^0-9,]', '', q).strip(',').split(',')[:26] for q in re.findall(r'sPieceActions\d+\[\] = \{(.*?)-1', t, re.S)]
            names = re.findall(r'sPieceActions(\d+)\[\]', t)
            for i, (dx, dz, l) in enumerate(re.findall(r'MODEL_LLL_BOWSER_PIECE_\d+,\s*(-?\d+),\s*(-?\d+),\s*\d,\s*sPieceActions(\d+)', t)):
                acts = [int(v) for v in lists[names.index(l)]]
                go = [(k, v) for k, v in enumerate(acts) if v > 2] + [(31, 2)] * 2     # a: the two times it slides, and where to
                piece(PUZZLE, 'MODEL_LLL_BOWSER_PIECE_%d' % (i + 1), 'lll_seg7_collision_puzzle_piece', x + int(dx) * 48, y + 50, z + int(dz) * 48, a=sum((k | (v - 3) << 5) << 8 * j for j, (k, v) in enumerate(go[:2])))
            return True
        if b == 'PyramidTop':
            piece(PYRAMID, 'MODEL_SSL_PYRAMID_TOP', own, x, y, z)
            for q in ((1789, 1024, 764), (1789, 896, -2579), (-5883, 1024, -2579), (-5883, 1024, 764)):     # it opens when he has been on all four
                self.add(TRIGGER, 1, *q, a=-1)
            return True
        if b == 'WaterLevelPillar':
            return put(DRAIN)
        if b == 'JRBSlidingBox':
            return put(SHIPBOX)
        if b == 'Igloo':                    # a wall in front of it, that a cap goes through
            m = dict(key=('igloo',), faces=[], tris=[])
            q = [(int(100 * coss(i << 13)), int(100 * sins(i << 13))) for i in range(8)]
            for i in range(8):
                (ax, az), (bx, bz) = q[i], q[(i + 1) % 8]
                for t in (((ax, 0, az), (ax, 200, az), (bx, 200, bz)), ((ax, 0, az), (bx, 200, bz), (bx, 0, bz))):
                    m['tris'].append((list(t), self.M.I.face_normal(t), 'SURFACE_VANISH_CAP_WALLS'))
            self.meshes.append(m)
            self.add(PLATFORM, 0, x, y, z, yaw, len(self.meshes) - 1, STILL)
            return True
        return False

    def paintings(self):
        """the pictures (src/game/paintings.c) as scenery: what makes no waves"""
        ids = PAINTINGS.get(self.name, [])
        src = ''.join(placed.read(p) for p in glob.glob('%s/levels/%s/**/painting.inc.c' % (self.M.root, self.lev), recursive=True)) if ids else ''
        tex = ''.join(open(p).read() for p in glob.glob('%s/levels/%s/**/*.c' % (self.M.root, self.lev), recursive=True)) if ids else ''
        tex = re.sub(r'#ifdef VERSION_JP.*?#else(.*?)#endif', r'\1', tex, flags=re.S)         # the US ones
        found = re.findall(r'struct Painting (\w+) = \{(.*?)\n\};', src, re.S)
        for i in ids:
            name, body = found[i]
            a = [q.strip() for q in re.sub(r'/\*.*?\*/', '', body, flags=re.S).split(',')]
            f = lambda q: float(q.rstrip('f'))
            pitch, yaw, x, y, z, size = f(a[7]), f(a[8]), f(a[9]), f(a[10]), f(a[11]), f(a[-2] if not a[-1] else a[-1])
            images = re.search(re.escape(next(q for q in a if '_painting_textures_' in q)) + r'\[\] = \{(.*?)\}', src, re.S).group(1).replace(',', ' ').split()
            pics = [re.search(re.escape(q) + r'\[\] = \{\s*#include "(.*?)\.inc\.c"', tex).group(1) + '.png' for q in images]
            sp, cp, sw, cw = (g(math.radians(q)) for q in (pitch, yaw) for g in (math.sin, math.cos))
            def at(u, v, off=0.0, px=x):
                u, v = u * size, v * size
                X, Y, Z = u * cw + off * sw, v, off * cw - u * sw
                return [px + X, y + Y * cp - Z * sp, z + Y * sp + Z * cp]
            quads = [(pics[0], 0, .5, 64, 32), (pics[1], .5, 1, 64, 32)] if len(pics) == 2 else [(pics[0], 0, 1, 128, 128)]
            for px, what in [(x, 0)] if name != 'ddd_painting' else [(x, 11), (5529.6, 12)]:       # that one stands further back later on
                group = 0
                if what:
                    self.groups += 1
                    group = self.groups
                    self.add(SOLID, group, px, y, z, 0, self.mesh(dict(geo=('ddd', what), model=None), 'inside_castle_seg7_collision_ddd_warp' + '_2' * (what == 12), draw=False), STILL, 30000, what)
                c = at(.5, .5, 150, px)
                room = 0 if group else self.room_of(c[0], c[1], c[2])
                for pic, lo, hi, tw, th in quads:
                    p = [(at(u, v, 0, px), [u * tw * 32, (hi - v) / (hi - lo) * th * 32]) for u, v in ((0, lo), (1, lo), (1, hi), (0, hi))]
                    for k in ((0, 1, 2), (0, 2, 3)):
                        self.tris.append(dict(v=[dict(pos=p[q][0], uv=p[q][1], c=[255, 255, 255, 255]) for q in k], group=group, room=room, layer='LAYER_OPAQUE',
                            state=dict(lighting=False, light=None, texture=pic, tex_scale=(1.0, 1.0), combine='G_CC_MODULATERGB', env_alpha=255, texgen=False, cull=True, clamp_s=len(pics) == 2, clamp_t=len(pics) == 2), m=[[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0]]))
            print('%s: %s at %d %d %d, room %d, %s' % (self.name, name, x, y, z, room, pics))

    def surfaces(self):
        """floors that lead somewhere: paintings, instant warps"""
        kinds = {f[7] for f in self.ground.f}
        base = self.M.d.num('SURFACE_PAINTING_WARP_D3') if 'SURFACE_PAINTING_WARP_D3' in self.M.d.values else 0xD3
        self.paint, self.instant = [], []
        for node, w in self.warps.items():
            if w[0] == 'PAINTING_WARP_NODE':
                to = self.warp_to(node)
                if to is not None:
                    self.paint.append((base + node - 1000, to))
            elif w[0] == 'INSTANT_WARP':
                k, area, dx, dy, dz = w[1:6]
                i = area_index(self.M, 'LEVEL_' + (self.lev.upper() if self.lev != 'castle_inside' else 'CASTLE'), area)
                if i is not None:
                    self.instant.append((0x1B + k, i, dx, dy, dz))


def load(M, names):
    global ALL
    ALL = {n: Area(M, n) for n in placed.AREAS}
    for n in names:
        a = ALL[n]
        a.models = {}
        src = placed.read('%s/levels/%s/script.c' % (M.root, a.lev))
        for m, g in re.findall(r'LOAD_MODEL_FROM_GEO\(\s*(\w+)\s*,\s*(\w+)', src):
            a.models[M.d.value(m)] = ('geo', g)
    return ALL


def word(v):
    return struct.pack('<H', int(v) & 65535)




def f16(x):
    return int(round(x * 65536))


# these turn other than about their own height: game/objects.c, move(). Only their shapes need the corners in their own space too
LEANS = {ROLL, PITCH, SWING, WAVE, CHECKER, SEESAW, TILT, FLOAT, PENDULUM, WING, PILLAR, TOX, TUMBLE, DONUT, BOARD, DRAW, LOG, TRAPFLOOR, BBHTILT, CONTROL, SQUISH, VOLTRAP, SPINDEL, ARENA, COFFIN, LID, CLOCKWORK, HAND, HULL, SHIPBOX}


def turned(v, pitch, yaw, roll):
    """mtxf_rotate_zxy_and_translate"""
    sx, cx, sy, cy, sz, cz = sins(pitch), coss(pitch), sins(yaw), coss(yaw), sins(roll), coss(roll)
    rows = (cy * cz + sx * sy * sz, cx * sz, sx * cy * sz - sy * cz), (sx * sy * cz - cy * sz, cx * cz, sx * cy * cz + sy * sz), (cx * sy, -sx, cx * cy)
    return [sum(v[i] * rows[i][k] for i in range(3)) for k in range(3)]


def leaning(a):
    """which of its meshes may lean: a row's, the next ones that game/moves.inc, in_hand, takes for the same thing, and those of no row"""
    of = {}
    for r in a.rows:
        if r[6] != 255:
            of.setdefault(r[6], []).append(r[7] in LEANS)
    out, last = [], True
    for i in range(len(a.meshes)):
        last = any(of[i]) if i in of else last
        out.append(last)
    return out


def pack_mesh(m, colors, types, name, lean=True, skins=None):
    """struct Mesh in game/objects.h, its corners, its faces as the levels' polygons, and what one can stand on or run against
    as in tools/dump_levels.c, with lists that are for everywhere"""
    v, f, maps = [], b'', b''        # maps: tools/skins.py
    order = sorted(range(len(m['faces'])), key=lambda k: -models.area(m.get('order', m)['faces'][k][0]))
    large = sum(models.area(q[0]) >= 20000 for q in m['faces'])
    if large < 4:
        large = len(order)
    if 'treasure_chest_lid' in str(m['key']):       # shut, from afar: only its shell, without the inside and the lock
        pts = [q for g in m['faces'] for q in g[0]]
        mid = [(min(q[i] for q in pts) + max(q[i] for q in pts)) / 2 for i in range(3)]
        out = lambda k: models.area(m['faces'][k][0]) >= 1500 and sum((m['faces'][k][0][0][i] - mid[i]) * m['faces'][k][3][i] for i in range(3)) > 0
        order.sort(key=lambda k: not out(k))
        large = sum(map(out, order))
        print('chest lid: %d of %d faces from afar' % (large, len(order)))
    far = None
    for i, k in enumerate(order):
        p, c, double, n = m['faces'][k]
        if i == large:
            far = (len(v), i)
        for q in p:
            if q not in v:
                v.append(q)
        N = [int(round(x * 16384)) for x in n]
        D = math.floor(sum(x * y for x, y in zip(N, p[0])) / 65536) - 1
        at = [(VERTS + 15 + v.index(q)) * 8 for q in p]
        s = skins and skins.map(name, m['faces'][k], N)
        f += struct.pack('<BB3h4HhH', len(p) | (128 if double else 0) | (64 if m.get('clear') else 0), colors[k], *N, *(at + [0] * (4 - len(p))), D, 1 + 20 * len(order) + len(maps) if s else 0)
        maps += s or b''
    if 'order' in m:
        assert len(v) == len({q for g in m['order']['faces'] for q in g[0]}), 'corners that meet'
    if len(v) > SLOTS:
        sys.exit('%s: a mesh of %d corners' % (name, len(v)))
    kinds = [[], [], []]
    for p, n, kind in m['tris']:
        steep = abs(n[1]) <= .01 or max(abs(n[0]), abs(n[2]), abs(sum(x * y for x, y in zip(n, p[0])))) / abs(n[1]) >= 32767   # its height would not fit
        kinds[2 if steep else 0 if n[1] > 0 else 1].append((p, n, kind))
    kinds[0].sort(key=lambda t: -max(q[1] for q in t[0]))
    kinds[1].sort(key=lambda t: min(q[1] for q in t[0]))
    surf, walls, lists = b'', b'', [[], [], []]
    for k, ts in enumerate(kinds):
        for p, n, kind in ts:
            o = -sum(x * y for x, y in zip(n, p[0]))
            ys = [q[1] for q in p]
            whole = struct.pack('<i9h', f16(o), *[x for q in p for x in q])       # before the record: for a shape that leans
            if k < 2:
                size = 68 if lean else 44
                lists[k].append((len(surf) // size + 1) * size)
                surf += (bytes(2) + whole if lean else b'') + struct.pack('<hhbBh3i6h3i', types(kind), 0, 1, 0, max(ys) + 5 if k else min(ys) - 5, *[f16(x) for x in n], *[x for q in p for x in (q[0], q[2])],
                                                       f16(-n[0] / n[1]), f16(-n[2] / n[1]), f16(-o / n[1]))
            else:
                size = 56 if lean else 34
                lists[k].append((len(walls) // size + 1) * size)
                q = [min(32767, int(round(x * 32768))) for x in n]
                w = [t[2 if abs(n[0]) > .707 else 0] for t in p]
                more = [f16(x) - 2 * y + 1 for x, y in zip(n, q)]
                assert all(0 <= x < 4 for x in more)
                walls += (whole if lean else b'') + struct.pack('<hhBB6hi6h', types(kind), q[0], 0x40 | (8 if abs(n[0]) > .707 else 0), more[0] | more[1] << 2 | more[2] << 4, min(ys) - 5, max(ys) + 5,
                                             min(w), max(w), q[1], q[2], f16(o), *[x for a, b in zip(w, ys) for x in (a, b)])
    pts = v + [q for p, _, _ in m['tris'] for q in p]
    box = [(min(q[k] for q in pts), max(q[k] for q in pts)) for k in range(3)]
    mid = [(a + b) // 2 for a, b in box]
    seen = v or pts
    body, at = b'', []
    for part in [b''.join(struct.pack('<4h', *q, 0) for q in v), f + maps] + [b''.join(struct.pack('<H', x) for x in l + [0]) for l in lists] + [surf, b'', walls]:
        at.append(48 + len(body))
        body += part
    # the lists begin at 2 of where they are looked for, the records at the second
    head = struct.pack('<4H8H6h3hH', len(v), len(f) // 20, int(max(math.sqrt(sum(x * x for x in q)) for q in pts)) + 1, len(maps) // 20 << 8 | sum(bool(l) << k for k, l in enumerate(lists)) | (8 if any(lists) and not lean else 0),
                       at[0], at[1], at[2] - 2 & 65535, at[3] - 2 & 65535, at[4] - 2 & 65535, at[5] - 44 & 65535, 0, at[7] - 34 & 65535,
                       *[x for q in box for x in q], *mid, int(max(math.sqrt(sum((x - y) ** 2 for x, y in zip(q, mid))) for q in seen)) + 1)
    assert len(head) == 44
    return head + struct.pack('<HH', *(far or (len(v), len(f) // 20))) + body


class Colors:
    """a mesh's faces' colours: those the world was built with, by its name; for a new one the nearest of the level's"""
    def __init__(self, start, pal):
        self.known = pickle.load(open(start + '.known', 'rb'))
        w = struct.unpack('<256H', open(pal[:-3] + 'skypal' if os.path.exists(pal[:-3] + 'skypal') else pal, 'rb').read(512))       # with the sky's and Mario's as the game has them: tools/pack.py
        used = [c for v in self.known.values() for c in v]
        n = 72                # tools/import_world.py: FLAT
        self.pal = [(k, [(w[k] >> s & 31) / 31 for s in (0, 5, 10)]) for k in range(n) if w[k] or k in used]
        self.same = [(k, [(w[k] >> s & 31) / 31 for s in (0, 5, 10)]) for k in list(range(192, 216)) + [218, 219, 242, 253]]        # Mario's and the pictures': alike in all levels

    def of(self, m):
        if 'cannon_b' in repr(m['key']):        # so that its shapes are in the ROM once
            return [min(self.same, key=lambda q: sum(w * (x - y) ** 2 for w, x, y in zip((3, 6, 1), q[1], f[1])))[0] for f in m['faces']]
        c = self.known.get(repr(m['key']))
        if c is not None and len(c) == len(m['faces']) and not any(getattr(f[1], 'skin', None) for f in m['faces']):
            return c
        return [min(self.pal, key=lambda q: sum(w * (x - y) ** 2 for w, x, y in zip((3, 6, 1), q[1], f[1])))[0] for f in m['faces']]


def finish(a, meshes, shared, rooms, counts):
    """LEVEL.objs: struct Placed... in game/objects.h. rooms: tools/lists.c's; counts: of the polygons and corners"""
    paths = getattr(a, 'paths', [])
    npoly, nvert = counts
    marks = [struct.unpack('<6H', rooms[2 * npoly + 12 * i:2 * npoly + 12 * i + 12]) for i in range((len(rooms) - 2 * npoly) // 12)]
    # the world may have been built when the rows had other numbers: each picture's row is the one at its place
    at = {}
    for m in a.marks:
        at.setdefault((m[2], m[3] + m[6], m[4]), []).append(m[0])
    for i, m in enumerate(marks):
        k = tuple(v - 65536 if v > 32767 else v for v in m[1:4])
        if not at.get(k):
            sys.exit('%s: no picture at %s any more: build the world again' % (a.name, k))
        marks[i] = m[:5] + (at[k].pop(0),)
    if any(at.values()):
        sys.exit('%s: pictures the world was not built with: %s' % (a.name, {k: v for k, v in at.items() if v}))
    shape = {COIN: 0, RED: 1, BLUE: 2, STAR: 3, BOSSSTAR: 3}
    of = [0xFFFF] * len(a.rows)
    table = b''
    toggle = {}
    for i in range(npoly):
        r, g = rooms[2 * i], rooms[2 * i + 1]
        if r:
            toggle.setdefault(r, []).append(i)
        if g:
            toggle.setdefault(1000 + g, []).append(i)
    for i, (r, x, y, z, kind, obj) in enumerate(marks):
        of[obj] = npoly + i
        table += struct.pack('<HH', (nvert - len(marks) + i) * 8, (shape[kind & 255] if kind & 255 in shape else 4 + a.rows[obj][1]) | (kind & 256) << 7)
        if r & 255:
            toggle.setdefault(r & 255, []).append(npoly + i)
    table += bytes(4)
    clusters = max([k for k in toggle if k < 1000] + [0])
    seen = a.seen if len(a.seen) > 1 else []
    rows = b''.join(struct.pack('<BBhhhHBBhh', *r[:5], r[5], r[6], r[7] & 255, max(-32768, min(32767, r[8])), max(-32768, min(32767, r[9]))) for r in a.rows)
    lists, off = b'', []
    n = clusters + a.groups
    for k in list(range(1, clusters + 1)) + [1000 + g for g in range(1, a.groups + 1)]:
        off.append(2 * n + len(lists))
        l = toggle.get(k, [])
        lists += word(len(l)) + b''.join(word(x) for x in l)
    parts = [rows, b''.join(struct.pack('<5hH', *(int(round(v)) for v in d)) for d in a.dest),
             b''.join(word(x) for p in a.paint for x in p) + word(0), b''.join(word(x) for p in a.instant for x in p) + word(0),
             b''.join(struct.pack('<I', s & 0xFFFFFFFF) for s in seen), b''.join(struct.pack('<I', getattr(a, 'doorbits', {}).get(g, 0)) for g in range(a.groups + 1)),
             table, b''.join(word(x) for x in of), b''.join(word(x) for x in off) + lists, b''.join(struct.pack('<BB', i, m) for i, m in enumerate(a.acts) if m != 63) + word(0xFFFF)]
    body, offs, at = b'', [], 48
    for p in parts:
        offs.append(at + len(body))
        body += p
    n = len(meshes) + len(paths)
    start, more, where = at + len(body) + 2 * n, b'', []
    for m in meshes + [word(len(p)) + b''.join(word(x) for q in p for x in q) for p in paths]:
        if m in shared:
            where.append(shared[m] | 1)     # game/objects.c: mesh_at
        else:
            where.append(start + len(more))
            more += m
            assert not len(m) & 1 and not start & 1
    out = b''.join(word(x) for x in [len(a.rows), len(seen), a.groups, len(meshes), npoly, len(marks), clusters] + offs[:9] + [at + len(body), at + len(body) + 2 * len(meshes), offs[9]])
    assert len(out) <= at
    out = out.ljust(at, b'\0') + body + b''.join(word(w) for w in where) + more
    if len(out) > 65535:
        sys.exit('%s: %d bytes of objects' % (a.name, len(out)))
    a.size = (len(rows), len(table) + 2 * len(of), len(lists), sum(map(len, meshes)))
    return out


def built(n):
    a = ALL[n]
    a.build()
    return n, {k: v for k, v in a.__dict__.items() if k not in ('M', 'ground')}


def main():
    gba, romfile, outdir = sys.argv[1:4]
    M = models.Models(gba, romfile)
    names = [a for a in sys.argv[4:] if a[0] != '-'] or placed.AREAS
    load(M, names)
    os.makedirs(outdir, exist_ok=True)
    total, left, size, packed = {}, {}, 0, {}
    if len(names) > 1:              # eight worlds at a time; each changes only its own Area
        import multiprocessing
        with multiprocessing.get_context('fork').Pool(8) as pool:
            for n, d in pool.imap(built, names, 1):
                ALL[n].__dict__.update(d)
    else:
        ALL[names[0]].build()
    if '-finish' in sys.argv:       # the shapes that several levels have are there once: DATA/meshes.bin
        world, data = [x[6:] for x in sys.argv if x.startswith('-dirs=')][0].split(':')     # tools/lists.c's files; where to
        shared, blob, times = {}, b'', {}
        skins = __import__('skins').Skins(M, world, data, [x[5:] for x in sys.argv if x.startswith('-all=')][0])
        skins.lights([ALL[n].meshes for n in names])
        for n in names:
            skins.level(n, ALL[n].meshes)
        skins.arrange()
        still = (TUMBLE, DONUT, PILLAR, COFFIN, PUZZLE, PYRAMID, ARENA, FALLS)        # game/objects.c, in_level
        for n in names:
            skins.home(n, [(r[2], r[3], r[4], r[5], r[6]) for r in ALL[n].rows if r[0] == PLATFORM and r[7] in still], ALL[n].meshes)
        skins.write()
        for n in names:
            a, colors = ALL[n], Colors('%s/%s' % (outdir, n), '%s/%s.pal' % (data, n))
            packed[n] = [pack_mesh(m, colors.of(m), lambda k: M.d.num(k) or 0, n, l, skins) for m, l in zip(a.meshes, leaning(a))]
            for m in set(packed[n]):
                times[m] = times.get(m, 0) + 1
        for m, k in sorted(times.items(), key=lambda q: -len(q[0]) * (q[1] - 1)):
            if k > 1 and len(blob) + len(m) < 65000:
                shared[m] = len(blob)
                blob += m
        # and what is stood on, where only the colours are others: at_heights says where in it, game/collision.c: shape_of
        solid, times, saved = {}, {}, 0
        def begins(m):
            return 48 + 8 * struct.unpack_from('<H', m)[0] + 20 * (struct.unpack_from('<H', m, 2)[0] + m[7])
        for n in names:
            for m in set(packed[n]) - set(shared):
                s = m[begins(m):]
                times[s] = times.get(s, 0) + 1
        for s, k in sorted(times.items(), key=lambda q: (-len(q[0]) * (q[1] - 1), q[0])):
            if k > 1 and len(s) > 8 and len(blob) + len(s) < 65000 and len(blob) > 2000:
                solid[s] = len(blob)
                blob += s
                saved += len(s) * (k - 1)
        for n in names:
            for i, m in enumerate(packed[n]):
                b = begins(m)
                if m not in shared and m[b:] in solid:
                    packed[n][i] = m[:20] + struct.pack('<H', solid[m[b:]] - b) + m[22:b]
        print('%d bytes of solid shapes are there once' % saved)
        open(data + '/meshes.bin', 'wb').write(blob)
        print('%-16s %5d bytes of %d shapes that several levels have' % ('all', len(blob), len(shared)))
    for n in names:
        a = ALL[n]
        if len(a.rows) > 255:
            print('%s: %d objects: more than 255' % (n, len(a.rows)))
        for r in a.rows:
            total[r[0]] = total.get(r[0], 0) + 1
        for k, v in a.left.items():
            left[k] = left.get(k, 0) + v
        if '-finish' in sys.argv:
            t = open('%s/%s.textures' % (data, n)).read().split()
            b = finish(a, packed[n], shared, open('%s/%s.rooms' % (world, n), 'rb').read(), (int(t[2]), int(t[1])))
            open('%s/%s.objs' % (data, n), 'wb').write(b)
            if a.ship:
                open(data + '/ship.at', 'wb').write(b''.join(struct.pack('<3h', *v) for v in sorted(a.ship)))
            print('%-16s %5d bytes: objects %d, pictures %d, rooms %d, meshes %d' % ((n, len(b)) + a.size))
            size += len(b)
            continue
        pickle.dump(dict(tris=a.tris, cluster=a.cluster, meshes=[[(f[1], models.area(f[0])) for f in m['faces']] for m in a.meshes]), open('%s/%s.scene' % (outdir, n), 'wb'))
        with open('%s/%s.marks' % (outdir, n), 'w') as f:
            for m in a.marks:
                f.write(' '.join(map(str, m)) + '\n')
        print('%-16s %3d objects, %3d marks, %3d triangles of scenery, %2d meshes (%d faces, %d for standing), %d warps, %d paintings, %d rooms, %d groups' % (n, len(a.rows), len(a.marks), len(a.tris), len(a.meshes),
              sum(len(m['faces']) for m in a.meshes), sum(len(m['tris']) for m in a.meshes), len(a.dest), len(a.paint), len(a.seen) - 1, a.groups))
    if size:
        print(size, 'bytes of objects')
    names = 'COIN RED BLUE STAR TREE POLE DOOR WARPDOOR STARDOOR WARP FADE PLATFORM SOLID GOOMBA BOBOMB REDSTAR SECRET SECRETSTAR SWITCH SIGNPOST CHOMP LEVER KING BOSSSTAR BOX XBOX ONEUP TRIGGER HEART PURPLE CAPSWITCH FLAME DIAMOND TOAD MINE CLAM SEAWEED CHEST SHELL MOLEHOLE SPINDRIFT AMP FLYGUY SCUTTLE PIRANHA SKEETER BOO SNUFIT BULLY SPITTER KOOPA CHUCKYA HEAVEHO BLIZZARD MOLE MRI SWOOP POKEY LAKITU SPINY BALL BOMBER THROWER FIREBALL FIREPLANT CRATE BUBBA BIGBOO WIGGLER EYEROK BOWSER PENGUIN KRACER MIPS UKIKI HOOT YOSHI KLEPTO MANTA JETRING UNAGI SUSHI BUB SCHOOL BUTTERFLY BIRDS TWEESTER WHIRL WINDY BOOKEND CHAIR PIANO BOOKMAN BULLET MONEYBAG BOULDER SNOWBALL SNOWHEAD CAMLAKITU SLIDER LOOSE CANNON GOAL NOISE WATER PIPE'.split()
    print(', '.join('%s %d' % (names[k - 1], v) for k, v in sorted(total.items())))
    with open(outdir + '/omitted.txt', 'w') as f:
        for k, v in sorted(left.items(), key=lambda i: -i[1]):
            f.write('%d %s\n' % (v, k))


if __name__ == '__main__':
    main()
