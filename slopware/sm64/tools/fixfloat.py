#!/usr/bin/env python3
"""fixfloat.py IN.ll OUT.ll: float and double become 16.16 fixed point, before any optimisation.

Every float in the program is a signed 32 bit integer afterwards: variables, fields, tables, constants.
Additions and comparisons are the integers', multiplication by powers of two are shifts, the rest calls
fx_mul, fx_div and fx_sqrt (sa1/fixed.S; test/fixed_pc.c). (int) (x * 65536) is x as it is. Constants that
do not fit are reported."""
import math
import re
import struct
import sys

FAST = re.compile(r'\b(?:nnan|ninf|nsz|arcp|contract|afn|reassoc|fast) ')
LIT = re.compile(r'(?<![\w%@$."])(-?\d+\.\d+e[+-]\d+|f?0x[0-9A-F]{16}|f0x[0-9A-F]{8})(?!\w)')
TYPE = re.compile(r'(?<![\w%@$.-])(?:float|double)(?![\w.-])')
PRED = dict(oeq='eq', ueq='eq', one='ne', une='ne', olt='slt', ult='slt', ogt='sgt', ugt='sgt', ole='sle', ule='sle', oge='sge', uge='sge')
warnings = []
scaled = {}     # what is only wanted as an integer: x * 2^n from 2^15 on
n = 0


def value(m):
    t = m.group(1)
    if t[0] == 'f' and len(t) == 19:
        t = t[1:]
    v = struct.unpack('>f', bytes.fromhex(t[3:]))[0] if t[0] == 'f' else struct.unpack('>d', bytes.fromhex(t[2:]))[0] if t.startswith('0x') else float(t)
    f = math.floor(v * 65536 + 0.501) # two compilers may differ in the last bit of a float
    if v and not f:
        warnings.append('%s becomes 0' % v)
    if f >= 1 << 31 or f < -(1 << 31):
        warnings.append('%s does not fit' % v)
        f = max(-(1 << 31), min((1 << 31) - 1, f))
    return str(f)


def temp():
    global n
    n += 1
    return '%%fx.%d' % n


def convert(line):
    if line.startswith(('attributes', ';', 'source_filename', '!', 'target', 'module')) or not re.search('float|double', line):
        return [line]
    code, sep, tail = line.partition(', !')
    code = LIT.sub(value, FAST.sub('', code))
    code = code.replace('llvm.fabs.f32', 'fx_abs').replace('llvm.fabs.f64', 'fx_abs').replace('@sqrtf(', '@fx_sqrt(')
    if '@llvm.' in code and re.search(r'\.f(32|64)', code):
        sys.exit('an intrinsic for floats: ' + line)
    m = re.match(r'(\s*)(%[\w.]+) = (\w+) (.*)$', code)
    if m:
        pad, out, op, rest = m.groups()
        I = lambda text: pad + text
        if op in ('fadd', 'fsub', 'fmul', 'fdiv'):
            a, b = re.match(r'(?:float|double) (\S+), (\S+)$', rest).groups()
            if op == 'fadd' or op == 'fsub':
                return [I('%s = %s i32 %s, %s' % (out, op[1:], a, b))]
            num = lambda t: re.match(r'-?\d+$', t)
            big = re.search(r', (?:float |double )?(\S+)$', FAST.sub('', line.partition(', !')[0]))
            if op == 'fmul' and num(b) and int(b) == (1 << 31) - 1 and big and big.group(1).startswith(('6.5536', '0x40F0')):
                scaled[out] = a
                warnings.pop()
                return [I('%s = add i32 %s, 0' % (out, a))]
            if op == 'fmul' and num(a):
                a, b = b, a
            if num(b) and not num(a):
                k = int(b)
                if op == 'fdiv' and k:
                    if k & 0xFFFF == 0 and abs(k) >> 16 & (abs(k) >> 16) - 1 == 0 and k > 0:
                        return [I('%s = ashr i32 %s, %d' % (out, a, (k >> 16).bit_length() - 1))]
                elif op == 'fmul' and k > 0 and k & k - 1 == 0:
                    s = k.bit_length() - 17
                    return [I('%s = %s i32 %s, %d' % (out, 'shl' if s >= 0 else 'ashr', a, abs(s)))]
                elif op == 'fmul' and k == -65536:
                    return [I('%s = sub i32 0, %s' % (out, a))]
            return [I('%s = call i32 @%s(i32 %s, i32 %s)' % (out, 'fx_mul' if op == 'fmul' else 'fx_div', a, b))]
        if op == 'fneg':
            return [I('%s = sub i32 0, %s' % (out, rest.split()[-1]))]
        if op == 'fcmp':
            p, _, a, b = re.match(r'(\w+) (float|double) (\S+), (\S+)$', rest).groups()
            if p not in PRED:
                sys.exit('a comparison: ' + line)
            return [I('%s = icmp %s i32 %s, %s' % (out, PRED[p], a, b))]
        if op in ('sitofp', 'uitofp'):
            t, v = re.match(r'(i\d+) (\S+) to', rest).groups()
            if t == 'i32':
                return [I('%s = shl i32 %s, 16' % (out, v))]
            w = temp()
            return [I('%s = %s %s %s to i32' % (w, 'sext' if op == 'sitofp' else 'zext', t, v)), I('%s = shl i32 %s, 16' % (out, w))]
        if op in ('fptosi', 'fptoui'):
            v, t = re.match(r'(?:float|double) (\S+) to (i\d+)', rest).groups()
            if v in scaled:
                return [I('%s = %s' % (out, 'add i32 %s, 0' % scaled[v] if t == 'i32' else 'trunc i32 %s to %s' % (scaled[v], t)))]
            a, b, c, d = temp(), temp(), temp(), temp()
            r = [I('%s = ashr i32 %s, 31' % (a, v)), I('%s = lshr i32 %s, 16' % (b, a)), I('%s = add i32 %s, %s' % (c, v, b))]
            if t == 'i32':
                return r + [I('%s = ashr i32 %s, 16' % (out, c))]
            return r + [I('%s = ashr i32 %s, 16' % (d, c)), I('%s = trunc i32 %s to %s' % (out, d, t))]
        if op in ('fpext', 'fptrunc'):
            return [I('%s = add i32 %s, 0' % (out, rest.split()[1]))]
        if op == 'frem':
            sys.exit('frem: ' + line)
    parts = re.split(r'("(?:[^"\\]|\\.)*")', code)
    code = ''.join(p if i & 1 else TYPE.sub('i32', p) for i, p in enumerate(parts))
    return [code + sep + tail]


out = []
text = open(sys.argv[1]).read().split('\n')
for l in text:
    if l.startswith('define'):
        scaled.clear()
        if re.search(r'@(act_\w+|mario_execute_\w+_action|check_common_\w+_cancels|update_sliding_angle|vec3s_set)\(', l) and '-O0' not in sys.argv: # apart: together they are more than a bank
            l = re.sub(r'\) (#\d+|local_unnamed_addr|section)', r') noinline \1', l, count=1)
    out += convert(l)
body = '\n'.join(out)
for name, args in (('fx_mul', 'i32, i32'), ('fx_div', 'i32, i32')):
    if '@%s(' % name in body and not re.search(r'^(declare|define).*@%s\(' % name, body, re.M):
        body += '\ndeclare i32 @%s(%s) nounwind readnone\n' % (name, args)
left = [l for l in body.split('\n') if re.search(r'(?<![\w%@$.-])(float|double|f(add|sub|mul|div|cmp|neg))(?![\w.-])', re.sub(r'"[^"]*"', '', l)) and not l.startswith((';', 'attributes', '!'))]
if left:
    sys.exit('left over: ' + left[0])
open(sys.argv[2], 'w', newline='\n').write(body)
for w in sorted(set(warnings)):
    print('%s: %s' % (sys.argv[1].split('/')[-1], w))
