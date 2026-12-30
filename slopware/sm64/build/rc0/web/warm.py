"""warm.py WHAT K N ...: a share of what a tool keeps (its pictures, its samples), so that several can work at it"""
import json, os, sys
what, k, n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); here = os.path.dirname(os.path.abspath(__file__))
if what == 'cutouts':
    sys.argv = ['cutouts.py'] + sys.argv[4:]; sys.path.insert(0, here + '/tools')
    os.environ['WARM'] = '%d,%d' % (k, n) if n else 'list'
    import cutouts
    cutouts.main()
else:
    sys.path.insert(0, here + '/tools/sound')
    import pickle, instr, notes, samples
    S = samples.load(sys.argv[4]); ship = os.path.expanduser('~/sm64sa1/ship/made.json')
    for key, rate, sec, mid in json.load(open(ship))[k::n]: instr.make(S[key], samples.pcm(S[key]), rate, sec, mid)
