#!/usr/bin/env python3
"""Translate SDCC f8 assembly into S1C88 assembly for s1c88asm.py.

    f8ToS1c88.py input.asm output.s

SDCC has no S1C88 backend, but its f8 backend is a close match: f8 is
little-endian, its 8-bit accumulator xl with xh forms the pair x, and y is a
16-bit accumulator, just like the S1C88's A/B/BA and HL.  Registers map as

    f8:     xl  xh  x   yl  yh  y   z   (frame pointer)
    S1C88:  A   B   BA  L   H   HL  X   Y

Differences the translation has to cover:
  * f8 sets carry to "no borrow" after a subtraction, the S1C88 to "borrow".
    The carry's polarity is tracked and branches or "XOR F, #2" fix it up.
  * f8 loads from memory set n and z, S1C88 moves set no flags; f8 inc/dec set
    every flag, S1C88 only z.  Flags are only produced when something reads
    them (backward liveness analysis).
  * The S1C88 has no 8-bit stack-relative addressing.  Functions that need it
    keep a frame pointer in Y (saved on entry); 16-bit accesses use [SP+d].
  * f8 calls push 2 bytes, S1C88 calls 3, so arguments sit one byte higher.
  * (n, y) has no S1C88 equivalent; z (X) is borrowed, or saved when live.

Zero-page scratch bytes __t0, __t1, __t2 and the word __tw must be defined by
the program (see pokemini_runtime.s).
"""

import re
import sys

R8 = {"xl": "A", "xh": "B", "yl": "L", "yh": "H"}
R16 = {"x": "BA", "y": "HL", "z": "X"}
HALVES = {"x": ("xl", "xh"), "y": ("yl", "yh"), "z": ("zl", "zh")}
ALL_REGS = frozenset(["xl", "xh", "yl", "yh", "zl", "zh"])
ALL_FLAGS = frozenset("onzc")

CONDITION_FLAGS = {
    "jrz": "z", "jrnz": "z", "jrc": "c", "jrnc": "c", "jrn": "n", "jrnn": "n",
    "jro": "o", "jrno": "o", "jrsge": "no", "jrslt": "no", "jrsgt": "zno",
    "jrsle": "zno", "jrgt": "cz", "jrle": "cz",
}
SIMPLE_BRANCH = {"jrz": "JZ", "jrnz": "JNZ", "jrn": "JNP", "jrnn": "JP",
                 "jro": "JO", "jrno": "JNO", "jrsge": "JGE", "jrslt": "JL",
                 "jrsgt": "JG", "jrsle": "JLE"}

ALU8 = {"add", "adc", "sub", "sbc", "and", "or", "xor", "cp"}
ALU16 = {"addw", "adcw", "subw", "sbcw", "orw", "xorw", "cpw"}
SHIFT8 = {"sll", "srl", "sra", "rlc", "rrc"}
SHIFT16 = {"sllw", "srlw", "sraw", "rlcw", "rrcw"}
SUBTRACTING = {"sub", "sbc", "cp", "subw", "sbcw", "cpw", "negw", "dec", "decw"}


class TranslateError(Exception):
    pass


# ------------------------------------------------------------------ parsing

class Operand:
    def __init__(self, kind, value=None, reg=None):
        self.kind = kind      # r8 r16 imm dir sp yi zi ind spind label
        self.value = value    # name, expression text or integer offset
        self.reg = reg

    def __repr__(self):
        return "%s:%s" % (self.kind, self.value)


def number(text):
    text = text.strip()
    try:
        return int(text, 0)
    except ValueError:
        return None


def parse_operand(text):
    text = text.strip()
    low = text.lower()
    if low in ("xl", "xh", "yl", "yh", "zl", "zh", "f"):
        return Operand("r8", low)
    if low in ("x", "y", "z", "sp"):
        return Operand("r16", low)
    if text.startswith("#"):
        return Operand("imm", expression(text[1:]))
    m = re.match(r"^\(\(\s*(-?\w+)\s*,\s*sp\s*\)\)$", low)
    if m:
        return Operand("spind", int(m.group(1), 0))
    m = re.match(r"^\(\s*([xyz])\s*\)$", low)
    if m:
        return Operand("ind", m.group(1))
    m = re.match(r"^\((.*),\s*(sp|y|z)\s*\)$", text, re.I)
    if m:
        base = m.group(2).lower()
        offset = m.group(1).strip()
        if base == "sp":
            return Operand("sp", int(offset, 0))
        if base == "y":
            return Operand("yi", int(offset, 0))
        return Operand("zi", expression(offset))
    return Operand("dir", expression(text))


def expression(text):
    """Rename SDCC local labels; the rest of the syntax is shared."""
    return re.sub(r"\b(\d+)\$", lambda m: LOCAL_PREFIX[1] + m.group(1), text.strip())


# The module's prefix for local labels, and the current function's: SDCC
# numbers each function's labels afresh.
LOCAL_PREFIX = ["L", "L"]
SKIP_COUNT = [0]


def split_operands(text):
    parts, depth, current = [], 0, ""
    for ch in text:
        depth += ch in "("
        depth -= ch in ")"
        if ch == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += ch
    if current.strip():
        parts.append(current)
    return parts


class Insn:
    def __init__(self, op, operands, line):
        self.op = op
        self.args = operands
        self.line = line
        self.depth = None
        self.live_out_regs = set()
        self.live_out_flags = set()
        self.live_in_regs = set()
        self.live_in_flags = set()
        self.polarity = None   # carry polarity before the instruction

    def __repr__(self):
        return "%s %s" % (self.op, self.args)


# ---------------------------------------------------------------- analysis

def regs_of(operand):
    """Registers an operand reads when used as a value or address."""
    if operand.kind == "r8" and operand.value in R8 or operand.kind == "r8" and operand.value in ("zl", "zh"):
        return {operand.value}
    if operand.kind == "r16" and operand.value in HALVES:
        return set(HALVES[operand.value])
    return address_regs(operand)


def address_regs(operand):
    if operand.kind == "yi":
        return {"yl", "yh"}
    if operand.kind == "zi":
        return {"zl", "zh"}
    if operand.kind == "ind":
        return set(HALVES[operand.value])
    return set()


def written_regs(operand):
    if operand.kind == "r8" and operand.value != "f":
        return {operand.value}
    if operand.kind == "r16" and operand.value in HALVES:
        return set(HALVES[operand.value])
    return set()


def is_memory(operand):
    return operand.kind in ("dir", "sp", "yi", "zi", "ind", "spind")


def effects(insn):
    """(regs used, regs defined, flags used, flags defined) of an f8 insn."""
    op, a = insn.op, insn.args
    use, define, fuse, fdef = set(), set(), set(), set()
    if op in ALU8 or op in ALU16 and len(a) == 2:
        for x in a:
            use |= regs_of(x)
        if op not in ("cp", "cpw"):
            define |= written_regs(a[0])
        if op in ("add", "adc", "sub", "sbc", "cp") or op in ALU16 and op not in ("orw", "xorw"):
            fdef |= set("onzc")
        else:
            fdef |= set("nz")
        if a[0].kind == "r16" and a[0].value == "sp":
            fdef = set()
            use, define = set(), set()
        if op in ("adc", "sbc", "adcw", "sbcw"):
            fuse.add("c")
    elif op in ("adcw", "sbcw"):
        use |= regs_of(a[0])
        define |= written_regs(a[0])
        fuse.add("c")
        fdef |= set("onzc")
    elif op in ("clr", "clrw"):
        define |= written_regs(a[0])
        use |= address_regs(a[0])
    elif op in ("inc", "dec", "incw", "decw", "negw"):
        use |= regs_of(a[0])
        define |= written_regs(a[0])
        fdef |= set("onzc")
    elif op == "incnw":
        use |= regs_of(a[0])
        define |= written_regs(a[0])
    elif op in ("push", "pushw"):
        use |= regs_of(a[0])
    elif op in ("pop", "popw"):
        define |= written_regs(a[0])
    elif op in SHIFT8 or op in SHIFT16:
        for x in a:
            use |= regs_of(x)
        define |= written_regs(a[0])
        fdef |= set("nzc") if len(a) == 1 else set("nz")
        if op in ("rlc", "rrc", "rlcw", "rrcw"):
            fuse.add("c")
    elif op in ("tst", "tstw"):
        use |= regs_of(a[0])
        fdef |= set("onzc")
    elif op in ("ld", "ldw"):
        dst, src = a
        use |= regs_of(src) | address_regs(dst)
        define |= written_regs(dst)
        if dst.kind in ("r8", "r16") and src.kind not in ("r8", "r16"):
            fdef |= set("nz")
    elif op == "ldwi":
        use |= {"yl", "yh", "zl", "zh"}
        define |= {"zl", "zh"}
        fdef |= set("nz")
    elif op in ("sex", "zex"):
        use |= regs_of(a[1])
        define |= written_regs(a[0])
        fdef |= set("nz") if op == "sex" else set("z")
    elif op == "mul":
        use |= regs_of(a[0])
        define |= written_regs(a[0])
        fdef |= set("nzc")
    elif op in ("bool", "boolw"):
        use |= regs_of(a[0])
        define |= written_regs(a[0])
        fdef |= set("z")
    elif op == "rot":
        use |= regs_of(a[0])
        define |= written_regs(a[0])
        fdef |= set("nz")
    elif op in ("xch", "xchw"):
        if a[0].kind == "r8" and a[0].value == "f":
            fuse |= ALL_FLAGS
            fdef |= ALL_FLAGS
        else:
            for x in a:
                use |= regs_of(x)
                define |= written_regs(x)
    elif op == "call":
        use |= ALL_REGS
        define |= ALL_REGS
        fdef |= ALL_FLAGS
    elif op in ("ret", "reti"):
        use |= ALL_REGS
    elif op == "jp":
        if a[0].kind == "label" and not a[0].local:
            use |= ALL_REGS
        elif a[0].kind != "label":
            use |= regs_of(a[0]) | ALL_REGS
    elif op in CONDITION_FLAGS:
        fuse |= set(CONDITION_FLAGS[op])
    elif op == "dnjnz":
        use |= regs_of(a[0])
        define |= written_regs(a[0])
    elif op in ("jr", "nop"):
        pass
    elif op == "pushf":
        fuse |= ALL_FLAGS
    elif op == "popf":
        fdef |= ALL_FLAGS
    else:
        raise TranslateError("unsupported instruction " + op)
    return use, define, fuse, fdef


def is_branch(insn):
    return insn.op in CONDITION_FLAGS or insn.op in ("jr", "jp", "dnjnz")


def ends_flow(insn):
    return insn.op in ("jr", "ret", "reti") or insn.op == "jp"


class Function:
    """A label followed by straight code up to the next function."""

    def __init__(self, name):
        self.name = name
        self.items = []        # Insn or ("label", name) or ("raw", text)
        self.needs_frame = False


def successors(func):
    """Map instruction index -> list of successor instruction indexes."""
    labels = {}
    index = []
    for i, item in enumerate(func.items):
        if isinstance(item, tuple) and item[0] == "label":
            labels[item[1]] = i
        if isinstance(item, Insn):
            index.append(i)
    def next_insn(i):
        for j in range(i + 1, len(func.items)):
            if isinstance(func.items[j], Insn):
                return j
        return None
    # A jump through a register goes to one of the labels of a jump table.
    table = [n for item in func.items if isinstance(item, tuple) and item[0] == "raw"
             for n in re.findall(r"[A-Za-z_.$][\w.$]*", item[1]) if n in labels]
    succ = {}
    for i in index:
        insn = func.items[i]
        out = []
        if insn.op == "jp" and insn.args[0].kind == "r16":
            out += [n for n in (next_insn(labels[t] - 1) for t in table) if n is not None]
        if not ends_flow(insn):
            n = next_insn(i)
            if n is not None:
                out.append(n)
        if is_branch(insn):
            target = insn.args[-1]
            if target.kind == "label" and target.local:
                if target.value not in labels:
                    raise TranslateError("%s: unknown label %s" % (insn.line, target.value))
                n = next_insn(labels[target.value] - 1) if labels[target.value] > 0 else next_insn(-1)
                if n is not None:
                    out.append(n)
        succ[i] = out
    return succ


def analyse(func):
    succ = successors(func)
    insns = [i for i in succ]
    # Stack depth, forward.
    first = insns[0] if insns else None
    if first is not None:
        func.items[first].depth = 0
    work = [first] if first is not None else []
    while work:
        i = work.pop()
        insn = func.items[i]
        d = insn.depth + stack_change(insn)
        for s in succ[i]:
            if func.items[s].depth is None:
                func.items[s].depth = d
                work.append(s)
            elif func.items[s].depth != d:
                raise TranslateError("%s: stack depth %d vs %d" % (func.items[s].line, func.items[s].depth, d))
    # Liveness, backward to a fixed point.
    eff = {i: effects(func.items[i]) for i in insns}
    changed = True
    while changed:
        changed = False
        for i in reversed(insns):
            insn = func.items[i]
            out_r, out_f = set(), set()
            for s in succ[i]:
                out_r |= func.items[s].live_in_regs
                out_f |= func.items[s].live_in_flags
            use, define, fuse, fdef = eff[i]
            in_r = use | (out_r - define)
            in_f = fuse | (out_f - fdef)
            if in_r != insn.live_in_regs or in_f != insn.live_in_flags or \
                    out_r != insn.live_out_regs or out_f != insn.live_out_flags:
                insn.live_in_regs, insn.live_in_flags = in_r, in_f
                insn.live_out_regs, insn.live_out_flags = out_r, out_f
                changed = True
    func.needs_frame = any(
        isinstance(func.items[i], Insn) and uses_byte_stack(func.items[i]) for i in insns)
    return succ


def stack_change(insn):
    if insn.op in ("push", "pushf"):
        return 1
    if insn.op in ("pop", "popf"):
        return -1
    if insn.op == "pushw":
        return 2
    if insn.op == "popw":
        return -2
    if insn.op == "addw" and insn.args[0].kind == "r16" and insn.args[0].value == "sp":
        v = number(insn.args[1].value)
        if v is None:
            raise TranslateError("%s: unknown stack adjustment" % insn.line)
        return -v
    if insn.op == "ldw" and insn.args[0].kind == "r16" and insn.args[0].value == "sp":
        raise TranslateError("%s: ldw sp is not supported" % insn.line)
    return 0


def uses_byte_stack(insn):
    """True if the instruction touches a stack byte (needs the frame pointer)."""
    if insn.op in ("ldw", "pushw", "addw", "subw", "adcw", "sbcw", "cpw", "orw", "xorw",
                   "xchw") and not any(a.kind == "r8" for a in insn.args):
        # 16-bit accesses go through [SP+d] except these.
        return insn.op in ("incw", "decw", "rlcw", "rrcw") and insn.args[0].kind == "sp"
    if insn.op in ("incw", "decw", "rlcw", "rrcw", "clrw", "tstw", "sllw", "srlw", "sraw") \
            and insn.args and insn.args[0].kind == "sp":
        return True
    return any(a.kind == "sp" for a in insn.args)


# ---------------------------------------------------------------- emission

class Emitter:
    def __init__(self):
        self.out = []
        self.skip = 0

    def emit(self, text):
        self.out.append("\t" + text)

    def label(self):
        SKIP_COUNT[0] += 1
        return "%sskip%d" % (LOCAL_PREFIX[0], SKIP_COUNT[0])


class Translator:
    def __init__(self, name):
        self.name = name
        self.e = Emitter()
        self.func = None
        self.extra = 0        # bytes pushed by the translation itself

    # -------------------------------------------------- operand helpers

    def stack_offset(self, n, insn):
        """S1C88 SP offset of f8 (n, sp) at this instruction."""
        k = insn.depth
        if n >= k + 2:
            n += 1 + (2 if self.func.needs_frame else 0)
        elif n >= k:
            raise TranslateError("%s: access to the return address" % insn.line)
        return n + self.extra

    def frame_offset(self, n, insn):
        k = insn.depth
        if n >= k + 2:
            n += 3
        elif n >= k:
            raise TranslateError("%s: access to the return address" % insn.line)
        return n - k

    def dead(self, insn, regs):
        """True if none of the f8 registers is read by or live after insn."""
        use, _, _, _ = effects(insn)
        busy = insn.live_out_regs | use
        return not (set(regs) & busy)

    def flags_live(self, insn, flags):
        return bool(set(flags) & insn.live_out_flags)

    def mem8(self, op, insn, offset=0):
        """(setup, operand text, teardown, setup clobbers flags) for a byte."""
        if op.kind == "dir":
            return [], "[%s]" % plus(op.value, offset), [], False
        if op.kind == "sp":
            if not self.func.needs_frame:
                raise TranslateError("%s: byte stack access without frame" % insn.line)
            return [], "[Y+%d]" % (self.frame_offset(op.value, insn) + offset), [], False
        if op.kind == "ind" and op.value == "y" and offset == 0:
            return [], "[HL]", [], False
        if op.kind == "ind" and op.value == "z":
            if offset == 0:
                return [], "[X]", [], False
            return [], "[X+%d]" % offset, [], False
        if op.kind == "zi":
            v = number(op.value)
            if v is not None and -128 <= v + offset <= 127:
                return [], "[X+%d]" % (v + offset), [], False
            setup = ["ADD X, #%s" % plus(op.value, offset)]
            if self.dead(insn, ("zl", "zh")) and not written_regs_of_insn(insn) & {"zl", "zh"}:
                return setup, "[X]", [], True
            self.extra += 2
            return ["PUSH X"] + setup, "[X]", ["POP X"], True
        if op.kind in ("yi", "ind") and op.value in (0, "y") or op.kind == "yi" and op.value + offset == 0:
            n = (op.value if op.kind == "yi" else 0) + offset
            if n == 0:
                return [], "[HL]", [], False
        if op.kind in ("yi", "ind") and (op.kind == "ind" and op.value == "y" or op.kind == "yi"):
            n = (op.value if op.kind == "yi" else 0) + offset
            if n <= 127:
                if self.dead(insn, ("zl", "zh")):
                    return ["MOV X, HL"], "[X+%d]" % n, [], False
                self.extra += 2
                return ["PUSH X", "MOV X, HL"], "[X+%d]" % n, ["POP X"], False
            if self.dead(insn, ("zl", "zh")):
                return ["MOV X, HL", "ADD X, #%d" % n], "[X]", [], True
            self.extra += 2
            return ["PUSH X", "MOV X, HL", "ADD X, #%d" % n], "[X]", ["POP X"], True
        if op.kind == "ind" and op.value == "x":
            self.extra += 2
            return ["PUSH HL", "MOV HL, BA"] + (["ADD HL, #%d" % offset] if offset else []), \
                "[HL]", ["POP HL"], bool(offset)
        raise TranslateError("%s: unsupported memory operand %s" % (insn.line, op))

    def done_mem(self, teardown):
        for t in teardown:
            self.e.emit(t)
            if t.startswith("POP"):
                self.extra -= 2

    def scratch8(self, insn, avoid=()):
        """A free S1C88 byte register (A, B, L, H) or None."""
        for f8reg, reg in (("xh", "B"), ("xl", "A"), ("yl", "L"), ("yh", "H")):
            if reg not in avoid and self.dead(insn, (f8reg,)) and f8reg not in written_regs_of_insn(insn):
                return reg
        return None

    def scratch16(self, insn, avoid=()):
        for f8reg, reg in (("x", "BA"), ("z", "X"), ("y", "HL")):
            if reg not in avoid and self.dead(insn, HALVES[f8reg]) and \
                    not set(HALVES[f8reg]) & written_regs_of_insn(insn):
                return reg
        return None

    # -------------------------------------------------- byte reads/writes

    def load8(self, reg, op, insn):
        """Load an f8 byte operand into S1C88 register reg (no flags)."""
        if op.kind == "r8":
            src = op.value
            if src in R8:
                if R8[src] != reg:
                    self.e.emit("MOV %s, %s" % (reg, R8[src]))
                return
            # zl / zh
            self.e.emit("MOV [__tw], X")
            self.e.emit("MOV %s, [__tw%s]" % (reg, "+1" if src == "zh" else ""))
            return
        if op.kind == "imm":
            self.e.emit("MOV %s, #%s" % (reg, op.value))
            return
        setup, text, teardown, _ = self.mem8(op, insn)
        for s in setup:
            self.e.emit(s)
        self.e.emit("MOV %s, %s" % (reg, text))
        self.done_mem(teardown)

    def store8(self, op, reg, insn):
        """Store S1C88 register reg into an f8 byte operand (no flags)."""
        if op.kind == "r8":
            dst = op.value
            if dst in R8:
                if R8[dst] != reg:
                    self.e.emit("MOV %s, %s" % (R8[dst], reg))
                return
            self.e.emit("MOV [__tw], X")
            self.e.emit("MOV [__tw%s], %s" % ("+1" if dst == "zh" else "", reg))
            self.e.emit("MOV X, [__tw]")
            return
        setup, text, teardown, _ = self.mem8(op, insn)
        for s in setup:
            self.e.emit(s)
        self.e.emit("MOV %s, %s" % (text, reg))
        self.done_mem(teardown)

    def set_nz8(self, reg):
        """Set S and Z from a byte register, keeping C and O."""
        self.e.emit("OR A, A" if reg == "A" else "OR %s, #0" % reg)

    # -------------------------------------------------- per instruction

    def translate(self, insn):
        op = insn.op
        handler = getattr(self, "op_" + op, None)
        if handler is None:
            if op in ALU8:
                return self.alu8(insn)
            if op in ALU16:
                return self.alu16(insn)
            if op in SHIFT8:
                return self.shift8(insn)
            if op in SHIFT16:
                return self.shift16(insn)
            if op in SIMPLE_BRANCH:
                return self.e.emit("%s %s" % (SIMPLE_BRANCH[op], insn.args[0].value))
            raise TranslateError("%s: no translation for %s" % (insn.line, op))
        handler(insn)

    def need_polarity(self, insn, wanted):
        """Make the S1C88 carry mean what the next consumer expects."""
        if insn.polarity is None:
            raise TranslateError("%s: carry of unknown polarity" % insn.line)
        if insn.polarity != wanted:
            self.e.emit("XOR F, #0x02")

    # 8-bit arithmetic ------------------------------------------------

    def alu8(self, insn):
        op = insn.op
        dst, src = insn.args
        name = {"cp": "CMP"}.get(op, op.upper())
        if op == "adc":
            self.need_polarity(insn, "same")
        if op == "sbc":
            self.need_polarity(insn, "inv")
        if dst.kind == "r8" and dst.value == "xl":
            self.alu8_a(name, src, insn)
            return
        if dst.kind == "r8" and dst.value == "xh":
            self.e.emit("XCHG A, B")
            self.alu8_a(name, Operand("r8", "xh") if src.kind == "r8" and src.value == "xl" else src, insn,
                        swapped=True)
            self.e.emit("XCHG A, B")
            return
        # Memory or other register destination: compute in A.
        save = not self.dead(insn, ("xl",)) or src.kind == "r8" and src.value == "xl"
        if save:
            self.e.emit("MOV [__t1], A")
        self.load8("A", dst, insn)
        if src.kind == "r8" and src.value == "xl":
            self.alu_emit(name, "A", "[__t1]", insn)
        else:
            self.alu8_a(name, src, insn)
        if op != "cp":
            self.store8(dst, "A", insn)
        if save:
            self.e.emit("MOV A, [__t1]")

    def alu_emit(self, name, dst, operand, insn):
        """name dst, operand. The PokeMini emulator leaves out the incoming carry
        when it sets the carry of ADC and SBC (SBC of equal values with a borrow
        in, ADC of 0xFF with a carry in): when that carry is used, add or take
        the carry separately, which is right on the emulator and the hardware."""
        if name not in ("ADC", "SBC") or not self.flags_live(insn, "c"):
            self.e.emit("%s %s, %s" % (name, dst, operand))
            return
        if self.flags_live(insn, "no"):
            raise TranslateError("%s: carry and sign of %s both used" % (insn.line, name))
        plain, step = ("ADD", "INC") if name == "ADC" else ("SUB", "DEC")
        no_carry, carried, done = self.e.label(), self.e.label(), self.e.label()
        self.e.emit("JNC %s" % no_carry)
        self.e.emit("%s %s, %s" % (plain, dst, operand))
        self.e.emit("JC %s" % carried)
        self.e.emit("%s %s, #1" % (plain, dst))
        self.e.emit("JMP %s" % done)
        self.e.out.append("%s:" % carried)
        self.e.emit("%s %s" % (step, dst))   # the carry stays set
        self.e.emit("JMP %s" % done)
        self.e.out.append("%s:" % no_carry)
        self.e.emit("%s %s, %s" % (plain, dst, operand))
        self.e.out.append("%s:" % done)

    def alu8_a(self, name, src, insn, swapped=False):
        """name A, src for an f8 source operand (A holds the accumulator)."""
        if src.kind == "imm":
            self.alu_emit(name, "A", "#%s" % src.value, insn)
        elif src.kind == "r8":
            reg = src.value
            if swapped and reg == "xh":
                self.alu_emit(name, "A", "B", insn)       # B holds the original xl
            elif reg == "xh":
                self.alu_emit(name, "A", "B", insn)
            elif reg in ("yl", "yh"):
                self.e.emit("MOV [__t0], %s" % R8[reg])
                self.alu_emit(name, "A", "[__t0]", insn)
            elif reg in ("zl", "zh"):
                self.e.emit("MOV [__tw], X")
                self.alu_emit(name, "A", "[__tw%s]" % ("+1" if reg == "zh" else ""), insn)
            else:
                raise TranslateError("%s: bad operand" % insn.line)
        else:
            setup, text, teardown, clobbers = self.mem8(src, insn)
            if clobbers and "c" in insn.live_in_flags:
                raise TranslateError("%s: address arithmetic would lose the carry" % insn.line)
            for s in setup:
                self.e.emit(s)
            self.alu_emit(name, "A", text, insn)
            self.done_mem(teardown)

    def op_inc(self, insn):
        self.incdec(insn, "INC", "ADD")

    def op_dec(self, insn):
        self.incdec(insn, "DEC", "SUB")

    def incdec(self, insn, short, long):
        target = insn.args[0]
        full = self.flags_live(insn, "onc")
        if target.kind == "r8" and target.value in R8:
            reg = R8[target.value]
            if not full:
                self.e.emit("%s %s" % (short, reg))
                if self.flags_live(insn, "n"):
                    self.set_nz8(reg)
            elif reg == "A":
                self.e.emit("%s A, #1" % long)
            elif reg == "B":
                self.e.emit("XCHG A, B")
                self.e.emit("%s A, #1" % long)
                self.e.emit("XCHG A, B")
            else:
                raise TranslateError("%s: full flags of inc/dec on %s" % (insn.line, reg))
            return
        if target.kind == "dir" and not full:
            # INC/DEC [N+nn] or a byte register round trip.
            reg = self.scratch8(insn)
            if reg is None:
                self.e.emit("MOV [__t1], A")
                reg = "A"
            self.load8(reg, target, insn)
            self.e.emit("%s %s" % (short, reg))
            if self.flags_live(insn, "n"):
                self.set_nz8(reg)
            self.store8(target, reg, insn)
            if reg == "A" and not self.scratch8(insn) == "A":
                self.e.emit("MOV A, [__t1]")
            return
        # Memory: through A, keeping A when it is live.
        save = not self.dead(insn, ("xl",))
        if save:
            self.e.emit("MOV [__t1], A")
        self.load8("A", target, insn)
        if full:
            self.e.emit("%s A, #1" % long)
        else:
            self.e.emit("%s A" % short)
            if self.flags_live(insn, "n"):
                self.set_nz8("A")
        self.store8(target, "A", insn)
        if save:
            self.e.emit("MOV A, [__t1]")

    def op_clr(self, insn):
        target = insn.args[0]
        if target.kind == "r8":
            self.e.emit("MOV %s, #0" % R8[target.value]) if target.value in R8 else \
                self.store_imm8(target, "0", insn)
            return
        self.store_imm8(target, "0", insn)

    def store_imm8(self, target, value, insn):
        if target.kind == "ind" and target.value in ("y", "z"):
            self.e.emit("MOV %s, #%s" % ("[HL]" if target.value == "y" else "[X]", value))
            return
        reg = self.scratch8(insn)
        if reg is None:
            self.e.emit("MOV [__t1], A")
            self.e.emit("MOV A, #%s" % value)
            self.store8(target, "A", insn)
            self.e.emit("MOV A, [__t1]")
            return
        self.e.emit("MOV %s, #%s" % (reg, value))
        self.store8(target, reg, insn)

    def op_tst(self, insn):
        target = insn.args[0]
        if "o" in insn.live_out_flags:
            raise TranslateError("%s: parity flag after tst" % insn.line)
        if target.kind == "r8" and target.value in R8:
            self.e.emit("CMP %s, #0" % R8[target.value])
            return
        reg = self.scratch8(insn)
        save = reg is None
        if save:
            self.e.emit("MOV [__t1], A")
            reg = "A"
        self.load8(reg, target, insn)
        self.e.emit("CMP %s, #0" % reg)
        if save:
            self.e.emit("MOV A, [__t1]")

    def op_push(self, insn):
        src = insn.args[0]
        if src.kind == "r8" and src.value in R8:
            self.e.emit("PUSH %s" % R8[src.value])
            return
        reg = self.scratch8(insn)
        if reg is None:
            self.e.emit("MOV [__t1], A")
            self.load8("A", src, insn)
            self.e.emit("PUSH A")
            self.e.emit("MOV A, [__t1]")
            return
        self.load8(reg, src, insn)
        self.e.emit("PUSH %s" % reg)

    def op_pushw(self, insn):
        src = insn.args[0]
        if src.kind == "r16" and src.value in R16:
            self.e.emit("PUSH %s" % R16[src.value])
            return
        reg = self.scratch16(insn)
        if reg is None:
            self.e.emit("MOV [__tw], HL")
            self.load16("HL", src, insn)
            self.e.emit("PUSH HL")
            self.e.emit("MOV HL, [__tw]")
            return
        self.load16(reg, src, insn)
        self.e.emit("PUSH %s" % reg)

    def op_popw(self, insn):
        dst = insn.args[0]
        if dst.kind == "r16" and dst.value in R16:
            self.e.emit("POP %s" % R16[dst.value])
            return
        raise TranslateError("%s: popw into %s" % (insn.line, dst))

    def op_pop(self, insn):
        dst = insn.args[0]
        if dst.kind == "r8" and dst.value in R8:
            self.e.emit("POP %s" % R8[dst.value])
            return
        raise TranslateError("%s: pop into %s" % (insn.line, dst))

    def op_ld(self, insn):
        dst, src = insn.args
        if dst.kind == "r8":
            if dst.value in R8:
                reg = R8[dst.value]
                if src.kind in ("imm", "r8") or is_memory(src):
                    if src.kind == "yi" or src.kind == "ind" and src.value == "y":
                        setup, text, teardown, clobbers = self.mem8(src, insn)
                        for s in setup:
                            self.e.emit(s)
                        self.e.emit("MOV %s, %s" % (reg, text))
                        self.done_mem(teardown)
                    else:
                        self.load8(reg, src, insn)
                    if src.kind != "r8" and self.flags_live(insn, "nz"):
                        self.set_nz8(reg)
                    return
            else:
                # zl / zh destination
                reg = self.scratch8(insn)
                save = reg is None
                if save:
                    self.e.emit("MOV [__t1], A")
                    reg = "A"
                self.load8(reg, src, insn)
                if src.kind != "r8" and self.flags_live(insn, "nz"):
                    self.set_nz8(reg)
                self.store8(dst, reg, insn)
                if save:
                    self.e.emit("MOV A, [__t1]")
                return
        # Store: source is a register.
        if src.kind == "r8" and src.value in R8:
            self.store8(dst, R8[src.value], insn)
            return
        if src.kind == "r8":
            reg = self.scratch8(insn)
            save = reg is None
            if save:
                self.e.emit("MOV [__t1], A")
                reg = "A"
            self.load8(reg, src, insn)
            self.store8(dst, reg, insn)
            if save:
                self.e.emit("MOV A, [__t1]")
            return
        raise TranslateError("%s: unsupported ld" % insn.line)

    def op_xch(self, insn):
        a, b = insn.args
        names = (a.value if a.kind == "r8" else None, b.value if b.kind == "r8" else None)
        if names in (("xl", "xh"), ("xh", "xl")):
            self.e.emit("XCHG A, B")
        elif names in (("yl", "yh"), ("yh", "yl")):
            self.e.emit("MOV [__t0], L")
            self.e.emit("MOV L, H")
            self.e.emit("MOV H, [__t0]")
        elif names[0] == "xl" and b.kind == "ind" and b.value == "y":
            self.e.emit("XCHG A, [HL]")
        elif names[0] in R8 and is_memory(b):
            reg = R8[names[0]]
            self.e.emit("MOV [__t1], %s" % reg)
            self.load8(reg, b, insn)
            other = "B" if reg != "B" else "A"
            self.e.emit("PUSH %s" % other)
            self.e.emit("MOV %s, [__t1]" % other)
            self.store8(b, other, insn)
            self.e.emit("POP %s" % other)
        else:
            raise TranslateError("%s: unsupported xch" % insn.line)

    def op_rot(self, insn):
        reg = insn.args[0]
        count = number(insn.args[1].value)
        if reg.kind != "r8" or reg.value not in ("xl", "xh") or count is None:
            raise TranslateError("%s: unsupported rot" % insn.line)
        r = R8[reg.value]
        if reg.value == "xh":
            self.e.emit("XCHG A, B")
        if count == 4:
            self.e.emit("SWAP A")
            if self.flags_live(insn, "nz"):
                self.set_nz8("A")
        else:
            for _ in range(count):
                self.e.emit("ROL A")
        if reg.value == "xh":
            self.e.emit("XCHG A, B")

    def op_bool(self, insn):
        reg = insn.args[0]
        if reg.kind != "r8" or reg.value != "xl":
            raise TranslateError("%s: unsupported bool" % insn.line)
        self.e.emit("CMP A, #1")
        self.e.emit("MOV A, #1")
        self.e.emit("SBC A, #0")

    def op_boolw(self, insn):
        reg = insn.args[0]
        if reg.kind != "r16" or reg.value not in ("x", "y"):
            raise TranslateError("%s: unsupported boolw" % insn.line)
        name = R16[reg.value]
        self.e.emit("CMP %s, #1" % name)
        self.e.emit("MOV %s, #1" % name)
        self.e.emit("SBC %s, #0" % name)

    def shift8(self, insn):
        op = insn.op
        target = insn.args[0]
        name = {"sll": "SHL", "srl": "SHR", "sra": "SAR", "rlc": "ROLC", "rrc": "RORC"}[op]
        if op in ("rlc", "rrc"):
            self.need_polarity(insn, "same")
        if target.kind == "r8" and target.value == "xl":
            self.e.emit("%s A" % name)
        elif target.kind == "r8" and target.value == "xh":
            self.e.emit("%s B" % name)
        elif target.kind == "r8" and target.value in R8:
            reg = R8[target.value]
            self.e.emit("MOV [__t0], %s" % reg)
            self.e.emit("%s [__t0]" % name)
            self.e.emit("MOV %s, [__t0]" % reg)
        elif target.kind == "ind" and target.value == "y":
            self.e.emit("%s [HL]" % name)
        elif target.kind == "dir":
            reg = self.scratch8(insn) or None
            if reg in ("A", "B"):
                self.load8(reg, target, insn)
                self.e.emit("%s %s" % (name, reg))
                self.store8(target, reg, insn)
            else:
                self.e.emit("MOV [__t1], A")
                self.load8("A", target, insn)
                self.e.emit("%s A" % name)
                self.store8(target, "A", insn)
                self.e.emit("MOV A, [__t1]")
        else:
            save = not self.dead(insn, ("xl",))
            if save:
                self.e.emit("MOV [__t1], A")
            self.load8("A", target, insn)
            self.e.emit("%s A" % name)
            self.store8(target, "A", insn)
            if save:
                self.e.emit("MOV A, [__t1]")

    # 16-bit ----------------------------------------------------------

    def load16(self, reg, op, insn):
        """Load an f8 word operand into S1C88 register reg (no flags)."""
        if op.kind == "r16":
            if op.value == "sp":
                self.e.emit("MOV %s, SP" % reg)
            elif R16[op.value] != reg:
                self.e.emit("MOV %s, %s" % (reg, R16[op.value]))
        elif op.kind == "imm":
            self.e.emit("MOV %s, #%s" % (reg, op.value))
        elif op.kind == "dir":
            self.e.emit("MOV %s, [%s]" % (reg, op.value))
        elif op.kind == "sp":
            self.e.emit("MOV %s, [SP+%d]" % (reg, self.stack_offset(op.value, insn)))
        elif op.kind == "ind":
            base = {"y": "HL", "z": "X", "x": None}[op.value]
            if base is None:
                if reg == "HL":
                    self.e.emit("MOV HL, BA")
                    self.e.emit("MOV HL, [HL]")
                else:
                    self.e.emit("PUSH HL")
                    self.extra += 2
                    self.e.emit("MOV HL, BA")
                    self.e.emit("MOV %s, [HL]" % reg)
                    self.e.emit("POP HL")
                    self.extra -= 2
            else:
                self.e.emit("MOV %s, [%s]" % (reg, base))
        elif op.kind in ("yi", "zi"):
            lo, hi = {"BA": ("A", "B"), "HL": ("L", "H"), "X": (None, None)}[reg]
            n = op.value if op.kind == "yi" else number(op.value)
            if op.kind == "yi" and n == 0:
                self.e.emit("MOV %s, [HL]" % reg)
                return
            if op.kind == "zi" and n == 0:
                self.e.emit("MOV %s, [X]" % reg)
                return
            if lo is None:
                # Into X: go through the word scratch.
                tmp = "HL" if reg != "HL" and self.dead(insn, ("yl", "yh")) and op.kind == "zi" else None
                if tmp:
                    self.load16(tmp, op, insn)
                    self.e.emit("MOV X, HL")
                    return
                setup, text, teardown, _ = self.mem8(op, insn)
                for s in setup:
                    self.e.emit(s)
                self.e.emit("MOV [__t1], A")
                self.e.emit("MOV A, %s" % text)
                self.e.emit("MOV [__tw], A")
                self.e.emit("MOV A, %s" % bump(text, 1))
                self.e.emit("MOV [__tw+1], A")
                self.e.emit("MOV A, [__t1]")
                self.done_mem(teardown)
                self.e.emit("MOV X, [__tw]")
                return
            if op.kind == "yi" and reg == "HL":
                if not self.flags_live(insn, ALL_FLAGS) and "c" not in insn.live_in_flags:
                    self.e.emit("ADD HL, #%d" % n)
                    self.e.emit("MOV HL, [HL]")
                    return
            setup, text, teardown, _ = self.mem8(op, insn)
            for s in setup:
                self.e.emit(s)
            if op.kind == "yi" and reg == "HL":
                self.e.emit("MOV L, %s" % text)        # X points at the data
                self.e.emit("MOV H, %s" % bump(text, 1))
            else:
                self.e.emit("MOV %s, %s" % (lo, text))
                self.e.emit("MOV %s, %s" % (hi, bump(text, 1)))
            self.done_mem(teardown)
        elif op.kind == "spind":
            raise TranslateError("%s: load through ((n, sp))" % insn.line)
        else:
            raise TranslateError("%s: unsupported word operand %s" % (insn.line, op))

    def store16(self, op, reg, insn):
        if op.kind == "r16":
            if op.value == "sp":
                raise TranslateError("%s: write to sp" % insn.line)
            if R16[op.value] != reg:
                self.e.emit("MOV %s, %s" % (R16[op.value], reg))
        elif op.kind == "dir":
            self.e.emit("MOV [%s], %s" % (op.value, reg))
        elif op.kind == "sp":
            self.e.emit("MOV [SP+%d], %s" % (self.stack_offset(op.value, insn), reg))
        elif op.kind == "ind" and op.value in ("y", "z"):
            self.e.emit("MOV [%s], %s" % ("HL" if op.value == "y" else "X", reg))
        elif op.kind == "ind" and op.value == "x":
            if reg == "X":
                self.e.emit("PUSH HL")
                self.e.emit("MOV HL, BA")
                self.e.emit("MOV [HL], X")
                self.e.emit("POP HL")
            else:
                raise TranslateError("%s: store through x" % insn.line)
        elif op.kind in ("yi", "zi"):
            n = op.value if op.kind == "yi" else number(op.value)
            if n == 0:
                self.e.emit("MOV [%s], %s" % ("HL" if op.kind == "yi" else "X", reg))
                return
            if reg == "X":
                if op.kind == "zi":
                    raise TranslateError("%s: ldw (nn, z), z" % insn.line)
                self.e.emit("MOV [__tw], X")
                setup, text, teardown, _ = self.mem8(op, insn)
                for s in setup:
                    self.e.emit(s)
                self.e.emit("MOV [__t1], A")
                self.e.emit("MOV A, [__tw]")
                self.e.emit("MOV %s, A" % text)
                self.e.emit("MOV A, [__tw+1]")
                self.e.emit("MOV %s, A" % bump(text, 1))
                self.e.emit("MOV A, [__t1]")
                self.done_mem(teardown)
                return
            lo, hi = {"BA": ("A", "B"), "HL": ("L", "H")}[reg]
            if op.kind == "yi" and reg == "HL":
                # Pointer and value are both HL.
                self.e.emit("MOV [__tw], HL")
                tmp = "X" if self.dead(insn, ("zl", "zh")) else None
                if tmp is None:
                    self.e.emit("PUSH X")
                self.e.emit("MOV X, HL")
                self.e.emit("MOV H, [__tw+1]")
                self.e.emit("MOV [X+%d], L" % n)
                self.e.emit("MOV [X+%d], H" % (n + 1))
                if tmp is None:
                    self.e.emit("POP X")
                return
            setup, text, teardown, _ = self.mem8(op, insn)
            for s in setup:
                self.e.emit(s)
            self.e.emit("MOV %s, %s" % (text, lo))
            self.e.emit("MOV %s, %s" % (bump(text, 1), hi))
            self.done_mem(teardown)
        elif op.kind == "spind":
            ptr = self.scratch16(insn, avoid=(reg,))
            if ptr is None or ptr == "BA":   # there is no [BA]
                self.e.emit("PUSH X")
                self.extra += 2
                self.e.emit("MOV X, [SP+%d]" % self.stack_offset(op.value, insn))
                self.e.emit("MOV [X], %s" % reg)
                self.e.emit("POP X")
                self.extra -= 2
                return
            self.e.emit("MOV %s, [SP+%d]" % (ptr, self.stack_offset(op.value, insn)))
            self.e.emit("MOV [%s], %s" % (ptr, reg))
        else:
            raise TranslateError("%s: unsupported word destination %s" % (insn.line, op))

    def set_nz16(self, reg, insn):
        if self.flags_live(insn, "oc") :
            raise TranslateError("%s: 16-bit flags with carry live" % insn.line)
        self.e.emit("CMP %s, #0" % reg)

    def op_ldw(self, insn):
        dst, src = insn.args
        if dst.kind == "r16" and dst.value in R16:
            reg = R16[dst.value]
            if src.kind == "spind":
                raise TranslateError("%s: unsupported ldw" % insn.line)
            self.load16(reg, src, insn)
            if src.kind != "r16" and self.flags_live(insn, "nz"):
                self.set_nz16(reg, insn)
            return
        if dst.kind == "r16" and dst.value == "sp":
            raise TranslateError("%s: ldw sp" % insn.line)
        if src.kind == "r16" and src.value in R16:
            self.store16(dst, R16[src.value], insn)
            return
        raise TranslateError("%s: unsupported ldw" % insn.line)

    def op_ldwi(self, insn):
        dst, src = insn.args
        # (n, y) = (z); z += 2
        reg = self.scratch16(insn, avoid=("HL", "X"))
        if reg is None:
            self.e.emit("MOV [__t1], A")
            self.e.emit("MOV A, [X]")
            self.store8(dst, "A", insn)
            self.e.emit("INC X")
            self.e.emit("MOV A, [X]")
            self.store8(Operand("yi", dst.value + 1), "A", insn)
            self.e.emit("INC X")
            self.e.emit("MOV A, [__t1]")
            return
        self.e.emit("MOV %s, [X]" % reg)
        self.store16(dst, reg, insn)
        self.e.emit("INC X")
        self.e.emit("INC X")

    def alu16(self, insn):
        op = insn.op
        if len(insn.args) == 1:   # adcw r: r + c; sbcw r: r - 1 + c
            reg = insn.args[0]
            if reg.kind != "r16" or reg.value not in R16:
                raise TranslateError("%s: unsupported %s" % (insn.line, op))
            self.need_polarity(insn, "same" if op == "adcw" else "inv")
            name = "ADC" if op == "adcw" else "SBC"
            if reg.value != "z":
                self.alu_emit(name, R16[reg.value], "#0", insn)
                return
            keep = not self.dead(insn, ("xl", "xh"))   # X has no ADC or SBC: work in BA
            if keep:
                self.e.emit("PUSH BA")
            self.e.emit("MOV BA, X")
            self.alu_emit(name, "BA", "#0", insn)
            self.e.emit("MOV X, BA")
            if keep:
                self.e.emit("POP BA")
            return
        dst, src = insn.args
        if dst.kind == "r16" and dst.value == "sp":
            self.adjust_sp(insn, number(src.value))
            return
        if op in ("adcw",):
            self.need_polarity(insn, "same")
        if op in ("sbcw",):
            self.need_polarity(insn, "inv")
        name = {"addw": "ADD", "adcw": "ADC", "subw": "SUB", "sbcw": "SBC", "cpw": "CMP"}.get(op)
        if dst.kind == "r16" and dst.value in R16:
            reg = R16[dst.value]
            if op in ("orw", "xorw"):
                self.bitwise16(insn, reg, src)
                return
            if reg == "X" and name in ("ADC", "SBC", "CMP") and src.kind in ("imm", "r16"):
                # X has only ADD and SUB: work in BA or HL (moves keep the flags).
                work, halves = ("HL", ("yl", "yh")) if src.kind == "r16" and src.value == "x" else ("BA", ("xl", "xh"))
                keep = not self.dead(insn, halves) or name == "CMP"
                if keep:
                    self.e.emit("PUSH %s" % work)
                self.e.emit("MOV %s, X" % work)
                self.alu_emit(name, work, "#" + src.value if src.kind == "imm" else R16[src.value], insn)
                if name != "CMP":
                    self.e.emit("MOV X, %s" % work)
                if keep:
                    self.e.emit("POP %s" % work)
                return
            if src.kind == "imm":
                # The ldw y, sp / addw y, #n idiom takes the address of a stack byte.
                prev = self.previous
                if prev is not None and prev.op == "ldw" and prev.args[1].kind == "r16" and \
                        prev.args[1].value == "sp" and prev.args[0].kind == "r16" and \
                        prev.args[0].value == dst.value and name == "ADD":
                    n = number(src.value)
                    if n is not None:
                        self.e.emit("ADD %s, #%d" % (reg, self.stack_offset(n, insn) - self.extra))
                        return
                self.alu_emit(name, reg, "#%s" % src.value, insn)
                return
            if src.kind == "r16" and src.value in R16:
                other = R16[src.value]
                if reg in ("BA", "HL") or other in ("BA", "HL") and name in ("ADD", "SUB"):
                    self.alu_emit(name, reg, other, insn)
                    return
                raise TranslateError("%s: %s %s, %s" % (insn.line, name, reg, other))
            # Memory source: load into a free word register first.
            tmp = self.scratch16(insn, avoid=(reg,))
            if reg == "X" and tmp == "X":
                tmp = None
            if tmp is not None and (reg in ("BA", "HL") or tmp in ("BA", "HL") and name in ("ADD", "SUB")):
                self.load16(tmp, src, insn)
                self.alu_emit(name, reg, tmp, insn)
                return
            if reg == "X" and name in ("ADC", "SBC", "CMP"):
                saved = [r for r, halves in (("BA", ("xl", "xh")), ("HL", ("yl", "yh")))
                         if not self.dead(insn, halves) or name == "CMP"]
                for r in saved:
                    self.e.emit("PUSH %s" % r)
                    self.extra += 2
                self.load16("HL", src, insn)
                self.e.emit("MOV BA, X")
                self.alu_emit(name, "BA", "HL", insn)
                if name != "CMP":
                    self.e.emit("MOV X, BA")
                for r in reversed(saved):
                    self.e.emit("POP %s" % r)
                    self.extra -= 2
                return
            other = "BA" if reg != "BA" else "HL"
            self.e.emit("PUSH %s" % other)
            self.extra += 2
            self.load16(other, src, insn)
            self.alu_emit(name, reg, other, insn)
            self.e.emit("POP %s" % other)
            self.extra -= 2
            return
        # Memory destination (addw (n, sp), y and friends).
        if src.kind != "r16" or src.value != "y":
            raise TranslateError("%s: unsupported %s" % (insn.line, op))
        tmp = self.scratch16(insn, avoid=("HL", "X"))
        if tmp is None:
            self.e.emit("PUSH BA")
            self.extra += 2
        self.load16("BA", dst, insn)
        if op in ("orw", "xorw"):
            self.bitwise16(insn, "BA", src)
        else:
            self.alu_emit(name, "BA", "HL", insn)
        self.store16(dst, "BA", insn)
        if tmp is None:
            self.e.emit("POP BA")
            self.extra -= 2

    def bitwise16(self, insn, reg, src):
        """orw / xorw, a byte at a time through A and the scratch word __tw."""
        name = "OR" if insn.op == "orw" else "XOR"
        source = None
        if src.kind == "r16" and src.value in R16:
            source = "[__tv]"
            self.e.emit("MOV [__tv], %s" % R16[src.value])
        self.e.emit("MOV [__tw], %s" % reg)
        if src.kind not in ("imm", "dir", "r16"):
            source = "[__tv]"
            self.load16(reg, src, insn)
            self.e.emit("MOV [__tv], %s" % reg)
        if reg != "BA":
            self.e.emit("MOV [__t1], A")
        for i, part in ((0, low_byte), (1, high_byte)):
            self.e.emit("MOV A, [__tw%s]" % ("+1" if i else ""))
            if source:
                self.e.emit("%s A, [__tv%s]" % (name, "+1" if i else ""))
            else:
                self.alu8_a(name, part(src), insn)
            self.e.emit("MOV [__tw%s], A" % ("+1" if i else ""))
        if reg != "BA":
            self.e.emit("MOV A, [__t1]")
        self.e.emit("MOV %s, [__tw]" % reg)
        if self.flags_live(insn, "nz"):
            self.e.emit("CMP %s, #0" % reg)

    def adjust_sp(self, insn, d):
        if d is None:
            raise TranslateError("%s: unknown stack adjustment" % insn.line)
        if not self.flags_live(insn, ALL_FLAGS):
            self.e.emit("ADD SP, #%d" % d)
            return
        # Flags must survive: drop bytes with POP into dead registers or keep F.
        regs = [r for r in ("A", "B", "L", "H") if self.dead(insn, ({v: k for k, v in R8.items()}[r],))]
        if d > 0 and d <= len(regs):
            for r in regs[:d]:
                self.e.emit("POP %s" % r)
            return
        self.e.emit("MOV [__t1], A")
        self.e.emit("MOV A, F")
        self.e.emit("MOV [__t2], A")
        self.e.emit("ADD SP, #%d" % d)
        self.e.emit("MOV A, [__t2]")
        self.e.emit("MOV F, A")
        self.e.emit("MOV A, [__t1]")

    def one_word(self, insn, short, wide):
        """incw/decw/clrw/tstw style single operand."""
        target = insn.args[0]
        if target.kind == "r16" and target.value in R16:
            return R16[target.value], None
        tmp = self.scratch16(insn)
        if tmp is None or tmp == "X" and wide:
            other = "BA"
            self.e.emit("PUSH BA")
            self.extra += 2
            self.load16("BA", target, insn)
            return "BA", "pop"
        self.load16(tmp, target, insn)
        return tmp, "store"

    def finish_word(self, insn, reg, how):
        if how is None:
            return
        self.store16(insn.args[0], reg, insn)
        if how == "pop":
            self.e.emit("POP BA")
            self.extra -= 2

    def op_incw(self, insn):
        reg, how = self.one_word(insn, True, False)
        if self.flags_live(insn, "onc"):
            self.e.emit("ADD %s, #1" % reg)
        else:
            self.e.emit("INC %s" % reg)
            if self.flags_live(insn, "n"):
                raise TranslateError("%s: sign after incw" % insn.line)
        self.finish_word(insn, reg, how)

    def op_incnw(self, insn):
        reg, how = self.one_word(insn, True, False)
        if self.flags_live(insn, ALL_FLAGS):
            raise TranslateError("%s: incnw with flags live" % insn.line)
        self.e.emit("INC %s" % reg)
        self.finish_word(insn, reg, how)

    def op_decw(self, insn):
        reg, how = self.one_word(insn, True, False)
        if self.flags_live(insn, "onc"):
            self.e.emit("SUB %s, #1" % reg)
        else:
            self.e.emit("DEC %s" % reg)
            if self.flags_live(insn, "n"):
                raise TranslateError("%s: sign after decw" % insn.line)
        self.finish_word(insn, reg, how)

    def op_clrw(self, insn):
        target = insn.args[0]
        if target.kind == "r16" and target.value in R16:
            self.e.emit("MOV %s, #0" % R16[target.value])
            return
        tmp = self.scratch16(insn)
        if tmp is None:
            self.e.emit("PUSH BA")
            self.extra += 2
            self.e.emit("MOV BA, #0")
            self.store16(target, "BA", insn)
            self.e.emit("POP BA")
            self.extra -= 2
            return
        self.e.emit("MOV %s, #0" % tmp)
        self.store16(target, tmp, insn)

    def op_tstw(self, insn):
        if self.flags_live(insn, "o"):
            raise TranslateError("%s: parity after tstw" % insn.line)
        reg, how = self.one_word(insn, True, False)
        self.e.emit("CMP %s, #0" % reg)
        if how == "pop":
            self.e.emit("POP BA")
            self.extra -= 2

    def op_negw(self, insn):
        target = insn.args[0]
        if target.kind != "r16" or target.value not in R16:
            raise TranslateError("%s: negw on memory" % insn.line)
        reg = R16[target.value]
        tmp = self.scratch16(insn, avoid=(reg,))
        if tmp in ("BA", "HL"):
            self.e.emit("MOV %s, #0" % tmp)
            self.e.emit("SUB %s, %s" % (tmp, reg))
            self.e.emit("MOV %s, %s" % (reg, tmp))
            return
        other = "HL" if reg != "HL" else "BA"
        self.e.emit("MOV [__tw], %s" % other)
        self.e.emit("MOV %s, #0" % other)
        self.e.emit("SUB %s, %s" % (other, reg))
        self.e.emit("MOV %s, %s" % (reg, other))
        self.e.emit("MOV %s, [__tw]" % other)

    def shift16(self, insn):
        op = insn.op
        target = insn.args[0]
        if op in ("rlcw", "rrcw"):
            self.need_polarity(insn, "same")
        if len(insn.args) == 2:
            # sllw y, xl: shift by a variable count.
            if not (target.kind == "r16" and target.value == "y" and insn.args[1].value == "xl"):
                raise TranslateError("%s: unsupported %s" % (insn.line, op))
            count = re.fullmatch(r"MOV A, #(0x[0-9a-fA-F]+|\d+)", self.e.out[-1].strip()) if self.e.out else None
            if count and int(count.group(1), 0) <= 8:
                # A count just set: the shift is written out.
                for _ in range(int(count.group(1), 0)):
                    self.e.emit("ADD HL, HL")
                if self.flags_live(insn, ALL_FLAGS):
                    self.e.emit("CMP HL, #0")
                return
            self.e.emit("CALL __sllw_hl_a")
            return
        if target.kind == "r16" and target.value in R16:
            reg, how = R16[target.value], None
        else:
            reg, how = self.one_word(insn, True, True)
        if op == "sllw" and reg in ("BA", "HL"):
            self.e.emit("ADD %s, %s" % (reg, reg))
        else:
            if reg == "HL":
                self.e.emit("XCHG BA, HL")
            elif reg == "X":
                self.e.emit("XCHG BA, X")
            steps = {"sllw": ("SHL A", "ROLC B"), "srlw": ("SHR B", "RORC A"),
                     "sraw": ("SAR B", "RORC A"), "rlcw": ("ROLC A", "ROLC B"),
                     "rrcw": ("RORC B", "RORC A")}[op]
            for s in steps:
                self.e.emit(s)
            if self.flags_live(insn, "z"):
                if self.flags_live(insn, "c"):
                    # Z from the whole word without touching carry.
                    self.e.emit("MOV [__t1], A")
                    self.e.emit("OR A, B")
                    self.e.emit("MOV A, [__t1]")
                else:
                    self.e.emit("CMP BA, #0")
            if self.flags_live(insn, "n") and op not in ("srlw",):
                raise TranslateError("%s: sign after %s" % (insn.line, op))
            if reg == "HL":
                self.e.emit("XCHG BA, HL")
            elif reg == "X":
                self.e.emit("XCHG BA, X")
        self.finish_word(insn, reg, how)

    def op_sex(self, insn):
        dst, src = insn.args
        if not (dst.kind == "r16" and src.kind == "r8"):
            raise TranslateError("%s: unsupported sex" % insn.line)
        reg = R16[dst.value]
        if reg == "BA":
            self.load8("A", src, insn)
            self.e.emit("EX BA, A")
        else:
            keep = not self.dead(insn, ("xl", "xh"))
            if keep:
                self.e.emit("PUSH BA")
            self.load8("A", src, insn)
            self.e.emit("EX BA, A")
            self.e.emit("MOV %s, BA" % reg)
            if keep:
                self.e.emit("POP BA")
        if self.flags_live(insn, "nz"):
            self.set_nz16(reg, insn)

    def op_zex(self, insn):
        dst, src = insn.args
        reg = R16[dst.value]
        if reg == "HL":
            self.load8("L", src, insn)
            self.e.emit("MOV H, #0")
        elif reg == "BA":
            self.load8("A", src, insn)
            self.e.emit("MOV B, #0")
        else:   # X, through the scratch word
            self.e.emit("MOV [__t1], A")
            self.load8("A", src, insn)
            self.e.emit("MOV [__tw], A")
            self.e.emit("MOV A, #0")
            self.e.emit("MOV [__tw+1], A")
            self.e.emit("MOV A, [__t1]")
            self.e.emit("MOV X, [__tw]")
            if self.flags_live(insn, "z"):
                self.e.emit("CMP X, #0")
            return
        if self.flags_live(insn, "z"):
            self.set_nz8(reg[1])

    def op_mul(self, insn):
        target = insn.args[0].value
        if target == "x":
            keep = not self.dead(insn, ("yl", "yh"))
            if keep:
                self.e.emit("MOV [__tw], HL")
            self.e.emit("MOV L, B")
            self.e.emit("MUL L, A")
            self.e.emit("MOV BA, HL")
            if keep:
                self.e.emit("MOV HL, [__tw]")
        elif target == "y":
            self.e.emit("MOV [__t1], A")
            self.e.emit("MOV A, H")
            self.e.emit("MUL L, A")
            self.e.emit("MOV A, [__t1]")
        else:
            saved = [r for r, halves in (("BA", ("xl", "xh")), ("HL", ("yl", "yh"))) if not self.dead(insn, halves)]
            for r in saved:
                self.e.emit("PUSH %s" % r)
            self.e.emit("MOV [__tw], X")
            self.e.emit("MOV L, [__tw]")
            self.e.emit("MOV A, [__tw+1]")
            self.e.emit("MUL L, A")
            self.e.emit("MOV X, HL")
            for r in reversed(saved):
                self.e.emit("POP %s" % r)

    def op_dnjnz(self, insn):
        reg = insn.args[0].value
        if reg != "xh":
            raise TranslateError("%s: dnjnz %s" % (insn.line, reg))
        self.e.emit("JDBNZ %s" % insn.args[1].value)

    # control flow ----------------------------------------------------

    def leave_frame(self):
        if self.func.needs_frame:
            self.e.emit("POP Y")

    def op_ret(self, insn):
        if insn.depth != 0:
            raise TranslateError("%s: ret with %d bytes on the stack" % (insn.line, insn.depth))
        self.leave_frame()
        self.e.emit("RET")

    def op_reti(self, insn):
        raise TranslateError("%s: interrupt handlers belong in assembly" % insn.line)

    def op_call(self, insn):
        target = insn.args[0]
        if target.kind == "label":
            self.e.emit("CALL %s" % target.value)
        elif target.kind == "r16" and target.value == "y":
            self.e.emit("CALL __call_hl")
        else:
            raise TranslateError("%s: unsupported call" % insn.line)

    def op_jp(self, insn):
        target = insn.args[0]
        if target.kind == "label" and target.local:
            self.e.emit("JMP %s" % target.value)
        elif target.kind == "label":
            if insn.depth != 0:
                raise TranslateError("%s: tail call with stack in use" % insn.line)
            self.leave_frame()
            self.e.emit("JMP %s" % target.value)
        elif target.kind == "r16" and target.value == "y":
            self.leave_frame()
            self.e.emit("JMP HL")
        else:
            raise TranslateError("%s: unsupported jp" % insn.line)

    def op_jr(self, insn):
        self.e.emit("JMP %s" % insn.args[0].value)

    def op_pushf(self, insn):
        self.e.emit("PUSH F")

    def op_popf(self, insn):
        self.e.emit("POP F")

    def op_nop(self, insn):
        self.e.emit("NOP")

    def op_jrc(self, insn):
        self.carry_branch(insn, True)

    def op_jrnc(self, insn):
        self.carry_branch(insn, False)

    def carry_branch(self, insn, on_carry):
        if insn.polarity is None:
            raise TranslateError("%s: carry of unknown polarity" % insn.line)
        if insn.polarity == "inv":
            on_carry = not on_carry
        self.e.emit("%s %s" % ("JC" if on_carry else "JNC", insn.args[0].value))

    def op_jrgt(self, insn):
        # f8: c && !z
        target = insn.args[0].value
        skip = self.e.label()
        carry_set = "JNC" if insn.polarity == "same" else "JC"
        self.check_polarity(insn)
        self.e.emit("%s %s" % (carry_set, skip))
        self.e.emit("JNZ %s" % target)
        self.e.out.append("%s:" % skip)

    def op_jrle(self, insn):
        # f8: !c || z
        target = insn.args[0].value
        self.check_polarity(insn)
        self.e.emit("%s %s" % ("JNC" if insn.polarity == "same" else "JC", target))
        self.e.emit("JZ %s" % target)

    def check_polarity(self, insn):
        if insn.polarity is None:
            raise TranslateError("%s: carry of unknown polarity" % insn.line)

    def op_xchw(self, insn):
        raise TranslateError("%s: xchw not supported" % insn.line)


def written_regs_of_insn(insn):
    return effects(insn)[1]


def plus(expr, offset):
    return expr if offset == 0 else "%s+%d" % (expr, offset)


def bump(text, offset):
    """[X+3] -> [X+4], [sym] -> [sym+1]."""
    m = re.match(r"^\[(X|Y)\+(-?\d+)\]$", text)
    if m:
        return "[%s+%d]" % (m.group(1), int(m.group(2)) + offset)
    m = re.match(r"^\[(X|Y|HL)\]$", text)
    if m and m.group(1) in ("X", "Y"):
        return "[%s+%d]" % (m.group(1), offset)
    if text == "[HL]":
        raise TranslateError("no offset from [HL]")
    return "[%s+%d]" % (text[1:-1], offset)


def low_byte(op):
    if op.kind == "sp":
        return op
    if op.kind == "dir":
        return op
    if op.kind == "imm":
        return Operand("imm", "<(%s)" % op.value)
    raise TranslateError("no low byte of %s" % op)


def high_byte(op):
    if op.kind == "sp":
        return Operand("sp", op.value + 1)
    if op.kind == "dir":
        return Operand("dir", "%s+1" % op.value)
    if op.kind == "imm":
        return Operand("imm", ">(%s)" % op.value)
    raise TranslateError("no high byte of %s" % op)


# -------------------------------------------------------------- polarity

def carry_polarity(func, succ):
    """Forward pass: does S1C88 carry equal f8 carry ('same') or its inverse."""
    insns = list(succ)
    if not insns:
        return
    entry = insns[0]
    state = {entry: "same"}
    work = [entry]
    while work:
        i = work.pop()
        insn = func.items[i]
        insn.polarity = state[i]
        after = polarity_after(insn, state[i])
        for s in succ[i]:
            old = state.get(s, "unset")
            if old == "unset":
                state[s] = after
                work.append(s)
            elif old != after and old is not None:
                state[s] = None
                work.append(s)


def polarity_after(insn, before):
    op = insn.op
    if op == "popf":
        return insn.partner.polarity
    if op in SUBTRACTING or op == "tstw":
        return "inv"
    _, _, _, fdef = effects(insn)
    if "c" in fdef:
        return "same"
    if op in ("call",):
        return "same"
    return before


# ------------------------------------------------------------ top level

def translate_file(source, module):
    LOCAL_PREFIX[0] = LOCAL_PREFIX[1] = "L%s_" % re.sub(r"\W", "_", module)
    lines = source.split("\n")
    out = ["; translated from SDCC f8 output by f8ToS1c88.py", "\t.module %s" % module]
    func = None
    pending_function = False
    area = None
    functions = []
    in_startup = False
    copied = False
    for number_, raw in enumerate(lines, 1):
        where = "%s:%d" % (module, number_)
        # SDCC's own start-up (stack, data clearing, jump to main) is replaced
        # by the runtime, which calls the remaining GSINIT code itself.
        if "set stack pointer one above stack" in raw:
            in_startup = True
        if in_startup:
            # It ends with the copy of the initialised variables: the next label
            # starts the static initialisations.
            if "s_INITIALIZED" in raw:
                copied = True
            if not (copied and re.match(r"^\d+\$:", raw)):
                continue
            in_startup = False
        text = raw.split(";", 1)[0].rstrip() if not raw.lstrip().startswith(".ascii") else raw.rstrip()
        if raw.startswith(";\t function "):
            pending_function = True
            LOCAL_PREFIX[1] = "%s%s_" % (LOCAL_PREFIX[0], raw.split()[-1])
        if not text.strip():
            continue
        m = re.match(r"^(\d+\$|[A-Za-z_.$][\w.$]*):(:?)\s*(.*)$", text.strip())
        if m:
            name = expression(m.group(1)) if m.group(1).endswith("$") else m.group(1)
            if area == "CODE" and pending_function or area in CODE_AREAS and func is None:
                func = Function(name)
                functions.append(func)
                out.append(func)
                pending_function = False
            if func is not None and area in CODE_AREAS:
                func.items.append(("label", name))
            elif area is not None:
                out.append("%s:" % name)
            text = m.group(3)
            if not text.strip():
                continue
        stripped = text.strip()
        word, _, rest = stripped.partition("\t") if "\t" in stripped else stripped.partition(" ")
        word = word.strip()
        rest = rest.strip()
        if word.startswith("."):
            if func is not None and word == ".area":
                func = None
            if word == ".area":
                area = rest.split()[0]
                if "(ABS)" in rest or area in ("HOME", "GSFINAL", "SSEG"):
                    area = None
                    continue
                out.append("\t.area %s" % area)
            elif word in (".globl", ".module", ".optsdcc"):
                if word == ".globl":
                    out.append("\t.globl %s" % rest)
            elif word in (".db", ".byte", ".dw", ".word", ".ds"):
                values = ", ".join(expression(v.strip().lstrip("#")) for v in split_operands(rest))
                if area is None:
                    continue
                if func is not None:
                    func.items.append(("raw", "\t%s %s" % (word, values)))
                else:
                    out.append("\t%s %s" % (word, values))
            elif word in (".ascii", ".str", ".asciz"):
                out.append("\t%s %s" % (word, rest))
            else:
                raise TranslateError("%s: unknown directive %s" % (where, word))
            continue
        if area is None:
            continue
        op = word.lower()
        operands = []
        for o in split_operands(rest):
            o = o.strip()
            if is_branch_like(op) and o is split_operands(rest)[-1].strip():
                pass
            operands.append(o)
        args = []
        for k, o in enumerate(operands):
            if is_branch_like(op) and k == len(operands) - 1 and o.startswith("#") and \
                    not (op in ("ld", "ldw")):
                target = expression(o[1:])
                operand = Operand("label", target)
                operand.local = target.startswith(LOCAL_PREFIX[0])
                args.append(operand)
            else:
                args.append(parse_operand(o))
        insn = Insn(op, args, where)
        if op == "int":
            continue
        if func is None:
            # Code outside a function (start-up code): its own small function.
            func = Function("__" + module + "_%d" % number_)
            functions.append(func)
            out.append(func)
        func.items.append(insn)
    result = []
    for item in out:
        if isinstance(item, Function):
            result.extend(translate_function(item, module))
        else:
            result.append(item)
    return "\n".join(result) + "\n"


CODE_AREAS = ("CODE", "HOME", "GSINIT", "GSFINAL")


def is_branch_like(op):
    return op in CONDITION_FLAGS or op in ("jr", "jp", "call", "dnjnz")


def fold_flag_saves(func):
    """push #0 / xch f, (0, sp) ... xch f, (0, sp) / addw sp, #1 -> PUSH F ... POP F."""
    items = func.items
    i = 0
    while i < len(items):
        seq = [x for x in items[i:i + 5]]
        if len(seq) == 5 and all(isinstance(x, Insn) for x in seq) and \
                seq[0].op == "push" and seq[0].args[0].kind == "imm" and \
                seq[1].op == "xch" and seq[1].args[0].value == "f" and \
                seq[3].op == "xch" and seq[3].args[0].value == "f" and \
                seq[4].op == "addw" and seq[4].args[0].value == "sp" and \
                number(seq[4].args[1].value) == 1:
            push = Insn("pushf", [], seq[0].line)
            pop = Insn("popf", [], seq[3].line)
            pop.partner = push
            items[i:i + 5] = [push, seq[2], pop]
            i += 3
        else:
            i += 1


def translate_function(func, module):
    fold_flag_saves(func)
    succ = analyse(func)
    carry_polarity(func, succ)
    t = Translator(module)
    t.func = func
    t.previous = None
    t.e.skip = 0
    LOCAL_SKIP[0] += 0
    t.e.skip = LOCAL_SKIP[0]
    lines = []
    started = False
    for item in func.items:
        if isinstance(item, tuple):
            if item[0] == "label":
                t.e.out.append("%s:" % item[1])
                if not started and func.needs_frame and not item[1].startswith(LOCAL_PREFIX[0]):
                    pass
            else:
                t.e.out.append(item[1])
            continue
        if not started:
            started = True
            if func.needs_frame:
                t.e.emit("PUSH Y")
                t.e.emit("MOV Y, SP")
        if item.depth is None:
            continue          # unreachable
        if t.extra:
            raise TranslateError("%s: unbalanced scratch pushes" % item.line)
        try:
            t.translate(item)
        except TranslateError:
            raise
        t.previous = item
    LOCAL_SKIP[0] = t.e.skip
    return cancel_exchanges(t.e.out)


def cancel_exchanges(lines):
    """Two exchanges in a row undo each other (shifts of HL and X leave them)."""
    out = []
    for line in lines:
        if out and line == out[-1] and line.strip() in ("XCHG BA, HL", "XCHG BA, X"):
            out.pop()
        else:
            out.append(line)
    return out


LOCAL_SKIP = [0]


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: f8ToS1c88.py input.asm output.s")
    source = open(sys.argv[1], encoding="latin-1").read()
    module = re.sub(r"\.\w+$", "", sys.argv[1].replace("\\", "/").split("/")[-1])
    try:
        text = translate_file(source, module)
    except TranslateError as e:
        sys.exit("f8ToS1c88: %s" % e)
    with open(sys.argv[2], "w") as f:
        f.write(text)


if __name__ == "__main__":
    main()
