"""pace.py: what each job costs and how the run's time goes with it, measured (pace-7workers.txt), as the constants in web/page.js"""
import re, json
p = json.load(open('web/pack/plan.json')); J = [(int(m.group(1)), m.group(2), float(m.group(3))) for l in open('pace-7workers.txt', encoding='utf8') for m in [re.match(r' *(\d+) s  (\w+) ([\d.]+) s$', l)] if m and m.group(2) in p]
cost = {n: max(.2, round(s, 1)) for _, n, s in J}; assert set(cost) == set(p)
end, tot = J[-1][0], sum(cost.values()); running = []
def share(t): return sum(cost[n] * (1 if t >= e else max(0, min(.95, (t - e + s) / s))) for e, n, s in J) / tot
c = [(0, 0)] + [(round(share(k / 20 * end), 3), k / 20) for k in range(1, 20)] + [(1, 1)]
s = open('web/page.js', encoding='utf8').read(); s = re.sub(r'const COST = .*\n', lambda m: 'const COST = ' + json.dumps(cost, separators=(',', ':')) + ', PACE = ' + json.dumps(c, separators=(',', ':')) + ';\n', s); open('web/page.js', 'w', encoding='utf8', newline='\n').write(s); print(c)
