#!/usr/bin/env python3
"""placed.py GBA [LEVEL...]: every object that the decomp places in an area (macro objects, special objects in the collision,
level scripts), with its behaviour, model and parameters, and the area's warps. As a program: how many of each there are."""
import os
import re
import sys
sys.setrecursionlimit(5000)

AREAS = [l.split()[0] for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'levels.txt')) if l[0] != '#' and l.strip()]


def strip(s):
    return re.sub(r'/\*.*?\*/', '', re.sub(r'//[^\n]*', '', s), flags=re.S)


def us(s):
    """the lines of the US version: #if with VERSION_ only, the others are left as they are"""
    if 'VERSION_' not in s:
        return s
    def true(w, c):
        if w in ('ifdef', 'ifndef'):
            return (c.split()[0] == 'VERSION_US') == (w == 'ifdef')
        c = re.sub(r'defined\s*\(?\s*(\w+)\s*\)?', lambda q: str(q[1] == 'VERSION_US'), c)
        return bool(eval(c.replace('||', ' or ').replace('&&', ' and ').replace('!', ' not ')))
    out, on = [], []            # on: None another #if; else whether its lines are there, and whether some were
    for l in s.split('\n'):
        m = re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)', l)
        w = m and m[1]
        c = m and re.sub(r'//.*|/\*.*?\*/', '', m[2]).strip()
        if w in ('ifdef', 'ifndef', 'if'):
            if 'VERSION_' in c and not re.search(r'\b(?!defined\b|VERSION_)[A-Za-z_]\w*', c):
                yes = true(w, c)
                on.append([yes, yes])
                continue
            on.append(None)
        elif w in ('else', 'elif') and on[-1]:
            yes = not on[-1][1] and (w == 'else' or true(w, c))
            on[-1] = [yes, on[-1][1] or yes]
            continue
        elif w == 'endif' and on.pop():
            continue
        if all(x is None or x[0] for x in on):
            out.append(l)
    return '\n'.join(out)


def only_us(n64gfx):
    """n64gfx reads the sources without their #if's: both versions' corners and triangles, one behind the other"""
    import builtins
    import io
    n64gfx.open = lambda p, *a: io.StringIO(us(builtins.open(p).read())) if str(p).endswith('.c') and not a else builtins.open(p, *a)


def read(p):
    return strip(us(open(p).read())) if os.path.exists(p) else ''


def args(s):
    """the arguments, brackets inside kept together"""
    out, depth, cur = [], 0, ''
    for c in s:
        if c == ',' and not depth:
            out.append(cur.strip())
            cur = ''
            continue
        depth += (c == '(') - (c == ')')
        cur += c
    return out + [cur.strip()]


def calls(src):
    """NAME(...) one after the other, with their arguments"""
    i = 0
    for m in iter(lambda: re.compile(r'\b([A-Z][A-Z0-9_]+)\s*\(').search(src, i), None):
        depth, j = 1, m.end()
        while depth and j < len(src):
            depth += (src[j] == '(') - (src[j] == ')')
            j += 1
        yield m.group(1), args(src[m.end():j - 1])
        i = j


class Decomp:
    def __init__(self, gba):
        self.root = r = gba + '/sm64'
        names = re.findall(r'^\s*(macro_\w+)', read(r + '/include/macro_presets.h'), re.M)
        rows = [args(x) for x in re.findall(r'\{([^{}]*)\}', read(r + '/include/macro_presets.inc.c')[200:]) if 'bhv' in x or 'MODEL' in x]
        self.macro = {}
        for m in re.finditer(r'/\*\s*(macro_\w+)\s*\*/\s*\{([^{}]*)\}', open(r + '/include/macro_presets.inc.c').read()):
            self.macro[m.group(1)] = args(m.group(2))
        self.special = {}
        for x in re.findall(r'\{([^{}]*)\}', read(r + '/include/special_presets.inc.c')):
            a = args(x)
            if a[0].startswith('special_') and len(a) >= 5:
                self.special[a[0]] = a[1:]
        for a, b in re.findall(r'(special_\w+)\s*=\s*(special_\w+)', read(r + '/include/special_presets.h')):
            self.special[a] = self.special[b]
        self.values, self.known = {}, {}
        for f in ('include/object_constants.h', 'include/model_ids.h', 'include/level_commands.h', 'include/course_table.h', 'include/level_misc_macros.h', 'include/dialog_ids.h'):
            for n, v in re.findall(r'^#define\s+(\w+)\s+(.+?)\s*$', read(r + '/' + f), re.M):
                self.values.setdefault(n, v)
        import glob as g
        for f in sorted(g.glob(r + '/include/*.h') + g.glob(r + '/src/game/*.h') + g.glob(r + '/src/game/behaviors/*.inc.c')):
            text = read(f)
            for n, v in re.findall(r'^[ \t]*#define[ \t]+(\w+)[ \t]+(.+?)[ \t]*$', text, re.M):
                self.values.setdefault(n, v)
            for body in re.findall(r'enum\s*\w*\s*\{(.*?)\}', text, re.S):
                before = '-1'
                for e in args(re.sub(r'^\s*#.*$', '', body, flags=re.M)):
                    if e:
                        n, _, v = e.partition('=')
                        before = v.strip() or '(%s) + 1' % before
                        self.values.setdefault(n.strip(), before)
                        before = n.strip()
        self.values.setdefault('NULL', '0')
        shared = self.functions(read(r + '/levels/scripts.c'))
        self.scripts = shared
        self.models = {}

    def functions(self, src):
        return {n: list(calls(b)) for n, b in re.findall(r'LevelScript\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', src, re.S)}

    def num(self, s, deep=0):
        """a parameter's value"""
        if isinstance(s, int):
            return s
        s = s.strip()
        if s in self.values and s in self.known:
            return self.known[s]
        if s in self.values and deep < 900:
            self.known[s] = v = self.num(self.values[s], deep + 1)
            return v
        s = s.replace('GOOMBA_TRIPLET_SPAWNER_BP_EXTRA_GOOMBAS', '4 * ')
        for i in range(1, 5):
            s = re.sub(r'\bBPARAM%d\b' % i, '_b%d' % i, s)

        def name(m):
            n = m.group(0)
            if n in ('_b1', '_b2', '_b3', '_b4') or re.match(r'\d|0x', n):
                return n
            if n in self.values and deep < 900:
                return '(%d)' % self.num(self.values[n], deep + 1)
            raise KeyError(n)
        t = re.sub(r'\b[A-Za-z_]\w*\b', name, s)
        t = re.sub(r'\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b', r'\1', t)
        return int(eval(t, {'_b1': lambda v: (v & 255) << 24, '_b2': lambda v: (v & 255) << 16, '_b3': lambda v: (v & 255) << 8, '_b4': lambda v: v & 255}))

    def value(self, s):
        try:
            return self.num(s)
        except (KeyError, SyntaxError, NameError, TypeError):
            return s

    def split(self, name):
        return (name[:-1], int(name[-1])) if name[-1] in '234' and os.path.isdir('%s/levels/%s' % (self.root, name[:-1])) else (name, 1)

    def area(self, name):
        """objects: dicts bhv, model, geo, x, y, z, pitch, yaw, roll (N64 angles), param (32 bits), acts (bits), from; warps: node -> (kind, level, area, node)"""
        lev, area = self.split(name)
        src = read('%s/levels/%s/script.c' % (self.root, lev))
        local = dict(self.scripts)
        local.update(self.functions(src))
        entry = [v for k, v in local.items() if k == 'level_%s_entry' % lev or k.startswith('level_%s' % lev) and k not in self.scripts]
        body = max(entry, key=len)
        models, objs, warps = {}, [], {}

        def run(cmds, here, depth=0):
            for c, a in cmds:
                if c == 'AREA':
                    here = self.num(a[0])
                elif c == 'END_AREA':
                    here = 0
                elif c == 'JUMP_LINK' and a[0] in local and depth < 6:
                    run(local[a[0]], here, depth + 1)
                elif c == 'LOAD_MODEL_FROM_GEO':
                    models[self.value(a[0])] = ('geo', a[1])
                elif c == 'LOAD_MODEL_FROM_DL':
                    models[self.value(a[0])] = ('dl', a[1], a[2] if len(a) > 2 else 'LAYER_OPAQUE')
                elif c in ('OBJECT', 'OBJECT_WITH_ACTS') and here == area:
                    acts = 63
                    if c == 'OBJECT_WITH_ACTS' and a[9] != 'ALL_ACTS':
                        acts = sum(1 << int(x) - 1 for x in re.findall(r'ACT_(\d)', a[9]))
                    x, y, z, p, w, r = (self.num(v) for v in a[1:7])
                    objs.append(dict(bhv=a[8], model=a[0], x=x, y=y, z=z, pitch=p * 65536 // 360, yaw=w * 65536 // 360 & 65535, roll=r * 65536 // 360,
                                     param=self.value(a[7]), acts=acts, src='script'))
                elif c in ('WARP_NODE', 'PAINTING_WARP_NODE') and here == area:
                    warps.setdefault(self.value(a[0]) + (1000 if c[0] == 'P' else 0), (c, a[1], self.value(a[2]), self.value(a[3]), a[0]))
                elif c == 'INSTANT_WARP' and here == area:
                    warps['instant%s' % a[0]] = (c,) + tuple(self.value(v) for v in a)
        run(body, 0)
        d = '%s/levels/%s/areas/%d/' % (self.root, lev, area)
        for c, a in calls(read(d + 'macro.inc.c')):
            if c in ('MACRO_OBJECT', 'MACRO_OBJECT_WITH_BHV_PARAM'):
                bhv, model, param = self.macro[a[0]][:3]
                param, own = self.value(param), self.value(a[5]) if len(a) > 5 else 0
                own = own if isinstance(own, int) else 0
                param = (own & 0xFF00) + (param & 0xFF) if param else own
                param = ((param & 0xFF) << 16) + (param & 0xFF00)
                yaw = self.num(a[1])
                objs.append(dict(bhv=bhv, model=model, x=self.num(a[2]), y=self.num(a[3]), z=self.num(a[4]), pitch=0, yaw=yaw * 65536 // 360 & 65535, roll=0, param=param, acts=63, src='macro', preset=a[0]))
        for c, a in calls(read(d + 'collision.inc.c')):
            if c.startswith('SPECIAL_OBJECT'):
                kind, dflt, model, bhv = self.special[a[0]]
                if bhv == 'NULL':
                    continue
                yaw = self.num(a[4]) << 8 if len(a) > 4 else 0
                par = self.num(a[5]) if len(a) > 5 else self.num(dflt) << 8 if 'DEF_PARAM' in kind else 0     # the preset's own: the first byte
                objs.append(dict(bhv=bhv, model=model, x=self.num(a[1]), y=self.num(a[2]), z=self.num(a[3]), pitch=0, yaw=yaw & 65535, roll=0, param=par << 16, acts=63, src='special', preset=a[0]))
        for o in objs:
            o['geo'] = models.get(self.value(o['model']))
        return objs, warps


if __name__ == '__main__':
    d = Decomp(sys.argv[1])
    from collections import Counter, defaultdict
    n, where, geos = Counter(), defaultdict(Counter), defaultdict(set)
    for l in sys.argv[2:] or AREAS:
        objs, warps = d.area(l)
        for o in objs:
            n[o['bhv']] += 1
            where[o['bhv']][l] += 1
            geos[o['bhv']].add('%s=%s' % (o['model'][6:], o['geo'][1] if o['geo'] else None))
    print(sum(n.values()), 'objects,', len(n), 'behaviours')
    for b, k in sorted(n.items(), key=lambda i: -i[1]):
        print('%4d %-34s %-60s %s' % (k, b[3:], ' '.join('%s:%d' % i for i in where[b].items())[:60], ' '.join(sorted(geos[b]))[:110]))
