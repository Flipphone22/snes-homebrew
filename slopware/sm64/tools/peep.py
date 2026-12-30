#!/usr/bin/env python3
"""peep.py in.s out.s [asm.S...]: optimizes the assembly the compiler made of the whole program

The compiler keeps moving values between the registers and the direct page. This follows, through
every function, which value each register, each byte of __rc0-31 and each byte of a function's own
static stack holds, and which of them are still needed (across calls too), and drops or cheapens
instructions accordingly. The software stack's bounds checks go as well (--checks keeps them).

A function with an instruction or a flow this does not know is left as it is. asm.S: hand-written
sources, whose calls into the compiled code count as unknown callers."""
import hashlib
import multiprocessing
import os
import pickle
import re
import sys
import time

# ---------------------------------------------------------------- places: bits of a mask
A0, A1, X0, X1, Y0, Y1, N, Z, C, V, M, XM = range(12)
RC = 12
GLOBALS = RC + 32
ALL = (1 << GLOBALS) - 1
FLAGS = 1 << N | 1 << Z | 1 << C | 1 << V
NZ = 1 << N | 1 << Z
MODES = 1 << M | 1 << XM
REG = {'a': (A0, A1), 'x': (X0, X1), 'y': (Y0, Y1)}
KEPT = sum(1 << (RC + i) for i in [0, 1] + list(range(22, 32)))      # calls keep these

BRANCH = {'bcc': C, 'bcs': C, 'beq': Z, 'bne': Z, 'bmi': N, 'bpl': N, 'bvc': V, 'bvs': V}
INVERSE = {'bcc': 'bcs', 'bcs': 'bcc', 'beq': 'bne', 'bne': 'beq', 'bmi': 'bpl', 'bpl': 'bmi', 'bvc': 'bvs', 'bvs': 'bvc'}
LOAD = {'lda': 'a', 'ldx': 'x', 'ldy': 'y'}
STORE = {'sta': 'a', 'stx': 'x', 'sty': 'y', 'stz': None}
MOVE = {'tax': 'ax', 'tay': 'ay', 'txa': 'xa', 'tya': 'ya', 'txy': 'xy', 'tyx': 'yx'}
MOVES = {(v[0], v[1]): k for k, v in MOVE.items()}
ALU = {'adc', 'sbc', 'and', 'ora', 'eor'}
COMPARE = {'cmp': 'a', 'cpx': 'x', 'cpy': 'y'}
SHIFT = {'asl', 'lsr', 'rol', 'ror', 'inc', 'dec'}
ENDS = ('bra', 'brl', 'rtl', 'stp')
FOLLOWED = ('rc', 'own', 'stk')
STEP = {'inx': 'x', 'dex': 'x', 'iny': 'y', 'dey': 'y'}
PUSH = {'pha': 'a', 'phx': 'x', 'phy': 'y'}
PULL = {'pla': 'a', 'plx': 'x', 'ply': 'y'}

# what hand-written and library routines read; the others may read everything
R = lambda *n: sum(3 << (RC + i) for i in n)
AXY = 0x3f
READS = {'FixedMul': AXY | R(2), 'FixedMulAngle': AXY | R(2), '__mulsi3': AXY | R(2), '__divsi3': AXY | R(2),
         '__udivsi3': AXY | R(2), '__umodsi3': AXY | R(2), '__modsi3': AXY | R(2), 'FixedDivCore': AXY | R(2),
         'FixedMul3216': AXY, '__mulhi3': AXY}


class Unknown(Exception):
    pass


class Ins:
    __slots__ = ('op', 'x', 'kind', 'arg', 'index', 'note')

    def __init__(self, op, x='', note=''):
        self.op = op
        self.x = x
        self.note = note            # 'spill': the compiler's; 'frame': moves the stack pointer for good
        self.kind, self.arg, self.index = operand(op, x)

    def text(self, mode):
        """The width of an immediate is only told by the mode: say it"""
        x = self.x
        if self.kind == '#' and re.match(r'\d+$', self.arg) and self.op not in ('sep', 'rep'):
            q = LOAD.get(self.op) or COMPARE.get(self.op) or 'a'
            x = ('#mos16(%s)' if mode[0 if q == 'a' else 1] else '#%s') % self.arg
        elif self.kind == 'own' and self.arg[0] == 'slot':
            x = '%d,s' % (self.arg[1] + 1 + mode[3])
        return '\t%s\t%s' % (self.op, x) if x else '\t' + self.op


RC_ = re.compile(r'__rc(\d+)$')
SSTK = re.compile(r'mos(8|16|24)\((\.L[\w.]*_sstk)(?:\+(\d+))?\)$')


def operand(op, x):
    """(kind, what, index register): '' none, '#' immediate, 'rc', 'own' (static stack), '[' and '('
    through __rc, 'stk' what was pushed, 'mem' other memory, 'io' a fixed address, 'to' a label or function"""
    if not x:
        return '', None, None
    if op in BRANCH or op in ('bra', 'brl', 'jsl', 'jsr', 'jml', 'jmp'):
        return 'to', x, None
    if x[0] == '#':
        if '__rc' in x or 'sstk' in x:
            raise Unknown(op + ' ' + x)
        return '#', x[1:], None
    m = re.match(r'\[__rc(\d+)\](,y)?$', x)
    if m:
        return '[', int(m.group(1)), 'y' if m.group(2) else None
    m = re.match(r'\(__rc(\d+)\)(,y)?$', x)
    if m:
        return '(', int(m.group(1)), 'y' if m.group(2) else None
    m = RC_.match(x)
    if m:
        return 'rc', int(m.group(1)), None
    if x[:4] == 'slot':
        return 'own', ('slot', int(x[4:])), None
    m = SSTK.match(x)
    if m:
        return 'own', (m.group(2), int(m.group(3) or 0)), None
    if '__rc' in x or 'sstk' in x:
        raise Unknown(op + ' ' + x)
    index = None
    if x[-2:] in (',x', ',y'):
        index = x[-1]
        x = x[:-2]
    m = re.match(r'mos[\w]*\((.*)\)$', x)
    if m:
        return 'io' if re.match(r'[\d+\- ]+$', m.group(1)) and not index else 'mem', x, index
    if re.match(r'\d+$', x) and (index or int(x) > 65535):        # game/objects.h, FILM: a fixed place far away
        return 'mem', x, index
    if re.match(r'\d+,s$', x):
        return 'stk', int(x[:-2]), None
    raise Unknown(op + ' ' + x)


class Function:
    def __init__(self, name):
        self.name = name
        self.code = []          # Ins, or a label as str
        self.good = True
        self.why = ''
        self.effects = {}
        self.number = ''
        self.known = self.wanted = None
        self.v = True           # whether V is tested in it
        self.own = {}           # static stack bytes: their bits
        self.head = []
        self.tail = []

    def bit(self, sym, off):
        return self.own.setdefault((sym, off), GLOBALS + len(self.own))


def modes(f):
    """Each instruction's (A is 16 bits, X and Y are), or Unknown"""
    code = f.code
    where = {c: i for i, c in enumerate(code) if isinstance(c, str)}
    at = [None] * len(code)
    work = [(0, (True, True, (), 0))]
    while work:
        i, s = work.pop()
        while True:
            if i >= len(code):
                raise Unknown('runs off its end')
            c = code[i]
            j = i
            while j < len(code) and isinstance(code[j], str):
                j += 1
            if j < len(code) and code[j].op == 'stp':               # the end, however it is reached
                at[i:j + 1] = [(True, True, (), 0)] * (j + 1 - i)
                break
            if at[i] is not None:
                if at[i] != s:
                    raise Unknown('modes differ at %s: %s, %s; %s' % (c if isinstance(c, str) else c.text((1, 1)), at[i], s, [x if isinstance(x, str) else x.text((1, 1)) for x in code[max(i - 8, 0):i + 5]]))
                break
            at[i] = s
            c = code[i]
            if isinstance(c, str):
                i += 1
                continue
            o = c.op
            if o in ('sep', 'rep'):
                k = int(c.arg)
                if k & ~48:
                    raise Unknown(o + c.x)
                s = (s[0] if not k & 32 else o == 'rep', s[1] if not k & 16 else o == 'rep', s[2], s[3])
            elif c.note == 'frame':
                pass
            elif o == 'php':
                s = (s[0], s[1], s[2] + (s[:2],), s[3] + 1)
            elif o == 'plp':
                if not s[2] or not isinstance(s[2][-1], tuple):
                    raise Unknown('plp of something else')
                s = s[2][-1] + (s[2][:-1], s[3] - 1)
            elif o in PUSH or o == 'pei':
                n = 1 + (s[0] if PUSH.get(o) == 'a' else o == 'pei' or s[1])
                s = (s[0], s[1], s[2] + (n,), s[3] + n)
            elif o in PULL:
                n = 1 + (s[0] if PULL[o] == 'a' else s[1])
                if not s[2] or s[2][-1] != n:
                    raise Unknown(o + ' of something else')
                s = (s[0], s[1], s[2][:-1], s[3] - n)
            elif o in ('jsl',):
                if not (s[0] and s[1]):
                    raise Unknown('call with 8 bits')
            elif o == 'stp':
                break
            elif o == 'rtl':
                if s != (True, True, (), 0):
                    raise Unknown('returns with 8 bits')
                break
            elif o in BRANCH:
                work.append((where[c.arg], s))
            elif o in ('bra', 'brl'):
                i = where[c.arg]
                continue
            elif o in ('jml', 'jmp', 'jsr', 'rts'):
                raise Unknown(o)
            i += 1
    return at


def pushed(f, i):
    return f.bit('push', i)


def span(f, c, wide, depth):
    """The bits of the bytes at an operand of a FOLLOWED kind"""
    if c.kind == 'stk':
        if depth - c.arg - wide < 0:
            raise Unknown(c.x + ' is not what was pushed')
        return [pushed(f, depth - c.arg - k) for k in range(1 + wide)]
    if c.kind == 'rc':
        if c.arg + wide > 31:
            raise Unknown(c.x)
        return [RC + c.arg + k for k in range(1 + wide)]
    return [f.bit(c.arg[0], c.arg[1] + k) for k in range(1 + wide)]


def mask(bits):
    m = 0
    for b in bits:
        m |= 1 << b
    return m


def pointer(c):
    """What working out the address reads"""
    m = 0
    if c.kind == '[':
        m = 7 << (RC + c.arg)
    elif c.kind == '(':
        m = 3 << (RC + c.arg)
    if c.index:
        m |= mask(REG[c.index]) | 1 << XM
    return m


def effect(f, c, mode, calls):
    """(reads, certain writes, whether it does more than write those)"""
    if c.op == 'jsl':
        use, through = calls(c.arg)
        return use, ALL & ~through, True
    key = c.op, c.x, mode[0], mode[1], mode[3], c.note == 'frame'
    e = f.effects.get(key)
    if e is None:
        e = f.effects[key] = effect_(f, c, mode)
    return e


def effect_(f, c, mode):
    wide, wx = mode[0], mode[1]
    o = c.op
    a = mask(REG['a'][:1 + wide])
    if o in LOAD:
        r = LOAD[o]
        w = wide if r == 'a' else wx
        reads = pointer(c) | 1 << (M if r == 'a' else XM)
        if c.kind in FOLLOWED:
            reads |= mask(span(f, c, w, mode[3]))
        return reads, mask(REG[r][:1 + w]) | NZ, c.kind == 'io'
    if o in STORE:
        r = STORE[o]
        w = wide if r in ('a', None) else wx
        reads = pointer(c) | 1 << (M if r in ('a', None) else XM) | (mask(REG[r][:1 + w]) if r else 0)
        if c.kind in FOLLOWED:
            return reads, mask(span(f, c, w, mode[3])), False
        return reads, 0, True
    if o in MOVE:
        s, d = MOVE[o]
        w = wide if d == 'a' else wx
        ws = wx if s in 'xy' else True
        return mask(REG[s][:1 + (w and ws)]) | MODES, mask(REG[d][:1 + w]) | NZ, False
    if o in ALU or o in COMPARE or o == 'bit':
        r = COMPARE.get(o, 'a')
        w = wide if r == 'a' else wx
        reads = pointer(c) | mask(REG[r][:1 + w]) | 1 << (M if r == 'a' else XM)
        if o in ('adc', 'sbc'):
            reads |= 1 << C
        if c.kind in FOLLOWED:
            reads |= mask(span(f, c, w, mode[3]))
        writes = NZ
        if o in ALU:
            writes |= mask(REG['a'][:1 + w])
        if o in ('adc', 'sbc') or o in COMPARE:
            writes |= 1 << C
        if o in ('adc', 'sbc') or o == 'bit' and c.kind != '#':
            writes |= 1 << V
        return reads, writes, c.kind == 'io'
    if o in SHIFT:
        carry = 1 << C if o in ('asl', 'lsr', 'rol', 'ror') else 0
        reads = 1 << M | (1 << C if o in ('rol', 'ror') else 0)
        if not c.kind:
            return reads | a, a | NZ | carry, False
        if c.kind in FOLLOWED:
            b = mask(span(f, c, wide, mode[3]))
            return reads | b, b | NZ | carry, False
        return reads | pointer(c), NZ | carry, True
    if o in STEP:
        b = mask(REG[STEP[o]][:1 + wx])
        return b | 1 << XM, b | NZ, False
    if o == 'xba':
        return 3, 3 | NZ, False
    if o in ('clc', 'sec'):
        return 0, 1 << C, False
    if o == 'clv':
        return 0, 1 << V, False
    if o in ('sep', 'rep'):
        k = int(c.arg)
        w = (1 << M if k & 32 else 0) | (1 << XM if k & 16 else 0)
        if k & 16 and o == 'sep':
            w |= 1 << X1 | 1 << Y1
        return 0, w, False
    if o in PUSH:
        r = PUSH[o]
        w = wide if r == 'a' else wx
        return mask(REG[r][:1 + w]) | 1 << (M if r == 'a' else XM), mask(pushed(f, mode[3] + k) for k in range(1 + w)), True
    if o in PULL and c.note == 'frame':
        return 1 << XM, mask(REG[PULL[o]]) | NZ, True
    if o in PULL:
        r = PULL[o]
        w = wide if r == 'a' else wx
        return 1 << (M if r == 'a' else XM) | mask(pushed(f, mode[3] - 1 - k) for k in range(1 + w)), mask(REG[r][:1 + w]) | NZ, True
    if o == 'php':
        return FLAGS & ~(0 if f.v else 1 << V) | MODES, 1 << pushed(f, mode[3]), True
    if o == 'plp':
        return 1 << pushed(f, mode[3] - 1), FLAGS | MODES, True
    if o == 'tsc':
        return 1 << M, 3 | NZ, False
    if o == 'tcs':
        return 3, 0, True
    if o == 'phd':
        return 0, 0, True
    if o == 'pei':
        if c.kind != '(' or c.index:
            raise Unknown('pei')
        return 3 << (RC + c.arg), mask(pushed(f, mode[3] + k) for k in range(2)), True
    if o in BRANCH:
        return 1 << BRANCH[o], 0, True
    if o in ('bra', 'brl', 'nop', 'stp'):
        return 0, 0, True
    raise Unknown(o)


def blocks(f):
    """[start, end, successors' indexes], in order; the place of a label"""
    code = f.code
    starts = {0}
    where = {}
    for i, c in enumerate(code):
        if isinstance(c, str):
            starts.add(i)
            where[c] = i
        elif c.op in BRANCH or c.op in ENDS:
            starts.add(i + 1)
    starts = sorted(s for s in starts if s < len(code))
    number = {s: k for k, s in enumerate(starts)}
    result = []
    for k, s in enumerate(starts):
        e = starts[k + 1] if k + 1 < len(starts) else len(code)
        last = code[e - 1]
        nexts = []
        if isinstance(last, str) or last.op not in ENDS:
            if k + 1 < len(starts):
                nexts.append(k + 1)
        if not isinstance(last, str) and (last.op in BRANCH or last.op in ('bra', 'brl')):
            nexts.append(number[where[last.arg]])
        result.append((s, e, nexts))
    return result


def reachable(bl):
    seen = {0}
    work = [0]
    while work:
        for n in bl[work.pop()][2]:
            if n not in seen:
                seen.add(n)
                work.append(n)
    return seen


def solve(bl, step, end):
    """Backwards to a fixed point: step(block, mask after) = mask before; end: the mask at rtl"""
    before = [0] * len(bl)
    prev = [[] for _ in bl]
    for k, b in enumerate(bl):
        for n in b[2]:
            prev[n].append(k)
    work = list(range(len(bl)))
    queued = set(work)
    while work:
        k = work.pop()
        queued.discard(k)
        out = end if not bl[k][2] else 0
        for n in bl[k][2]:
            out |= before[n]
        new = step(k, out)
        if new != before[k]:
            before[k] = new
            for p in prev[k]:
                if p not in queued:
                    queued.add(p)
                    work.append(p)
    return before


# ---------------------------------------------------------------- what functions need and leave
class Program:
    def __init__(self, functions, outside, returned=None):
        self.strict = returned is None          # follow the flags through php, to find who returns some
        self.returned = returned
        self.f = functions
        self.use = {n: 0 for n in functions}
        self.through = {n: 0 for n in functions}
        self.outside = outside
        for n, f in functions.items():
            if not f.good:
                self.use[n], self.through[n] = ALL, ALL

    def calls(self, name):
        if name in self.use:
            return self.use[name] | MODES, self.through[name] & (ALL if self.strict else ~FLAGS)
        return READS.get(name, ALL & ~FLAGS) | MODES | KEPT, ALL

    def prepare(self, f):
        """Per block, the effects; calls are kept by name"""
        at = modes(f)
        bl = blocks(f)
        seen = reachable(bl)
        eff = []
        for i, c in enumerate(f.code):
            if isinstance(c, str) or at[i] is None:
                eff.append(None)
            elif c.op == 'rtl':
                eff.append(('rtl',))
            elif c.op == 'jsl':
                eff.append(('jsl', c.arg))
            else:
                x = effect(f, c, at[i], None)
                if self.strict and c.op in ('php', 'plp') and not (c.op == 'php' and self.looked_at(f, at, i)):
                    x = x[0] & ~FLAGS, x[1] & ~FLAGS, x[2]
                eff.append(x)
        return at, bl, seen, eff

    def looked_at(self, f, at, i):
        """are the flags that php i pushes read where they lie (a truth that a call returned in the carry)?"""
        depth = at[i][3]
        for j in range(i + 1, len(f.code)):
            c = f.code[j]
            if isinstance(c, str) or at[j] is None:
                continue
            if at[j][3] <= depth:
                return False
            if c.kind == 'stk' and c.arg <= at[j][3] - depth <= c.arg + 1:
                return True
        return False

    def step(self, bl, eff, kills_only):
        calls = self.calls
        parts = []
        for s, e, _ in bl:
            parts.append([x for x in reversed(eff[s:e]) if x is not None and x[0] != 'rtl'])

        def go(k, m):
            for x in parts[k]:
                if x[0] == 'jsl':
                    use, through = calls(x[1])
                    m = (m & (through | ~ALL)) | (0 if kills_only else use)
                else:
                    m = (m & ~x[1]) | (0 if kills_only else x[0])
            return m
        return go

    def summarize(self):
        self.ready = {}
        for n, f in self.f.items():
            if f.good:
                try:
                    self.ready[n] = self.prepare(f)
                except Unknown as e:
                    f.good, f.why = False, str(e)
                    self.use[n], self.through[n] = ALL, ALL
        callers = {}
        for n, (at, bl, seen, eff) in self.ready.items():
            for x in eff:
                if x and x[0] == 'jsl':
                    callers.setdefault(x[1], set()).add(n)
        work = list(self.ready)
        queued = set(work)
        while work:
            n = work.pop()
            queued.discard(n)
            at, bl, seen, eff = self.ready[n]
            use = (solve(bl, self.step(bl, eff, False), 0)[0] if bl else 0) & ALL & ~(1 << V)       # php's
            thr = (solve(bl, self.step(bl, eff, True), ALL)[0] if bl else 0) & ALL
            if (use, thr) != (self.use[n], self.through[n]):
                self.use[n], self.through[n] = use, thr
                for c in callers.get(n, ()):
                    if c not in queued:
                        queued.add(c)
                        work.append(c)
        # what is needed when a function returns
        self.after = {n: (ALL & ~FLAGS if n in self.outside else MODES | KEPT) for n in self.f}
        for n, f in self.f.items():
            if not f.good:
                for c in f.code:
                    if not isinstance(c, str) and c.op in ('jsl', 'jml', 'jmp') and c.x in self.after:
                        self.after[c.x] = ALL
        work = list(self.ready)
        queued = set(work)
        while work:
            n = work.pop()
            queued.discard(n)
            at, bl, seen, eff = self.ready[n]
            live = solve(bl, self.step(bl, eff, False), self.after[n])
            for k, (s, e, nexts) in enumerate(bl):
                if k not in seen:
                    continue
                m = self.after[n] if not nexts else 0
                for q in nexts:
                    m |= live[q]
                for x in reversed(eff[s:e]):
                    if x is None or x[0] == 'rtl':
                        continue
                    if x[0] == 'jsl':
                        g = x[1]
                        w = m & ALL if self.strict else m & (ALL & ~FLAGS | self.returned.get(g, 0))
                        if g in self.after and w & ~self.after[g]:
                            self.after[g] |= w
                            if g in self.ready and g not in queued:
                                queued.add(g)
                                work.append(g)
                        use, through = self.calls(g)
                        m = (m & (through | ~ALL)) | use
                    else:
                        m = (m & ~x[1]) | x[0]


# ---------------------------------------------------------------- the values places hold
def constant(text, k):
    m = re.match(r'(\d+)$', text)
    if m:
        return ('c', int(text) >> (8 * k) & 255)
    return ('s', text, k)


class State:
    """v: place -> value; nz: the value N and Z tell of; c: the carry, if known"""
    __slots__ = ('v', 'nz', 'c', 'uids')

    def __init__(self, v, nz=None, c=None, uids=()):
        self.v, self.nz, self.c = v, nz, c
        self.uids = set(uids)       # whose values may be about

    def copy(self):
        return State(dict(self.v), self.nz, self.c, self.uids)

    def fresh(self, uid, places):
        """places get new values of instruction uid; older ones of the same name are renamed"""
        v = self.v
        if uid in self.uids:
            for p, x in v.items():
                if x[1] == uid and x[0] in ('i', 'o'):
                    v[p] = ('o', uid, p)
            if self.nz and any(x[1] == uid and x[0] in ('i', 'o') for x in self.nz):
                self.nz = None
        else:
            self.uids.add(uid)
        for p in places:
            v[p] = ('i', uid, p)


def get(s, bits):
    return tuple(s.v.get(b, ('?', b)) for b in bits)


def known(vals):
    return all(x[0] == 'c' for x in vals)


def number(vals):
    return sum(x[1] << (8 * k) for k, x in enumerate(vals))


def source(f, s, c, wide, mode):
    """The value of an operand, if it is one that is followed"""
    if c.kind == '#':
        return tuple(constant(c.arg, k) for k in range(1 + wide))
    if c.kind in FOLLOWED:
        return get(s, span(f, c, wide, mode[3]))
    return None


def run(f, s, c, uid, mode, calls):
    """The state after an instruction"""
    wide, wx = mode[0], mode[1]
    o = c.op
    v = s.v
    if o in LOAD or o in MOVE:
        if o in LOAD:
            d = LOAD[o]
            w = wide if d == 'a' else wx
            x = source(f, s, c, w, mode)
        else:
            r, d = MOVE[o]
            w = wide if d == 'a' else wx
            x = get(s, REG[r][:1 + w])
        to = REG[d][:1 + w]
        if x is None:
            s.fresh(uid, to)
            x = get(s, to)
        for p, y in zip(to, x):
            v[p] = y
        s.nz = x
        return
    if o in STORE:
        if c.kind in FOLLOWED:
            r = STORE[o]
            w = wide if r in ('a', None) else wx
            x = get(s, REG[r][:1 + w]) if r else (('c', 0),) * (1 + w)
            for p, y in zip(span(f, c, w, mode[3]), x):
                v[p] = y
        return
    if o in ('clc', 'sec'):
        s.c = int(o == 'sec')
        return
    if o in ('sep', 'rep'):
        if int(c.arg) & 16 and o == 'sep':
            v[X1] = v[Y1] = ('c', 0)
        return
    if o in PUSH:
        w = wide if o == 'pha' else wx
        x = get(s, REG[PUSH[o]][:1 + w])
        for k, y in enumerate(x):
            v[pushed(f, mode[3] + w - k)] = y
        return
    if o in PULL and c.note != 'frame':
        w = wide if o == 'pla' else wx
        x = get(s, [pushed(f, mode[3] - 1 - k) for k in range(1 + w)])
        for p, y in zip(REG[PULL[o]], x):
            v[p] = y
        s.nz = x
        return
    if o == 'pei':
        for k in range(2):
            v[pushed(f, mode[3] + 1 - k)] = get(s, [RC + c.arg + k])[0]
        return
    if o == 'php':
        s.fresh(uid, [pushed(f, mode[3])])
        return
    if o == 'tsc':
        s.fresh(uid, REG['a'])
        s.nz = get(s, REG['a'])
        return
    if o in ('tcs', 'phd') or o in ('bra', 'brl', 'nop', 'clv', 'stp') or o in BRANCH:
        return
    if o in COMPARE:
        s.nz = None
        s.c = None
        r = COMPARE[o]
        w = wide if r == 'a' else wx
        x = source(f, s, c, w, mode)
        if x is not None and known(x) and number(x) == 0:
            s.nz = get(s, REG[r][:1 + w])
            s.c = 1
        elif x is not None and known(x) and known(get(s, REG[r][:1 + w])):
            n = number(get(s, REG[r][:1 + w])) - number(x)
            s.nz = tuple(('c', n >> (8 * k) & 255) for k in range(1 + w))
            s.c = int(n >= 0)
        elif x is not None and x == get(s, REG[r][:1 + w]):
            s.nz = (('c', 0),) * (1 + w)
            s.c = 1
        return
    if o == 'xba':
        v[A0], v[A1] = v.get(A1, ('?', A1)), v.get(A0, ('?', A0))
        s.nz = (v[A0],)
        return
    if o == 'jsl':
        use, through = calls(c.arg)
        lost = [b for b in range(RC) if b not in (M, XM)] + [RC + i for i in range(2, 22)]
        s.fresh(uid, [b for b in lost if b not in (N, Z, C, V)])
        s.nz = s.c = None
        return
    if o in ALU:
        to = REG['a'][:1 + wide]
        a = get(s, to)
        x = source(f, s, c, wide, mode)
        carry = s.c
        r = None
        if x is not None:
            if o == 'and':
                r = [p if q == ('c', 255) else q if p == ('c', 255) else ('c', 0) if ('c', 0) in (p, q)
                     else ('c', p[1] & q[1]) if p[0] == q[0] == 'c' else p if p == q else None for p, q in zip(a, x)]
            elif o in ('ora', 'eor'):
                r = [p if q == ('c', 0) else q if p == ('c', 0) else
                     ('c', p[1] | q[1] if o == 'ora' else p[1] ^ q[1]) if p[0] == q[0] == 'c' else
                     (p if o == 'ora' else ('c', 0)) if p == q else None for p, q in zip(a, x)]
            elif carry is not None and known(a) and known(x):
                size = 256 if not wide else 65536
                n = number(a) + (number(x) if o == 'adc' else size - 1 - number(x)) + carry
                r = [('c', n >> (8 * k) & 255) for k in range(1 + wide)]
                carry = int(n >= size)
            elif o == 'adc' and carry == 0 and known(x) and number(x) == 0:
                r = list(a)
            elif o == 'sbc' and carry == 1 and known(x) and number(x) == 0:
                r = list(a)
            else:
                carry = None
        else:
            carry = None
        if o in ('adc', 'sbc'):
            s.c = carry
        new = [p for k, p in enumerate(to) if r is None or r[k] is None]
        s.fresh(uid, new)
        for k, p in enumerate(to):
            if p not in new:
                v[p] = r[k]
        s.nz = get(s, to)
        return
    if o == 'bit':
        s.nz = None
        return
    if o in SHIFT:
        carry = s.c
        if o in ('asl', 'lsr', 'rol', 'ror'):
            s.c = None
        if not c.kind or c.kind in FOLLOWED:
            to = span(f, c, wide, mode[3]) if c.kind else REG['a'][:1 + wide]
            x = get(s, to)
            top = 128 << (8 * wide)
            if known(x) and (o not in ('rol', 'ror') or carry is not None):
                n = number(x)
                if o in ('asl', 'rol'):
                    s.c = int(bool(n & top))
                    n = n << 1 | (carry if o == 'rol' else 0)
                elif o in ('lsr', 'ror'):
                    s.c = n & 1
                    n = n >> 1 | (top if o == 'ror' and carry else 0)
                else:
                    n += 1 if o == 'inc' else -1
                for k, p in enumerate(to):
                    v[p] = ('c', n >> (8 * k) & 255)
            else:
                s.fresh(uid, to)
            s.nz = get(s, to)
        else:
            s.nz = None
        return
    if o in STEP and known(get(s, REG[STEP[o]][:1 + wx])):
        to = REG[STEP[o]][:1 + wx]
        n = number(get(s, to)) + (1 if o[0] == 'i' else -1)
        for k, p in enumerate(to):
            v[p] = ('c', n >> (8 * k) & 255)
        s.nz = get(s, to)
        return
    if o in STEP or o in PULL:
        r = STEP.get(o) or PULL[o]
        w = wide if r == 'a' else wx
        s.fresh(uid, REG[r][:1 + w])
        s.nz = get(s, REG[r][:1 + w])
        return
    if o == 'plp':
        s.nz = s.c = None
        return
    raise Unknown(o)


def join(k, states, places):
    """The state at block k from those at the ends of the ones before it"""
    if len(states) == 1:
        s = states[0].copy()
        for p, x in s.v.items():
            if x[0] == 'p' and x[1] == k:
                s.v[p] = ('p', k, p)        # cannot be: a block with one way in needs no names
        return s
    base = states[0].v
    v = dict(base)
    first = {}
    differ = {p for p, x in base.items() if x[0] == 'p' and x[1] == k}
    items = set(base.items())
    uids = set(states[0].uids)
    for s in states[1:]:
        uids |= s.uids
        if s.v is not base:
            differ.update(p for p, _ in items.symmetric_difference(s.v.items()))
    for p in sorted(differ):
        t = tuple([s.v.get(p, ('?', p)) for s in states])
        v[p] = ('p', k, first.setdefault(t, p))
    nz = states[0].nz
    if any(s.nz != nz for s in states) or nz and any(x[0] == 'p' and x[1] == k for x in nz):
        # the same place's value on all ways?
        nz = None
        for r in (REG['a'], REG['x'], REG['y']):
            if all(s.nz is not None and s.nz == get(s, r) for s in states):
                nz = tuple(v[p] for p in r)
    c = states[0].c
    if any(s.c != c for s in states):
        c = None
    return State(v, nz, c, uids)


def values(f, at, bl, seen, calls):
    if f.known is None:
        f.known = values_(f, at, bl, seen, calls)
    return f.known


def values_(f, at, bl, seen, calls):
    """The state at each reachable block's start"""
    prev = {k: [] for k in seen}
    for k in seen:
        for n in bl[k][2]:
            if k not in prev[n]:
                prev[n].append(k)
    places = list(range(6)) + list(range(RC, GLOBALS)) + sorted(f.own.values())
    entry = State({p: ('e', p) for p in places})
    starts, ends = {}, {}
    order = sorted(seen)
    dirty = set(seen)
    for turn in range(60):
        if not dirty:
            return starts
        for k in order:
            if k not in dirty:
                continue
            dirty.discard(k)
            states = [ends[p] for p in prev[k] if p in ends]
            if k == 0:
                states.append(entry)
            if not states:
                continue
            s = join(k, states, places)
            old = starts.get(k)
            if old and old.v == s.v and old.nz == s.nz and old.c == s.c and k in ends:
                continue
            starts[k] = s
            s = s.copy()
            for i in range(bl[k][0], bl[k][1]):
                c = f.code[i]
                if not isinstance(c, str) and c.op != 'rtl':
                    run(f, s, c, i, at[i], calls)
            ends[k] = s
            dirty.update(n for n in bl[k][2] if n in seen)
    raise Unknown('values do not settle')


# ---------------------------------------------------------------- the rewriting
def holders(s, vals, first):
    """The __rc whose bytes hold vals: saved ones first, then the lowest"""
    for n in list(range(22, 32, 2)) + list(range(2, 22, 2)):
        if n + len(vals) <= 32 and all(s.v.get(RC + n + k) == x for k, x in enumerate(vals)):
            return n
    return first


def needs(f, at, bl, seen, live, after, calls):
    if f.wanted is None:
        f.wanted = needs_(f, at, bl, seen, live, after, calls)
    return f.wanted


def needs_(f, at, bl, seen, live, after, calls):
    """What is needed after each instruction"""
    need = [0] * len(f.code)
    for k, (b, e, nexts) in enumerate(bl):
        if k not in seen:
            continue
        m = after if not nexts else 0
        for q in nexts:
            m |= live[q]
        for i in range(e - 1, b - 1, -1):
            need[i] = m
            c = f.code[i]
            if not isinstance(c, str) and c.op != 'rtl':
                r, w, _ = effect(f, c, at[i], calls)
                m = (m & ~w) | r
    return need


def unneeded(f, at, bl, seen, live, after, calls):
    """Drops what nothing needs"""
    need = needs(f, at, bl, seen, live, after, calls)
    out = []
    for k, (b, e, _) in enumerate(bl):
        for i in range(b, e):
            c = f.code[i]
            if isinstance(c, str):
                out.append(c)
            elif k in seen:
                if c.op != 'rtl':
                    r, w, side = effect(f, c, at[i], calls)
                    if not side and not w & need[i]:
                        if c.op not in ('sep', 'rep'):
                            continue
                        # the modes must agree where ways meet: only if set again right here
                        j = i + 1
                        while j < e and f.code[j].op not in ('sep', 'rep', 'php', 'plp', 'jsl') and f.code[j].op not in ENDS and f.code[j].op not in BRANCH:
                            j += 1
                        if j < e and f.code[j].op in ('sep', 'rep') and int(c.arg) & ~int(f.code[j].arg) == 0:
                            continue
                out.append(c)
    n = len(f.code) - len(out)
    f.code = out
    return n


def compares(f, at, bl, seen, live, after, calls):
    return flagged(f, at, bl, seen, live, after, calls, True)


def flagged(f, at, bl, seen, live, after, calls, zero=False):
    """Drops what sets the flags, or the modes, to what they are; changes no flag, so it can count on
    all of them. zero: comparisons with 0 only, which count on N and Z, and may change C"""
    starts = values(f, at, bl, seen, calls)
    out = []
    for k, (b, e, _) in enumerate(bl):
        if k not in seen:
            out += [c for c in f.code[b:e] if isinstance(c, str)]
            continue
        s = starts[k].copy()
        need = None
        for i in range(b, e):
            c = f.code[i]
            if not isinstance(c, str) and c.op != 'rtl':
                o = c.op
                mode = at[i]
                wide, wx = mode[0], mode[1]
                drop = False
                if zero != (o in COMPARE):
                    pass
                elif o in ('clc', 'sec'):
                    drop = s.c == int(o == 'sec')
                elif o in ('sep', 'rep'):
                    now = (0 if wide else 32) | (0 if wx else 16)       # the bits that are set
                    drop = int(c.arg) & (~now if o == 'sep' else now) == 0
                elif o in COMPARE:
                    d = COMPARE[o]
                    w = wide if d == 'a' else wx
                    x = source(f, s, c, w, mode)
                    if x is not None and known(x) and number(x) == 0 and s.nz == get(s, REG[d][:1 + w]):
                        need = need or needs(f, at, bl, seen, live, after, calls)
                        drop = not need[i] & 1 << C
                elif o in LOAD or o in MOVE:
                    d = LOAD.get(o) or MOVE[o][1]
                    w = wide if d == 'a' else wx
                    x = source(f, s, c, w, mode) if o in LOAD else get(s, REG[MOVE[o][0]][:1 + w])
                    drop = x is not None and get(s, REG[d][:1 + w]) == x and s.nz == x
                if drop:
                    continue
                run(f, s, c, i, at[i], calls)
            out.append(c)
    n = len(f.code) - len(out)
    f.code = out
    return n


def decided(f, at, bl, seen, live, after, calls):
    """Branches that always or never go"""
    starts = values(f, at, bl, seen, calls)
    out = []
    n = 0
    for k, (b, e, _) in enumerate(bl):
        c = f.code[e - 1]
        out += f.code[b:e]
        if k in seen and isinstance(c, Ins) and c.op in BRANCH and c.op[1] != 'v':
            s = starts[k].copy()
            for i in range(b, e - 1):
                if not isinstance(f.code[i], str):
                    run(f, s, f.code[i], i, at[i], calls)
            flag = None
            if BRANCH[c.op] == C:
                flag = s.c
            elif s.nz and BRANCH[c.op] == Z:
                flag = 1 if known(s.nz) and number(s.nz) == 0 else 0 if any(x[0] == 'c' and x[1] for x in s.nz) else None
            elif s.nz and s.nz[-1][0] == 'c':
                flag = s.nz[-1][1] >> 7
            if flag is not None:
                n += 1
                if flag == int(c.op in ('bcs', 'beq', 'bmi')):
                    out[-1] = Ins('brl', c.arg)
                else:
                    out.pop()
    f.code = out
    return n


def direct(c):
    """Whether ldx, stx and stz have this operand"""
    return c.kind == 'rc' or c.kind == 'own' and not c.x.startswith(('mos24', 'slot')) \
        or c.kind == 'mem' and c.x.startswith(('mos16(', 'mos_dbr7e16', 'mos8('))


def rewrite(f, at, bl, seen, live, after, calls):
    starts = values(f, at, bl, seen, calls)
    out = []
    changes = 0
    for k, (b, e, nexts) in enumerate(bl):
        if k not in seen:
            changes += sum(not isinstance(c, str) for c in f.code[b:e])
            out += [c for c in f.code[b:e] if isinstance(c, str)]
            continue
        # needed after each instruction
        m = after if not nexts else 0
        for q in nexts:
            m |= live[q]
        need = [0] * (e - b)
        for i in range(e - 1, b - 1, -1):
            need[i - b] = m
            c = f.code[i]
            if isinstance(c, str) or c.op == 'rtl':
                continue
            r, w, _ = effect(f, c, at[i], calls)
            m = (m & ~w) | r
        s = starts[k].copy()
        for i in range(b, e):
            c = f.code[i]
            if isinstance(c, str) or c.op == 'rtl':
                out.append(c)
                continue
            m = need[i - b]
            mode = at[i]
            wide, wx = mode[0], mode[1]
            o = c.op
            new = c
            if o in LOAD:
                d = LOAD[o]
                wd = wide if d == 'a' else wx
                x = source(f, s, c, wd, mode)
                if x is not None:
                    if get(s, REG[d][:1 + wd]) == x and not m & NZ:
                        new = None
                    elif wide and wx:
                        for q in 'axy':
                            if q != d and (q, d) in MOVES and get(s, REG[q]) == x:
                                new = Ins(MOVES[q, d])
                                break
                        else:
                            if c.kind in FOLLOWED:
                                if known(x):
                                    new = Ins(o, '#%d' % number(x))
                                else:
                                    h = holders(s, x, None)
                                    if h is not None and (c.kind != 'rc' or h != c.arg):
                                        new = Ins(o, '__rc%d' % h)
                    elif known(x) and c.kind in FOLLOWED:
                        new = Ins(o, '#%d' % number(x))
            elif o in STORE:
                q = STORE[o]
                wd = wide if q in ('a', None) else wx
                x = get(s, REG[q][:1 + wd]) if q else (('c', 0),) * (1 + wd)
                if c.kind in FOLLOWED and get(s, span(f, c, wd, mode[3])) == x:
                    new = None
                elif q and known(x) and number(x) == 0 and wide == wd and direct(c) and c.index != 'y':
                    new = Ins('stz', c.x)
            elif o in MOVE:
                q, d = MOVE[o]
                wd = wide if d == 'a' else wx
                x = get(s, REG[q][:1 + wd])
                if get(s, REG[d][:1 + wd]) == x and not m & NZ:
                    new = None
            elif o in ALU:
                a = get(s, REG['a'][:1 + wide])
                t = s.copy()
                run(f, t, c, i, mode, calls)
                y = get(t, REG['a'][:1 + wide])
                carry = 1 << C | 1 << V if o in ('adc', 'sbc') else 0
                if y == a and not m & carry and not m & NZ:
                    new = None
                elif known(y) and not m & carry:
                    new = Ins('lda', '#%d' % number(y))
                elif o in ('ora', 'eor') and known(a) and number(a) == 0:
                    new = Ins('lda', c.x)
                elif c.kind in FOLLOWED and wide:
                    x = source(f, s, c, wide, mode)
                    h = holders(s, x, None)
                    if known(x):
                        new = Ins(o, '#%d' % number(x))
                    elif h is not None and (c.kind != 'rc' or h != c.arg):
                        new = Ins(o, '__rc%d' % h)
            elif o in COMPARE:
                d = COMPARE[o]
                wd = wide if d == 'a' else wx
                x = source(f, s, c, wd, mode)
                if x is not None and c.kind in FOLLOWED and wd:
                    h = holders(s, x, None)
                    if known(x):
                        new = Ins(o, '#%d' % number(x))
                    elif h is not None and (c.kind != 'rc' or h != c.arg):
                        new = Ins(o, '__rc%d' % h)
            elif o in SHIFT and not c.kind:
                t = s.copy()
                run(f, t, c, i, mode, calls)
                y = get(t, REG['a'][:1 + wide])
                if known(y) and not (m & 1 << C and o not in ('inc', 'dec')):
                    new = Ins('lda', '#%d' % number(y))
            # the pointers behind an address
            if new is not None and new.kind in ('[', '(') and new.op != 'pei':
                size = 3 if new.kind == '[' else 2
                x = get(s, [RC + new.arg + q for q in range(size)])
                h = holders(s, x, None)
                a, z = ('[', ']') if new.kind == '[' else ('(', ')')
                index = new.index
                if index and known(get(s, REG['y'][:1 + wx])) and number(get(s, REG['y'][:1 + wx])) == 0:
                    index = None
                n = h if h is not None else new.arg
                if n != new.arg or index != new.index:
                    new = Ins(new.op, '%s__rc%d%s%s' % (a, n, z, ',y' if index else ''))
            if new is not c:
                changes += 1
            if new is not None:
                out.append(new)
            run(f, s, c, i, mode, calls)
    f.code = out
    return changes


def pairs(f, at, bl, seen, live, after, calls):
    """lda m, tax: ldx m; txa, sta m: stx m - where A is not needed after"""
    changes = 0
    for k, (b, e, nexts) in enumerate(bl):
        if k not in seen:
            continue
        m = after if not nexts else 0
        for q in nexts:
            m |= live[q]
        i = e - 1
        while i >= b:
            c = f.code[i]
            if c is None or isinstance(c, str) or c.op == 'rtl':
                i -= 1
                continue
            p = f.code[i - 1] if i > b else None
            if isinstance(p, Ins) and at[i][0] and at[i][1] and at[i - 1][:2] == at[i][:2] and not m & 3:
                if c.op in ('tax', 'tay') and p.op == 'lda' and (p.kind == '#' or direct(p) and not p.index):
                    f.code[i - 1] = Ins('ld' + c.op[2], p.x)
                    f.code[i] = None
                    changes += 1
                    c = None
                elif c.op == 'sta' and p.op in ('txa', 'tya') and not m & NZ and direct(c) and not c.index:
                    f.code[i - 1] = Ins('st' + p.op[1], c.x)
                    f.code[i] = None
                    changes += 1
                    c = None
            if c is not None:
                r, w, _ = effect(f, c, at[i], calls)
                m = (m & ~w) | r
            i -= 1
    f.code = [c for c in f.code if c is not None]
    return changes


MAKE = ['php', 'pha', 'lda', 'cmp', 'bcs', 'brl', 'cmp', 'bcc', 'brl', 'sec', 'sbc', 'sta', 'pla', 'plp']
LEAVE = ['php', 'pha', 'lda', 'cmp', 'bcc', 'cmp', 'bcc', 'stp', 'clc', 'adc', 'sta', 'pla', 'plp']


def unchecked(f, flags):
    """Makes and leaves the software stack's frame without looking whether it fits"""
    n = 0
    for shape, change in (MAKE, 'sbc'), (LEAVE, 'adc'):
        i = 0
        while i < len(f.code):
            at = []
            j = i
            while j < len(f.code) and len(at) < len(shape) and (isinstance(f.code[j], str) or f.code[j].op == shape[len(at)]):
                if isinstance(f.code[j], Ins):
                    at.append(j)
                j += 1
            if len(at) == len(shape) and at[0] == i:
                w = [f.code[q] for q in at]
                limit = w[6].x == '#32769' if change == 'sbc' else w[3].x == '#30720'
                inside = {c for c in f.code[i:j] if isinstance(c, str)}
                named = {c.arg for c in f.code[:i] + f.code[j:] if isinstance(c, Ins) and c.kind == 'to'}
                stop = {w[4].arg} if change == 'adc' else set()
                if limit and w[2].x == w[-3].x == '__rc0' and not inside & named - stop:
                    if inside & named:
                        f.code += [w[4].arg, Ins('stp')]
                    f.code[i:j] = [w[1], w[-5], w[2], w[-4], w[-3], w[-2]]
                    if flags and change == 'adc':
                        f.code[i:i + 6] = [w[0]] + f.code[i:i + 6] + [w[-1]]
                    n += 1
            i += 1
    return n


def saves(f, at, bl, seen, live, after, calls):
    """What is saved around some instructions and not needed, not changed, or has room in a register"""
    code = f.code
    need = needs(f, at, bl, seen, live, after, calls)
    changes = 0
    gone = set()
    done = -1
    for k, (b, e, _) in enumerate(bl):
        if k not in seen:
            continue
        open_ = []
        for i in range(b, e):
            c = code[i]
            if isinstance(c, str):
                continue
            if c.note == 'frame':
                continue
            if c.op == 'php' or c.op in PUSH:
                open_.append(i)
                continue
            if c.op == 'pei':
                open_.append(None)
                continue
            if not (c.op == 'plp' or c.op in PULL):
                continue
            if not open_:
                continue
            j = open_.pop()
            if j is None or j < done:                               # not one around another: need changes
                continue
            p = code[j]
            inner = [q for q in range(j + 1, i)]
            if at[j][:2] != at[i][:2] or c.op == 'plp' and p.op != 'php' or c.op != 'plp' and p.op == 'php':
                continue
            base, top = at[j][3], at[j][3] + 1 + (c.op != 'plp' and at[j][0 if p.op == 'pha' else 1])
            stack, shift = [], []
            for q in inner:
                if code[q].kind == 'stk':
                    z = at[q][3] - code[q].arg                      # the first of its bytes, and maybe the one below
                    if z - at[q][0] >= top:
                        pass
                    elif z < base:
                        shift.append(q)
                    else:
                        stack.append(q)
            if any(code[q].note == 'frame' for q in inner):
                continue
            if any(code[q].op == 'jsl' for q in inner):
                continue
            if c.op == 'plp':
                if not stack and not need[i] & FLAGS:
                    gone |= {i, j}
                    done = i
                    for q in shift:
                        code[q] = Ins(code[q].op, '%d,s' % (code[q].arg - top + base))
                    changes += 1
                continue
            r = PULL[c.op]
            if PUSH[p.op] != r or not (at[i][0] and at[i][1]):
                continue
            mine = mask(REG[r])
            touched = 0
            for q in inner:
                reads, writes, _s = effect(f, code[q], at[q], calls)
                touched |= writes
            if any(code[q].op in ('sep', 'rep') and int(code[q].arg) & 16 for q in inner):
                touched |= 15 << X0
            if not stack and not need[i] & NZ and (not touched & mine or not need[i] & mine):
                gone |= {i, j}
                done = i
                for q in shift:
                    code[q] = Ins(code[q].op, '%d,s' % (code[q].arg - top + base))
                changes += 1
                continue
            if r == 'a' and not stack and not shift and not need[j] & NZ:
                for q in 'xy':
                    m = mask(REG[q])
                    used = 0
                    for z in inner:
                        reads, writes, _s = effect(f, code[z], at[z], calls)
                        used |= reads | writes
                    if not used & m and not need[i] & m and all(at[z][1] for z in inner):
                        code[j] = Ins('ta' + q)
                        code[i] = Ins('t%sa' % q)
                        changes += 1
                        done = i
                        break
    f.code = [c for i, c in enumerate(code) if i not in gone]
    return changes




def arguments(functions):
    """The functions that read more than their frame: what their callers put on the software stack"""
    found = set()
    for n, f in functions.items():
        if f.good and getattr(f, 'frame', None) and any(k is None or k[0] + k[1] > f.frame for _, k in f.slots):
            found.add(n)
    return found


def look(f, calls):
    """Finds the frame: f.frame its size, f.makes and f.leaves, f.slots [(instruction, (offset, bytes) or None)]"""
    code = f.code
    f.frame, f.slots, f.unclear = None, [], []
    ops = lambda i, shape: [c.op if isinstance(c, Ins) else '' for c in code[i:i + 6]] == shape
    makes = [i for i in range(len(code)) if ops(i, ['pha', 'sec', 'lda', 'sbc', 'sta', 'pla']) and code[i + 2].x == code[i + 4].x == '__rc0']
    leaves = [i for i in range(len(code)) if ops(i, ['pha', 'clc', 'lda', 'adc', 'sta', 'pla']) and code[i + 2].x == code[i + 4].x == '__rc0']
    if len(makes) != 1 or makes[0] != 0 or not leaves:
        return
    size = {code[i + 3].x for i in makes + leaves}
    if len(size) != 1 or any(not isinstance(code[i + 6], Ins) or code[i + 6].op != 'rtl' for i in leaves):
        return
    inside = {q for i in makes + leaves for q in range(i, i + 6)}
    at = modes(f)
    bl = blocks(f)
    seen = reachable(bl)
    starts = values_(f, at, bl, seen, calls)
    f.escapes = False
    for k in seen:
        s = starts[k].copy()
        for i in range(bl[k][0], bl[k][1]):
            c = code[i]
            if isinstance(c, str) or c.op == 'rtl':
                continue
            if i not in inside:
                if c.kind == 'rc' and c.arg in (0, 1):
                    if c.op not in ('lda', 'ldx', 'ldy'):
                        return
                    f.escapes = True
                elif c.kind == '(' and c.arg == 0:
                    y = get(s, REG['y'][:1 + at[i][1]]) if c.index else (('c', 0),)
                    f.slots.append((i, (number(y), 1 + at[i][0]) if known(y) else None))
                    if not known(y):
                        f.escapes = True
                        if c.note == 'spill':
                            f.unclear.append(i)
            run(f, s, c, i, at[i], calls)
    f.frame = int(code[makes[0] + 3].arg)
    f.sites = makes, leaves


def split(f):
    """Gives each way to an access whose offset differs from way to way its own copy of it"""
    i = f.unclear[0]
    code = f.code
    b = i
    while b > 0 and not isinstance(code[b], str):
        b -= 1
        if isinstance(code[b], Ins) and (code[b].op in BRANCH or code[b].op in ENDS or code[b].op == 'jsl'):
            return False
    if i - b > 12:
        return False
    a = b
    while a > 0 and isinstance(code[a - 1], str):
        a -= 1
    labels = code[a:b + 1]
    if not isinstance(code[b], str):
        return False
    copy = code[b + 1:i + 1]
    on = '.Lsplit_%s_%d' % (f.name, len(code))
    new = []
    tail = []
    for q, c in enumerate(code):
        if isinstance(c, Ins) and c.kind == 'to' and c.arg in labels:
            if c.op in ('bra', 'brl'):
                new += [Ins(z.op, z.x, z.note) for z in copy] + [Ins('brl', on)]
            else:
                way = '%s_%d' % (on, q)
                new.append(Ins(c.op, way))
                tail += [way] + [Ins(z.op, z.x, z.note) for z in copy] + [Ins('brl', on)]
        else:
            new.append(c)
        if q == i:
            new.append(on)
    if a > 0 and isinstance(code[a - 1], Ins) and code[a - 1].op in ENDS:       # nobody falls into it: the code is dead now
        pass
    f.code = new + tail
    return True


def hardware(f, use, after, readers):
    """Moves what can be from the software stack to the hardware one"""
    if f.unclear:
        print('peep.py: %s: a spill at an unknown offset' % f.name)
        return 0
    if (use | after) & FLAGS:
        return 0
    called = {c.arg for c in f.code if isinstance(c, Ins) and c.op == 'jsl'}
    some = f.escapes or called & readers or any(k and sum(k) > f.frame for _, k in f.slots)
    held = {}
    for i, k in f.slots:                                            # bytes: whether they can move
        if k:
            for b in range(k[0], sum(k)):
                held[b] = held.get(b, True) and (not some or f.code[i].note == 'spill')
    # whole accesses only
    again = True
    while again:
        again = False
        for i, k in f.slots:
            if k:
                b = [held[q] for q in range(k[0], sum(k))]
                if any(b) and not all(b):
                    again = True
                    for q in range(k[0], sum(k)):
                        held[q] = False
    to = {b: n for n, b in enumerate(sorted(b for b in held if held[b]))}
    if not to or len(to) > 200:
        return 0
    size = len(to) + (len(to) & 1)
    left = some or not all(held.values())
    for i, k in f.slots:
        if k and held[k[0]]:
            f.code[i] = Ins(f.code[i].op, 'slot%d' % to[k[0]])
    keep = 'mos8(.Lpeep_sstk)'
    makes, leaves = f.sites
    new = {}
    for i in makes + leaves:
        soft = f.code[i:i + 6] if left else []
        if i in makes:
            if size <= 8:
                hard = [Ins('phd', note='frame') for _ in range(size // 2)]
            else:
                hard = [Ins('sta', keep), Ins('tsc'), Ins('sec'), Ins('sbc', '#%d' % size), Ins('tcs', note='frame'), Ins('lda', keep)]
            new[i] = soft + hard
        else:
            q = 'y' if not after & mask(REG['y']) else 'x' if not after & mask(REG['x']) else None
            if q and size <= 6:
                hard = [Ins('pl' + q, note='frame') for _ in range(size // 2)]
            else:
                hard = [Ins('sta', keep), Ins('tsc'), Ins('clc'), Ins('adc', '#%d' % size), Ins('tcs', note='frame'), Ins('lda', keep)]
            new[i] = hard + soft
    for i in sorted(new, reverse=True):
        f.code[i:i + 6] = new[i]
    f.hard = size
    return size


def near(f, at, bl, seen, live, after, calls):
    """[p],y in the data bank with a known y: through x, or y, holding p"""
    starts = values(f, at, bl, seen, calls)
    need = needs(f, at, bl, seen, live, after, calls)
    bank = ('c', BANK)
    out = []
    n = 0
    for k, (b, e, _) in enumerate(bl):
        if k not in seen:
            out += f.code[b:e]
            continue
        s = starts[k].copy()
        for q in range(6):                                          # may have gone to a pointer in a block before
            if not live[k] >> q & 1:
                s.v[q] = ('?', q)
        for i in range(b, e):
            c = f.code[i]
            if isinstance(c, str) or c.op == 'rtl':
                out.append(c)
                continue
            mode = at[i]
            if c.kind == '[' and mode[1] and (c.op in ALU or c.op in ('lda', 'sta', 'cmp')) and get(s, [RC + c.arg + 2])[0] == bank:
                y = get(s, REG['y']) if c.index else (('c', 0), ('c', 0))
                p = get(s, [RC + c.arg, RC + c.arg + 1])
                if known(y):
                    q = 'x' if get(s, REG['x']) == p else 'y' if get(s, REG['y']) == p else None
                    if q is None and (c.op != 'sta' or not need[i] & NZ):
                        if not need[i] & mask(REG['x']):
                            q = 'x'
                        elif not need[i] & mask(REG['y']) and c.index:
                            q = 'y'
                        if q:
                            t = Ins('ld' + q, '__rc%d' % c.arg)
                            out.append(t)
                            run(f, s, t, i, mode, calls)
                    if q:
                        t = Ins(c.op, 'mos16(%d),%s' % (number(y), q))
                        out.append(t)
                        run(f, s, c, i, mode, calls)
                        n += 1
                        continue
            out.append(c)
            run(f, s, c, i, mode, calls)
    f.code = out
    return n


def size(c):
    if isinstance(c, str):
        return 0
    if c.op in BRANCH or c.op == 'bra':
        return 2
    if c.op == 'brl':
        return 3
    if c.op == 'jsl':
        return 4
    if c.kind == '#':
        return 2 if c.op in ('sep', 'rep') else 3                   # or 2: the mode is not looked at
    if not c.kind:
        return 1
    if c.kind in ('rc', '[', '(', 'stk') or c.x.startswith(('mos8(', 'slot')) or c.x[0].isdigit():
        return 2
    return 3 if c.x.startswith(('mos16(', 'mos_dbr7e16')) else 4


def reach(f):
    """Branches that got too far from where they go"""
    while True:
        place = [0]
        for c in f.code:
            place.append(place[-1] + size(c))
        where = {c: place[i] for i, c in enumerate(f.code) if isinstance(c, str)}
        for i, c in enumerate(f.code):
            if isinstance(c, Ins) and (c.op in BRANCH or c.op == 'bra') and abs(where[c.arg] - place[i] - 2) > 126:
                if c.op == 'bra':
                    f.code[i] = Ins('brl', c.arg)
                else:
                    over = '.Lpeep_%s_%d' % (f.name, len(f.code))
                    f.code[i:i + 1] = [Ins(INVERSE[c.op], over), Ins('brl', c.arg), over]
                break
        else:
            return


def branches(f):
    """Branches to branches, over brl, and to what follows"""
    changes = 0
    for turn in range(6):
        code = f.code
        n = len(code)
        where = {c: i for i, c in enumerate(code) if isinstance(c, str)}

        def follow(label):
            for _ in range(8):
                i = where[label]
                while i < n and isinstance(code[i], str):
                    i += 1
                if i < n and code[i].op in ('bra', 'brl') and code[i].arg != label:
                    label = code[i].arg
                else:
                    break
            return label

        place = [0] * (n + 1)
        for i, c in enumerate(code):
            place[i + 1] = place[i] + size(c)

        def near(i, label):
            return abs(place[where[label]] - place[i]) < 118

        before = changes
        out = []
        i = 0
        while i < n:
            c = code[i]
            if isinstance(c, Ins) and (c.op in BRANCH or c.op in ('bra', 'brl')):
                j = i + 1
                while j < n and isinstance(code[j], str):
                    j += 1
                if where[c.arg] > i and where[c.arg] <= j:          # to what follows
                    changes += 1
                    i += 1
                    continue
                # bcc 1f, brl far, 1: -> bcs far
                if c.op in BRANCH and i + 1 < n and isinstance(code[i + 1], Ins) and code[i + 1].op in ('brl', 'bra'):
                    far = code[i + 1].arg
                    j = i + 2
                    while j < n and isinstance(code[j], str) and code[j] != c.arg:
                        j += 1
                    if j < n and code[j] == c.arg and near(i, far):
                        out.append(Ins(INVERSE[c.op], far))
                        changes += 1
                        i += 2
                        continue
                to = follow(c.arg)
                if to != c.arg and (c.op == 'brl' or near(i, to)):
                    c = Ins(c.op, to)
                    changes += 1
                if c.op in ('bra', 'brl'):
                    k = where[c.arg]
                    while k < n and isinstance(code[k], str):
                        k += 1
                    if k < n and code[k].op == 'rtl':
                        c = code[k]
                        changes += 1
                if c.op == 'brl' and near(i, c.arg):
                    c = Ins('bra', c.arg)
                    changes += 1
            out.append(c)
            i += 1
        used = {c.arg for c in out if isinstance(c, Ins) and c.kind == 'to'}
        kept = []
        dead = False
        for c in out:                                               # labels nobody names; code nobody reaches
            if isinstance(c, str):
                if c in used:
                    dead = False
                    kept.append(c)
            elif not dead:
                kept.append(c)
                dead = c.op in ENDS
        f.code = kept
        if changes == before and len(kept) == n:
            break
    return changes


BANK = 0x40                                                         # the data bank: -mos-native-data-bank


PASSES = [w for w in (decided, unneeded, rewrite, flagged, compares, pairs, saves, near) if '--no-' + w.__name__ not in sys.argv]


def improve(job):
    f, use, after, reads = job
    calls = lambda name: use.get(name) or (READS.get(name, ALL & ~FLAGS) | MODES | KEPT, ALL)
    total = 0
    old = list(f.code)
    try:
        settled = set()                                             # passes with nothing to do on the code as it is
        fresh = True
        rounds = 0
        while rounds < 60:
            rounds += 1
            if len(settled) == len(PASSES):
                n = branches(f)
                total += n
                if not n:
                    break
                settled = set()
                fresh = True
            for work in [w for p in PASSES for w in [p] * (20 if p is unneeded else 1)]:       # that one is quick, and works through chains
                if work in settled:
                    continue
                if fresh:
                    at = modes(f)
                    bl = blocks(f)
                    seen = reachable(bl)
                    eff = [None if isinstance(c, str) or c.op == 'rtl' or at[i] is None else effect(f, c, at[i], calls) for i, c in enumerate(f.code)]
                    parts = [[x for x in reversed(eff[s:e]) if x] for s, e, _ in bl]

                    def step(k, m):
                        for x in parts[k]:
                            m = (m & ~x[1]) | x[0]
                        return m
                    live = solve(bl, step, after)
                    f.known = f.wanted = None
                    fresh = False
                n = work(f, at, bl, seen, live, after, calls)
                if n:
                    total += n
                    fresh = True
                    settled = set()
                else:
                    settled.add(work)
        modes(f)
        f.known = f.wanted = None
    except Unknown as e:
        f.code = old
        f.why = str(e)
    f.effects = {}
    return f, total, reads


# ---------------------------------------------------------------- the file
def read(name):
    parts = []          # lines, or Functions
    functions = {}
    f = None
    for l in open(name, encoding='latin-1'):
        l = l.rstrip('\n')
        if f is None:
            m = re.match(r'([A-Za-z_.][\w.$]*):\s*; @', l)
            if m and parts and isinstance(parts[-1], str) and '@function' in parts[-1]:
                f = Function(m.group(1))
                functions[f.name] = f
                parts.append(l)
                parts.append(f)
            else:
                parts.append(l)
            continue
        if re.match(r'\.Lfunc_end\d+:', l):
            f = None
            parts.append(l)
            continue
        f.head.append(l)
        m = re.search(r'\.LBB(\d+)_', l)
        if m:                       # the function's number, which is not the same in every build
            f.number = m.group(1)
            l = l.replace('.LBB%s_' % f.number, '.LBBn_')
        t = l.split(';')[0].rstrip() if '"' not in l else l
        if not t.strip():
            continue
        m = re.match(r'([\w.$]+):$', t)
        if m:
            f.code.append(m.group(1))
            continue
        m = re.match(r'\s+([a-z]{3})(?:\s+(.*))?$', t)
        if not m:
            f.good, f.why = False, t.strip()
            continue
        try:
            f.code.append(Ins(m.group(1), (m.group(2) or '').strip(), 'spill' if 'Folded' in l else ''))
        except Unknown as e:
            f.good, f.why = False, str(e)
    return parts, functions


def plain(code):
    return [c if isinstance(c, str) else (c.op, c.x, c.note) for c in code]


def name_of(me, code, uses, after):
    """What a function's result depends on"""
    return hashlib.md5(repr((me, plain(code), sorted(uses.items()), after)).encode()).digest()


def main():
    args = [a for a in sys.argv[1:] if a[0] != '-']
    options = [a for a in sys.argv[1:] if a[0] == '-']
    began = time.time()
    parts, functions = read(args[0])
    for f in functions.values():
        f.v = any(isinstance(c, Ins) and c.op in ('bvc', 'bvs') for c in f.code)
    # who else may call a function: tables, pointers, hand-written code
    outside = {'main'}
    words = re.compile(r'[A-Za-z_][\w$]*')
    for p in parts:
        if isinstance(p, str) and not re.match(r'\s*\.(type|size|section|globl|addrsig_sym|p2align)|[\w.$]+:', p):
            outside.update(words.findall(p))
    for f in functions.values():
        for l in f.head:
            t = l.split(';')[0]
            if not re.match(r'\s+jsl\s', t):
                outside.update(words.findall(t))
    for a in args[2:]:
        outside.update(words.findall(open(a, encoding='latin-1').read()))
    outside &= set(functions)
    before = sum(isinstance(c, Ins) for f in functions.values() for c in f.code)
    p = Program(functions, outside)
    p.summarize()
    returned = {n: p.after[n] & FLAGS for n in functions if functions[n].good and p.after[n] & FLAGS}
    print('peep.py: flags returned by', returned)
    checks = 0
    if '--checks' not in options:
        for f in functions.values():
            if f.good:
                checks += unchecked(f, returned.get(f.name, 0))
    me = hashlib.md5(open(__file__, 'rb').read()).hexdigest() + ' '.join(w.__name__ for w in PASSES)
    store = {}
    for a in [args[1]] + [o[8:] for o in options if o.startswith('--cache=')]:
        try:
            store.update(pickle.load(open(a + '.cache', 'rb')))
        except (OSError, EOFError):
            pass
    kept = {}
    with multiprocessing.Pool(min(12, multiprocessing.cpu_count())) as pool:
        for turn in range(8):
            p = Program(functions, outside, returned)
            p.summarize()
            use = {n: (p.use[n] | MODES, p.through[n] & ~FLAGS) for n in functions}
            if not turn and '--soft' not in options:
                calls = lambda name: use.get(name) or (READS.get(name, ALL & ~FLAGS) | MODES | KEPT, ALL)
                for f in functions.values():
                    if f.good:
                        look(f, calls)
                        for _ in range(12):
                            if not f.unclear or not split(f):
                                break
                            look(f, calls)
                readers = arguments(functions)
                if readers & outside:                               # through pointers, too
                    readers.add('__mos_native_call_indirect')
                only = [o[7:] for o in options if o.startswith('--only=')]
                names = sorted(n for n, f in functions.items() if f.good and f.frame)
                if only:                                            # to find a fault: 0-60 of them
                    a, b = only[0].split('-')
                    names = names[int(a):int(b)]
                moved = [(hardware(functions[n], use[n][0], p.after[n], readers), n) for n in names]
                print('peep.py: %d of %d frames on the hardware stack; arguments: %s' % (sum(k > 0 for k, _ in moved), len(moved), ' '.join(sorted(readers))))
                if '--frames' in options:
                    print(sorted(moved, reverse=True))
            jobs = []
            asked = {}
            changes = 0
            for n, f in functions.items():
                if f.good:
                    called = sorted({c.arg for c in f.code if isinstance(c, Ins) and c.op == 'jsl'})
                    uses = {c: use[c] for c in called if c in use}
                    key = name_of(me, f.code, uses, p.after[n])
                    if key in store:
                        changes += plain(f.code) != store[key]
                        f.code = [c if isinstance(c, str) else Ins(*c) for c in store[key]]
                        kept[key] = store[key]
                        continue
                    jobs.append((f, uses, p.after[n], key))
                    asked[key] = uses, p.after[n]
            grown = []
            if turn:                                                # what the last turn counted on
                for n in functions:
                    if use[n][0] & ~old[0][n] or p.after[n] & ~old[1][n]:
                        grown.append('%s: reads %x, returns %x' % (n, use[n][0] & ~old[0][n], p.after[n] & ~old[1][n]))
            old = {n: use[n][0] for n in functions}, dict(p.after)
            if grown:
                sys.exit('peep.py: grown: ' + '; '.join(grown))
            start = time.time()
            for f, n, key in pool.imap_unordered(improve, sorted(jobs, key=lambda j: -len(j[0].code)), 1):
                functions[f.name] = f
                changes += n
                if '--times' in options and time.time() - start > 8:
                    print('  %5.1f %s %d' % (time.time() - start, f.name, len(f.code)))
                kept[key] = kept[name_of(me, f.code, *asked[key])] = plain(f.code)      # and done again, it stays
            print('peep.py: turn %d, %d of %d functions, %d changes, %.1f s' % (turn + 1, len(jobs), len(functions), changes, time.time() - began))
            store.update(kept)
            if changes < 5:
                break
    with open(args[1] + '.new', 'wb') as o:
        pickle.dump(kept, o)
    os.replace(args[1] + '.new', args[1] + '.cache')
    after = sum(isinstance(c, Ins) for f in functions.values() for c in f.code)
    print('peep.py: %d instructions, now %d; %d stack checks gone' % (before, after, checks))
    for f in functions.values():
        if f.why:
            sys.exit('peep.py: %s: %s' % (f.name, f.why))
    with open(args[1], 'w', encoding='latin-1') as o:
        o.write('.set .Lpeep_sstk, 254\n')                           # A while the stack pointer moves: division's scratch
        for p in parts:
            if isinstance(p, Function):
                f = functions[p.name]
                reach(f)
                at = modes(f)
                for c, m in zip(f.code, at):
                    if isinstance(c, str):
                        o.write(c.replace('.LBBn_', '.LBB%s_' % f.number) + ':\n')
                    elif m is not None:                             # else nothing leads here
                        o.write(c.text(m).replace('.LBBn_', '.LBB%s_' % f.number) + '\n')
            else:
                o.write(p + '\n')


main()
