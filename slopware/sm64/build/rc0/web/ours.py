"""ours.py: the source as it is for the USA cartridge"""
import re
WHICH = re.compile(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)')
MODEL = re.compile(r'\s*(\{\{\{\s*-?\w+\s*,|COL_VERTEX\(|COL_TRI(_SPECIAL)?\(|gsSP1Triangle\(|gsSP2Triangles\()')
def ours(t):
    """models and collision that only the other releases have go: they are in no cartridge of ours. The rest of their lines stays: some tools read it, and RC0 was made so"""
    out, st = [], []                    # each: [ours to know, one was taken, this one is]
    for l in re.split(r'(?<=\n)', t):
        g = WHICH.match(l)
        if g:
            k, c = g.group(1), re.sub(r'//.*|/\*.*?\*/', '', g.group(2)).strip()
            if k in ('if', 'ifdef', 'ifndef', 'elif'):
                e = 'defined(%s)' % c if k in ('ifdef', 'ifndef') else c; know = 'VERSION_' in e and not re.sub(r'defined\s*\(?\s*VERSION_\w+\s*\)?|\|\||&&|!|[()\s]', '', e)
                v = bool(eval(re.sub(r'defined\s*\(?\s*VERSION_(\w+)\s*\)?', lambda h: str(h.group(1) == 'US'), e).replace('||', ' or ').replace('&&', ' and ').replace('!', ' not ').strip())) if know else None
                if k == 'ifndef' and know: v = not v
            if k in ('if', 'ifdef', 'ifndef'): st.append([know, v, v if know else True])
            elif k == 'elif' and st:
                if st[-1][0] and know: st[-1] = [True, st[-1][1] or v, v and not st[-1][1]]
                else: st[-1] = [False, False, True]
            elif k == 'else' and st and st[-1][0]: st[-1][2] = not st[-1][1]
            elif k == 'endif' and st: st.pop()
            out.append(l); continue
        if all(q[2] for q in st) or not MODEL.match(l): out.append(l)
    return ''.join(out)
