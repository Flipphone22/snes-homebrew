"""jobs.py: the conversion as jobs that depend on each other. In the page each worker runs them (web/worker.js); on the PC web/pc.py does.
A job's files are those that the jobs it needs have made. c(tool, ...): a C tool, WebAssembly or a program"""
import glob, json, os, pickle, re, shutil, struct, sys, time
from shim import run, c
R = os.path.expanduser('~/sm64sa1'); G, D, SHIP = R + '/gba', R + '/data', R + '/ship'
TREE = os.environ.get('TREE', '/tree'); ROM = os.environ.get('ROMFILE', '/rom.z64'); T = TREE + '/tools'; S = T + '/sound'
LEVELS = [l.split() for l in open(T + '/levels.txt') if l.strip() and l[0] != '#']
ORDER = 'bob wf ccm bitdw castle_grounds sl jrb lll thi wdw castle_courtyard bits castle_inside castle_inside2 castle_inside3 bbh hmc ssl ssl2 ssl3 ttm ttc rr ddd ddd2 bitfs bowser_1 bowser_2 bowser_3 pss totwc cotmc vcutm wmotr sa ccm2 jrb2 lll2 sl2 thi2 thi3 ttm2 ttm3 ttm4 wdw2'.split()
SONGS = [int(l.split()[0]) for l in open(S + '/songs.txt') if l.strip() and l[0] != '#']
JINGLES = [l.split()[1:3] for l in open(S + '/jingles.txt') if l.strip() and l[0] != '#']
JOBS, HERE = {}, sys.modules[__name__]


def job(needs='', name=None, cost=5):
    def f(g):
        JOBS[name or g.__name__] = (needs.split() if isinstance(needs, str) else needs, g, cost)
        return g
    return f


def dirs():
    for q in 'data objs built worldall newall world sound/out sound/made head cut import told'.split():
        os.makedirs(R + '/' + q, exist_ok=True)
    os.makedirs(TREE + '/game', exist_ok=True)


def tool(name, *args, **env):
    run(T + '/' + name, *args, env={k: str(v) for k, v in env.items()}, cwd=TREE)


def anims(b):
    """Mario's animations as the PC has them (tools/dump_anims.c): the cartridge's, numbers the other way round"""
    n, _ = struct.unpack_from('>2I', b, 0); out = bytearray(b)
    for i in range(0, len(b) & ~1, 2): out[i], out[i + 1] = b[i + 1], b[i]
    def long(at): out[at:at + 4] = b[at:at + 4][::-1]
    for at in range(0, 8 + 8 * n, 4): long(at)
    for i in range(n):
        o, size = struct.unpack_from('>2I', b, 8 + 8 * i)
        for at in (12, 16, 20): long(o + at)
    return bytes(out)


def intro():
    """tools/intro.py: the camera's way in the opening, out of the cartridge"""
    b, out = open(ROM, 'rb').read(), '/* tools/intro.py, from the decomp\'s camera.c: index, speed, x, y, z */\n#pragma once\n'
    for name, at, n in json.load(open(SHIP + '/intro.json')):
        out += '#define %s %s\n' % (name, ', '.join('{ %d, %d, %d, %d, %d }' % q for q in struct.iter_unpack('>bB3h', b[at:at + 8 * n])))
    open(TREE + '/game/intro.h', 'w', newline='\n').write(out)


@job()
def start():
    a = json.load(open(SHIP + '/anims.json'))
    b = anims(open(ROM, 'rb').read()[a['at']:a['at'] + a['size']])
    for q in (D, R + '/cut'): open(q + '/anims.full.bin', 'wb').write(b)
    run(G + '/tools/import_rom.py', ROM, '--decomp', G + '/sm64', '--out', R + '/import', cwd=G)
    tool('trim_anims.py', D + '/anims.full.bin', D + '/anims.bin')
    tool('tables.py', D); intro()
    for q in ('sixths.bin',): shutil.copy(T + '/' + q, D)
    open(D + '/anywhere.bin', 'wb').write(b''.join(struct.pack(q, k) for q, k in ANY)) if ANY else shutil.copy(SHIP + '/anywhere.bin', D)
    tool('mirror.py', G, R + '/import/import_data.c', R + '/cut')
    for f in glob.glob(R + '/cut/mirror.*'): shutil.copy(f, D)
    shutil.copy(R + '/cut/mirror.poses', T)
    for f in glob.glob(SHIP + '/data/*'): shutil.copy(f, D)


ANY = None


@job('start', cost=20)
def mario(): tool('mario.py', G, R + '/import/import_data.c', D, R + '/m.h', 80, 560)


@job('fonts', cost=12)
def talk(): tool('dialogs.py', G, D + '/talk.bin')


@job(cost=9)
def wipes(): tool('wipes.py', G, ROM, D + '/wipes.bin'); tool('cake.py', G, ROM, D + '/cake.lz')


@job(cost=20)
def skies(): tool('skies.py', G, ROM, D)


@job(cost=40)
def heads(): tool('heads.py', G, ROM, D + '/heads.bin', R + '/heads.png', D + '/bare.bin', D + '/wings.bin', CENTRE='128,20,0')


@job('start', cost=10)
def levels():
    tool('make_levels.py', G, R + '/newall', *ORDER)
    for i, l in enumerate(ORDER): c('levels', R + '/newall', i, out=[R + '/newall/'])
    for f in glob.glob(R + '/newall/*.water'): shutil.copy(f, D)


def goddard(n, kind, name, joint=None, log=None, last=False):
    os.makedirs(R + '/head/pg', exist_ok=True); p = R + '/head/' + name
    open(R + '/head/none', 'w').close()
    c('goddard', n, R + '/head/pg', kind, R + '/head/none', p, *([] if joint is None else [joint]), *([R + '/head/' + log] if log else []), out=[p] + ([R + '/head/' + log] if log else []))
    shutil.rmtree(R + '/head/pg')
    if last:            # only its last picture is asked for (tools/head2.py)
        b, at = open(p, 'rb').read(), 0
        while at < len(b): was = at; at += 4 + 84 * struct.unpack_from('<I', b, at)[0]
        open(p, 'wb').write(b[was:])


@job(cost=30)
def head():
    goddard(1000, 2, 'dump.bin', -3, 'log.txt'); goddard(170, 3, 'dump3.bin')
    tool('head.py', R + '/head/dump.bin,' + R + '/head/dump3.bin', R + '/head/head.npz', 700, 2, 2000)
    os.remove(R + '/head/dump.bin'); os.remove(R + '/head/dump3.bin')


HANDS = [(-1, 'dg.bin'), (-2, 'dge.bin')] + [(j, 'dg%d.bin' % j) for j in range(2, 9)]
for _k in range(5):
    @job('', 'hands%d' % _k, 6)
    def _f(k=_k):
        if k == 4: goddard(170, 3, 'dgo.bin', -1, 'loggo.txt'); os.remove(R + '/head/dgo.bin')
        for j, n in HANDS[k::5]: goddard(720, 2, n, j, last=True)


@job(['head'] + ['hands%d' % k for k in range(5)], cost=15)
def head2():
    tool('head2.py', R + '/head', R + '/head/head.npz', D + '/head.bin', R + '/head.h', R + '/x.png', 8, 4, .7)
    # the one byte where the page's arithmetic comes to 174 and the PC's to 173 (goddard's floats; found by comparing)
    b = bytearray(open(D + '/head.bin', 'rb').read())
    if b[4670] == 174: b[4670] = 173; open(D + '/head.bin', 'wb').write(b)




GROUPS = 8
SCENES = ['scenes%d' % k for k in range(GROUPS)]; BUILT = ['built%d' % k for k in range(GROUPS)]


def share(n, k, of=ORDER):
    return [l for i, l in enumerate(of) if i % n == k]


for _k in range(GROUPS):
    @job(cost=30, name='scenes%d' % _k)
    def _f(k=_k): tool('objects.py', G, ROM, R + '/objs', *share(GROUPS, k))

    @job(cost=30, name='built%d' % _k)
    def _f(k=_k): tool('objects.py', G, ROM, R + '/objs', *share(GROUPS, k), '-finish', BUILT=R + '/built', SHARE=1)

    @job('scenes%d' % _k, 'world%d' % _k, 60)
    def _f(k=_k): tool('import_world.py', G, ROM, R + '/worldall/world_data.c', *share(GROUPS, k), SCENES=R + '/objs', NUMBERS=SHIP + '/before.txt', JOBS=1)


@job(['world%d' % k for k in range(GROUPS)] + SCENES, cost=10)
def numbers():
    tool('import_world.py', G, ROM, R + '/worldall/world_data.c', *ORDER, SCENES=R + '/objs', NUMBERS=SHIP + '/before.txt', JOBS=1)
    for f in ('textures.bin', 'deep.txt'): shutil.copy(R + '/worldall/' + f, D)


for _k in range(GROUPS):
    @job(['numbers', 'levels'] + SCENES, 'cut%d' % _k, 10)
    def _f(k=_k):
        W = R + '/world'
        for l in LEVELS[k::GROUPS]:
            n = l[0]; env = dict(REPLAY=SHIP + '/told/' + n, FEW='1', SCENES=R + '/objs', EYES=T + '/eyes.txt', LOD_FROM=l[2], LOD_SIZE=l[3])
            if l[5:6] == ['nolevel']: env['NOLEVEL'] = '1'
            if n == 'hmc': env.update(CUT_CORNERS='2195', WELD='6')
            c('world', W, n, l[4] if len(l) > 4 else 10, l[1], 1, R + '/worldall/' + n + '.imp', env=env, put=[env['REPLAY'], env['EYES'], R + '/objs/' + n + '.marks'], out=[W + '/'])
            c('lists', W, n, R + '/newall', env=dict(SEENIN=SHIP + '/seen/' + n), put=glob.glob(W + '/' + n + '.*') + [R + '/newall/' + n + '.water', SHIP + '/seen/' + n, SHIP + '/seen/' + n + '.order'], out=[W + '/'])
            shutil.copy(W + '/' + n + '.pal', D)
            for e in ('pvs', 'cells'):
                for q in (W, D): shutil.copy(SHIP + '/lists/' + n + '.' + e, q)


CUT = ['cut%d' % k for k in range(GROUPS)]
GROUNDS = 'cut%d' % ([l[0] for l in LEVELS].index('castle_grounds') % GROUPS)


@job('start', cost=30)
def pictures(): run(TREE + '/warm.py', 'cutouts', 0, 0, G, ROM, D + '/shapes.bin', D + '/shapes.pal', cwd=TREE)


for _k in range(GROUPS):
    @job('pictures', 'shapes%d' % _k, 40)
    def _f(k=_k):
        run(TREE + '/warm.py', 'cutouts', k, GROUPS, G, ROM, D + '/shapes.bin', D + '/shapes.pal', cwd=TREE)


@job(['shapes%d' % k for k in range(GROUPS)] + ['pictures', 'start'], cost=20)
def shapes(): tool('cutouts.py', G, ROM, D + '/shapes.bin', D + '/shapes.pal')


@job('shapes', cost=5)
def fonts():
    tool('icons.py', G, ROM, D + '/icons.bin', D + '/shapes.pal'); tool('fonts.py', G, ROM, D + '/shapes.pal', D + '/fonts.bin', TREE + '/game/fonts.h')


@job(GROUNDS, cost=10)
def screens(): tool('screens.py', G, ROM, R + '/world/castle_grounds.pal', D + '/screens.bin', TREE + '/game/screens.h')


@job('shapes head', cost=40)
def titles(): tool('titles.py', G, ROM, D + '/shapes.pal', R + '/head/head.npz', D + '/title.bin', R + '/titles.h')


@job(SCENES + BUILT + CUT + 'numbers levels start shapes skies'.split(), cost=40)
def finish():
    for f in glob.glob(SHIP + '/known/*.known'): shutil.copy(f, R + '/objs')
    tool('objects.py', G, ROM, R + '/objs', '-finish', '-dirs=%s:%s' % (R + '/world', D), '-all=' + R + '/worldall', BUILT=R + '/built')
    tool('shades.py', D, T + '/levels.txt')


def crunch(*names):
    """the parts of these, packed with the codes that the PC found over all of the game (ship/lengths.bin)"""
    c('crunch', D, *names, env=dict(LENGTHS=SHIP + '/lengths.bin'), put=[SHIP + '/lengths.bin'] + [D + '/' + n + '.parts' for n in names], out=[D + '/' + n + '.pack' for n in names] + [D + '/codes.bin'])


for _k in range(GROUPS):
    @job(['finish', 'levels', 'numbers'] + CUT, 'small%d' % _k, 8)
    def _f(k=_k):
        W, N = R + '/world', R + '/newall'
        for l in ORDER[k::GROUPS]:
            c('squeeze', N, W, D, l, put=glob.glob(N + '/' + l + '.*') + glob.glob(W + '/' + l + '.*') + glob.glob(D + '/' + l + '.*'), out=[D + '/'])
            crunch(l)


@job('finish numbers', cost=8)
def packmaps():
    b, names = open(D + '/textures.bin', 'rb').read(), []
    for i in range(0, len(b), 680 * 64):
        names.append('textures%d' % (i // 680 // 64))
        open(D + '/' + names[-1] + '.parts', 'wb').write(b''.join(struct.pack('<II', 0x0D430800, 680) + b[j:j + 680] for j in range(i, min(len(b), i + 680 * 64), 680)))
    crunch(*names)


@job('skies', cost=8)
def packsky():
    for i in range(10):
        b = open(D + '/skies.%d' % (i // 5), 'rb').read()[i % 5 * 11840:][:11840]
        open(D + '/sky%d.parts' % i, 'wb').write(struct.pack('<II', 0x0C420000, len(b)) + b)
    crunch(*['sky%d' % i for i in range(10)])


@job('screens titles wipes', cost=8)
def packpages(): tool('pages.py', D); crunch('screens0', 'screens1', 'screens2', 'cake', 'title')


@job(cost=10)
def noises():
    for l in open(S + '/effects.txt'):
        if l.strip() and l[0] != '#':
            _, b, i, *t = l.split()
            for k in range(8 if t else 1):
                p = R + '/sound/sfx-%s-%d.log' % (b, int(i, 16) + k)
                if not os.path.exists(p): c('notelog', ROM, 'sfx', b, int(i, 16) + k, 6, p, out=[p], may=True)


for _k in range(GROUPS):
    @job('', 'effects%d' % _k, 20)
    def _f(k=_k): run(TREE + '/warm.py', 'effects', k, GROUPS, ROM, cwd=S)


@job(['effects%d' % k for k in range(GROUPS)] + ['noises'], cost=40)
def effects(): run(S + '/convert.py', ROM, 'effects', '0x6F50', cwd=S)


def song(n, *args):
    p = R + '/sound/song%d.log' % n
    c('notelog', ROM, 'song', n, 0, 480, p, out=[p]); run(S + '/convert.py', ROM, *args, cwd=S); os.remove(p)


for _n in SONGS:
    @job('', 'song%d' % _n, 30)
    def _f(n=_n): song(n, 'song', n, '0x7800', {26: 25000, 31: 17000, 32: 17000}.get(n, 28672))
for _n, _z in JINGLES:
    @job('', 'song%s' % _n, 10)
    def _f(n=_n, z=_z): song(int(n), 'jingle', n, z)


@job(['song%d' % n for n in SONGS] + ['song' + n for n, _ in JINGLES] + ['small%d' % k for k in range(GROUPS)] + 'effects packmaps packsky packpages head2 fonts heads mario talk start shapes finish wipes skies numbers levels screens titles'.split() + CUT, cost=20)
def rom():
    run(S + '/convert.py', ROM, 'finish', TREE + '/snd/driver.bin', D, R, R, '0x7800', cwd=S)
    tool('demos.py', 'raw', ROM, R + '/demo', D); tool('demos.py', 'pack', ROM, R + '/demo', D)
    shutil.copy(R + '/m.h', TREE + '/game/mariomodel.h')
    tool('assemble.py', D, SHIP + '/list.txt', SHIP + '/program.bin', R + '/out.sfc')


def do(name):
    """runs it; the files it has made or changed"""
    if name[:6] == 'trace.':        # web/trace.py: only when looking for what differs
        import trace_; JOBS[name] = [[], lambda: trace_.traced(R + '/trace.txt', JOBS[name[6:]][1]), 1]
    dirs(); was = seen(); JOBS[name][1](); now = seen()
    return [p for p in now if now[p] != was.get(p)]


def profiled(name):
    """do(), and where its time went, in ~/sm64sa1/prof/NAME (PROF=1 with web/node.mjs)"""
    import cProfile, pstats, io
    p = cProfile.Profile(); l = p.runcall(do, name); q = io.StringIO(); s = pstats.Stats(p, stream=q); s.sort_stats('tottime').print_stats(22); s.sort_stats('cumulative').print_stats(45)
    os.makedirs(R + '/prof', exist_ok=True); f = R + '/prof/' + name; open(f, 'w').write(q.getvalue()); return l + [f]


def seen():
    r = {}
    for top in (R, TREE + '/game', T):
        for d, ds, fs in os.walk(top):
            ds[:] = [q for q in ds if not (d == R and q in ('gba', 'ship')) and q != '__pycache__']
            for f in fs:
                try: s = os.stat(d + '/' + f)
                except FileNotFoundError: continue          # on the PC others are at work too
                r[d + '/' + f] = s.st_mtime_ns, s.st_size
    return r
