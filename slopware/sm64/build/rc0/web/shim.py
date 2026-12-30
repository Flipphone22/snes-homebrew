"""Pyodide has no processes: pools that work one after the other; run() is `python3 tool.py args`; c() is a C tool"""
import sys, types, os, runpy, time, io, contextlib
import multiprocessing, subprocess
import concurrent.futures

# since 3.12 Python's sum() of floats corrects what adding loses; what made RC0 was 3.10, which just adds
import builtins, functools, operator
if sys.version_info >= (3, 12): builtins.sum = lambda it, /, start=0: functools.reduce(operator.add, it, start)


class Pool:
    def __init__(self, *a, **k): pass
    def __enter__(self): return self
    def __exit__(self, *a): pass
    def map(self, f, l, chunksize=1): return [f(x) for x in l]
    def imap(self, f, l, chunksize=1): return (f(x) for x in l)
    imap_unordered = imap
    def starmap(self, f, l, chunksize=1): return [f(*x) for x in l]


class Ex(Pool):
    def map(self, f, *l, **k): return [f(*x) for x in zip(*l)]


class Ctx:
    Pool = Pool


multiprocessing.Pool = Pool
multiprocessing.get_context = lambda *a: Ctx()
concurrent.futures.ProcessPoolExecutor = Ex
_run = subprocess.run


def _sub(cmd, **k):
    if cmd[0] != sys.executable: return _run(cmd, **k)
    run(cmd[1], *cmd[2:], cwd=os.getcwd())


subprocess.run = _sub
TIMES = []
KEEP = {}       # tools/fast.py


def run(tool, *args, env={}, cwd='/tree'):
    argv, path, e, mods, was = sys.argv, list(sys.path), dict(os.environ), set(sys.modules), os.getcwd()
    os.environ.update(env); sys.argv = [tool, *map(str, args)]; os.chdir(cwd); sys.path.insert(0, os.path.dirname(os.path.abspath(tool)))
    t, said = time.time(), io.StringIO()
    try:
        with contextlib.redirect_stdout(said): runpy.run_path(tool, run_name='__main__')
    except SystemExit as x:
        if x.code: raise RuntimeError('%s: %s; %s' % (tool, x.code, said.getvalue().replace('^', '').replace('  ', '')[-700:]))
    finally:
        sys.argv, sys.path[:] = argv, path; os.environ.clear(); os.environ.update(e); os.chdir(was)
        for m in set(sys.modules) - mods:
            f = getattr(sys.modules[m], '__file__', None) or ''
            if '/tools/' in f and 'site-packages' not in f: del sys.modules[m]
    TIMES.append((os.path.basename(tool) + ' ' + ' '.join(map(str, args))[-20:], round(time.time() - t, 1)))


def c(tool, *args, env={}, put=(), out=(), may=False):
    """put: files that it reads and that are no arguments; out: what it makes: files, or folders with / at the end. may: it may fail"""
    t, args = time.time(), [str(x) for x in args]
    if sys.platform == 'emscripten':
        import js
        from pyodide.ffi import to_js
        r = js.runC(tool, to_js(args), to_js(['%s=%s' % (k, v) for k, v in env.items()]), to_js([str(p) for p in put]), to_js(list(out)))
        if r and not may: raise RuntimeError('%s %s: %s' % (tool, ' '.join(args), r))
    else:
        r = _run([os.environ['BIN'] + '/' + tool, *args], env={**os.environ, **{k: str(v) for k, v in env.items()}}, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode and not may: raise RuntimeError('%s %s: %d %s' % (tool, ' '.join(args), r.returncode, r.stdout[-300:]))
    TIMES.append((tool + ' ' + ' '.join(args)[-20:], round(time.time() - t, 1)))
