"""cachesim.py fetches.bin [last]: what W_Fetch caches of some shapes would cost on a recorded run."""
import sys
d = open(sys.argv[1], 'rb').read()
n = int(sys.argv[2]) if len(sys.argv) > 2 else 200000
d = d[-4 * n:]
F = [(d[i] | d[i + 1] << 8 | d[i + 2] << 16, d[i + 3]) for i in range(0, len(d) - 3, 4)]
FIX, BYTE = 380, 42


def cost(k):
    return FIX + BYTE * k


base = sum(cost(l) for _, l in F)
print('%d fetches, %d clk each' % (len(F), base // len(F)))


def sim(size, line, ways, hashed, skip=0):
    sets = size // line // ways
    tags = [[-1] * ways for _ in range(sets)]
    c = miss = 0
    for o, l in F:
        a = o // line
        b = (o + l - 1) // line
        if skip and l >= skip:
            c += cost(l)
            continue
        c += 40 + 3 * l
        while a <= b:
            t = tags[((a ^ a >> 5 ^ a >> 9) if hashed else a) % sets]
            if a in t:
                if t[0] != a:
                    t.remove(a)
                    t.insert(0, a)
            else:
                t.pop()
                t.insert(0, a)
                c += cost(line)
                miss += 1
            a += 1
    return c / base, miss / len(F)


for size in (512, 1024):
    for line in (8, 16, 32):
        for ways in (1, 2, 4):
            print(size, line, ways, *('%.3f/%.2f' % sim(size, line, ways, h) for h in (0, 1)), 'small only %.3f' % sim(size, line, ways, 1, 32)[0])
