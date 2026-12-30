"""pc.py [JOB...]: the jobs on the PC, several at a time, each in a process of its own (as many as JOBS says): HOME, TREE, ROMFILE, BIN are given"""
import os, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
if sys.argv[1:2] == ['-do']:
    import resource, jobs, shim
    n = len(jobs.do(sys.argv[2])); u = resource.getrusage(resource.RUSAGE_SELF); v = resource.getrusage(resource.RUSAGE_CHILDREN)
    print('%-9s %6.1f s cpu, %4d files; %s' % (sys.argv[2], u.ru_utime + v.ru_utime, n, ', '.join('%s %.1f' % q for q in sorted(shim.TIMES, key=lambda q: -q[1])[:3]))); sys.exit()
import jobs
want = set()
def add(n):
    if n not in want: want.add(n); [add(q) for q in jobs.JOBS[n][0]]
for n in sys.argv[1:] or jobs.JOBS: add(n) if not os.environ.get('ONLY') else want.add(n)
done, run, t = set(open('done.txt').read().split() if os.path.exists('done.txt') else []) & want, {}, time.time()      # done.txt: those before
while len(done) < len(want):
    for n in sorted(want - done - set(run), key=lambda n: -jobs.JOBS[n][2]):
        if len(run) < int(os.environ.get('JOBS', 6)) and all(q in done or q not in want for q in jobs.JOBS[n][0]): run[n] = subprocess.Popen([sys.executable, HERE + '/pc.py', '-do', n], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    time.sleep(.1)
    for n in list(run):
        if run[n].poll() is not None:
            o = run[n].communicate()[0].decode(); print(o.strip()[-600:] if run[n].returncode else o.strip()[:170], flush=True)
            if run[n].returncode: print('FAILED', n); want.discard(n); bad = True; [want.discard(q) for _ in range(20) for q in list(want) if any(r not in want for r in jobs.JOBS[q][0])]; del run[n]; continue
            done.add(n); del run[n]; print(n, file=open('done.txt', 'a'))
print('%.0f s' % (time.time() - t))
