"""Tidy the compiled program's assembly before it is assembled.

The compiler works on one value at a time and leaves detours behind: values
that visit a zero page register only to be compared, tests of flags that are
already set, switches between 8 and 16 bits with nothing in between. This
removes them from the whole program at once.

Everything rests on two exact descriptions of the 65816: what an instruction
reads and what it writes (effect), byte by byte for the accumulator and the
zero page registers. A store, load or mode switch goes only when nothing on any
path reads what it wrote. Calls count with what the called function really
reads and always writes, and returns with what the callers go on to read, all
worked out over the program. Functions of other files are taken to read every
register and to write none, and their callers to read every register.

Named variables change only by the program's own stores and calls: the audio
interrupt has its own memory, which like the hardware registers appears as plain
numbers and is never touched or reordered. A function's frame (.Lname_sstk) is
its own, so its bytes are followed like the zero page registers.
"""
from collections import Counter
import re
import sys

RC = 32                                 # __rc0..__rc31 are bits 0..31
AL, AH, X, Y, C, N, Z, V, M = (1 << (RC + i) for i in range(9))
A = AL | AH
NZ = N | Z
FLAGS = C | NZ | V | M
EVERYTHING = (1 << (RC + 9)) - 1

CONDITIONS = {'beq': Z, 'bne': Z, 'bmi': N, 'bpl': N, 'bcc': C, 'bcs': C, 'bvc': V, 'bvs': V}
OPPOSITE = {'beq': 'bne', 'bne': 'beq', 'bmi': 'bpl', 'bpl': 'bmi',
            'bcc': 'bcs', 'bcs': 'bcc', 'bvc': 'bvs', 'bvs': 'bvc'}
JUMPS = {'bra', 'brl'}
ENDS = JUMPS | {'rtl', 'stp'}
WITH_A = {'cmp', 'adc', 'sbc', 'and', 'ora', 'eor'}
# Instructions that act on 8 or 16 bits according to the M flag.
SIZED = WITH_A | {'lda', 'sta', 'stz', 'inc', 'dec', 'asl', 'lsr', 'rol', 'ror', 'pha', 'pla', 'txa', 'tya'}
SIMPLE = {
    # reads, writes
    'tax': (A, X | NZ), 'tay': (A, Y | NZ), 'txy': (X, Y | NZ), 'tyx': (Y, X | NZ),
    'inx': (X, X | NZ), 'dex': (X, X | NZ), 'iny': (Y, Y | NZ), 'dey': (Y, Y | NZ),
    'xba': (A, A | NZ), 'clc': (0, C), 'sec': (0, C),
    'phx': (X, 0), 'phy': (Y, 0), 'plx': (0, X | NZ), 'ply': (0, Y | NZ),
    'php': (FLAGS, 0), 'plp': (0, FLAGS), 'stp': (0, 0),
    'phb': (0, 0), 'plb': (0, NZ), 'tcd': (A, NZ),
}
# A function from another file, or called through a pointer: it may read every
# register but no flags, and surely writes nothing.
UNKNOWN_FUNCTION = (EVERYTHING & ~(C | NZ | V), 0)


class Unsupported(Exception):
    """The function uses something this file does not describe."""


class Instruction:
    __slots__ = ('op', 'arg', 'wide', 'gone')

    def __init__(self, op, arg):
        self.op, self.arg = op, arg
        self.wide = None                # M: True 16 bits, False 8, None either
        self.gone = False


def rc_number(arg):
    return int(arg[4:]) if arg.startswith('__rc') and arg[4:].isdigit() else None


def is_hardware(arg):
    """A plain address below bank $7E, or one this file cannot tell apart."""
    found = re.match(r'mos\w+\((\d+)\)', arg)
    return arg[:1].isdigit() and not arg.endswith(',s') or found is not None and int(found[1]) < 0x7e0000


def memory_place(arg):
    """(variable, offset) of an operand that names one directly."""
    found = re.fullmatch(r'mos\w+\(([A-Za-z_.][\w.$]*)(?:\+(\d+))?\)', arg)
    return (found[1], int(found[2] or 0)) if found and not arg.startswith('mos_ptr') else None


FRAME = RC + 9                          # bits of the running function's frame
REGISTERS = (1 << FRAME) - 1


def home_bit(arg):
    """The first bit of a zero page register or a frame byte."""
    number = rc_number(arg)
    if number is None and '_sstk' in arg:
        place = memory_place(arg)
        if place and place[0].startswith('.L') and place[0].endswith('_sstk'):
            return FRAME + place[1]
    return number


operand_uses = {}


def address_reads(arg):
    """Registers an operand's address is made of."""
    known = operand_uses.get(arg)
    if known is not None:
        return known
    reads = 0
    pointer = re.fullmatch(r'([\[(])__rc(\d+)[\])](,y)?', arg)
    if pointer:
        reads = (7 if pointer[1] == '[' else 3) << int(pointer[2])
    elif '__rc' in arg:
        raise Unsupported(arg)
    if arg.endswith(',x'):
        reads |= X
    elif arg.endswith(',y'):
        reads |= Y
    operand_uses[arg] = reads
    return reads


known_effects = {}


def effect(ins, wide, summaries):
    """(what the instruction reads, what it surely writes)"""
    op, arg = ins.op, ins.arg
    if op == 'jsl':
        reads, writes = summaries.get(arg, UNKNOWN_FUNCTION)
        return reads | M, writes
    known = known_effects.get((op, arg, wide))
    if known is None:
        known = known_effects[op, arg, wide] = describe(op, arg, wide)
    return known


def describe(op, arg, wide):
    if op in SIMPLE:
        return SIMPLE[op]
    if op in ('sep', 'rep'):
        if arg != '#32':
            raise Unsupported(op + arg)
        return 0, M
    if op in CONDITIONS:
        return CONDITIONS[op], 0
    if op in JUMPS:
        return 0, 0
    if op == 'rtl':
        return M, 0
    index = op[-1] in 'xy' and op[:2] in ('ld', 'st', 'cp')
    if not index and op not in SIZED:
        raise Unsupported(op)
    if not index and wide is None:
        raise Unsupported('unknown width')
    double = index or wide
    accumulator = A if double else AL
    reads, place = 0 if index else M, 0
    if arg.startswith('#') or arg == '':
        pass
    elif home_bit(arg) is not None:
        place = (3 if double else 1) << home_bit(arg)
    else:
        reads |= address_reads(arg)
    if index:
        register = X if op[-1] == 'x' else Y
        if op[0] == 'l':
            return reads | place, register | NZ
        if op[0] == 's':
            return reads | register, place
        return reads | place | register, NZ | C
    if op == 'lda':
        return reads | place, accumulator | NZ
    if op == 'sta':
        return reads | accumulator, place
    if op == 'stz':
        return reads, place
    if op == 'pha':
        return reads | accumulator, 0
    if op == 'pla':
        return reads, accumulator | NZ
    if op in ('txa', 'tya'):
        return reads | (X if op == 'txa' else Y), accumulator | NZ
    if op == 'cmp':
        return reads | place | accumulator, NZ | C
    if op in WITH_A:
        carry = op in ('adc', 'sbc')
        return reads | place | accumulator | (C if carry else 0), accumulator | NZ | (C | V if carry else 0)
    # inc dec asl lsr rol ror, on the accumulator or in memory
    writes = NZ | (C if op not in ('inc', 'dec') else 0)
    reads |= C if op in ('rol', 'ror') else 0
    if arg == '':
        return reads | accumulator, writes | accumulator
    return reads | place, writes | place


class Function:
    """One function: items are label strings and Instructions, in order."""

    def __init__(self, name, items):
        self.name, self.items = name, items
        self.find_blocks()

    def rebuild(self):
        """Take instructions added to the blocks into the function."""
        labels = {}
        for label, number in self.starts.items():
            labels.setdefault(number, []).append(label)
        self.items = []
        for number, block in enumerate(self.blocks):
            self.items += labels.get(number, []) + block
        self.items += self.end_labels

    def find_blocks(self):
        """Blocks start at labels that something jumps to and end at branches."""
        self.items = [i for i in self.items if isinstance(i, str) or not i.gone]
        last = len(self.items)
        while last and isinstance(self.items[last - 1], str):
            last -= 1
        self.end_labels = self.items[last:]
        targets = {i.arg for i in self.items if not isinstance(i, str) and (i.op in CONDITIONS or i.op in JUMPS)}
        self.targets = targets
        self.blocks, starts, current = [], {}, []
        for item in self.items:
            if isinstance(item, str):
                if item in targets:
                    if current:
                        self.blocks.append(current)
                        current = []
                    starts[item] = len(self.blocks)
                continue
            current.append(item)
            if item.op in CONDITIONS or item.op in ENDS:
                self.blocks.append(current)
                current = []
        if current:
            self.blocks.append(current)
        self.next = []
        for number, block in enumerate(self.blocks):
            last, following = block[-1], []
            if last.op in CONDITIONS or last.op in JUMPS:
                if last.arg not in starts:
                    raise Unsupported('jump to ' + last.arg)
                following.append(starts[last.arg])
            if last.op not in ENDS:
                following.append(number + 1)
            if any(n >= len(self.blocks) for n in following):
                raise Unsupported('runs off its end')
            self.next.append(following)
        self.starts = starts

    def find_widths(self):
        """Follow the M flag, which is 16 bits at every entry and call."""
        states, work = {0: (True, ())}, [0]
        for block in self.blocks:
            for ins in block:
                ins.wide = None
        while work:
            number = work.pop()
            wide, saved = states[number]
            for ins in self.blocks[number]:
                ins.wide = wide
                if ins.op in ('sep', 'rep'):
                    wide = ins.op == 'rep'
                elif ins.op == 'php':
                    saved += (wide,)
                elif ins.op == 'plp':
                    if not saved:
                        raise Unsupported('plp without php')
                    wide, saved = saved[-1], saved[:-1]
                elif ins.op in ('jsl', 'rtl') and wide is not True:
                    raise Unsupported('call with 8 bits')
            for following in self.next[number]:
                old = states.get(following)
                new = (wide, saved)
                if old is not None:
                    # Only a trap (stp) is reached with different depths.
                    depth = min(len(old[1]), len(saved))
                    new = (wide if old[0] == wide else None,
                           tuple(a if a == b else None for a, b in
                                 zip(old[1][len(old[1]) - depth:], saved[len(saved) - depth:])))
                if new != old:
                    states[following] = new
                    work.append(following)
        self.reached = set(states)

    def find_effects(self, summaries):
        self.effects = [[effect(i, i.wide, summaries) for i in block] if n in self.reached else []
                        for n, block in enumerate(self.blocks)]

    def find_live(self, at_exit):
        """What is still to be read at the end of every block."""
        count = len(self.blocks)
        reads, keeps = [0] * count, [-1] * count
        for number, effects in enumerate(self.effects):
            for used, written in reversed(effects):
                reads[number] = reads[number] & ~written | used
                keeps[number] &= ~written
        before = {n: [] for n in range(count)}
        for number, following in enumerate(self.next):
            for n in following:
                before[n].append(number)
        self.live_out = [at_exit if b[-1].op == 'rtl' else 0 for b in self.blocks]
        live_in, work = [0] * count, list(range(count))
        while work:
            number = work.pop()
            live = reads[number] | self.live_out[number] & keeps[number]
            if live == live_in[number]:
                continue
            live_in[number] = live
            for n in before[number]:
                if live & ~self.live_out[n]:
                    self.live_out[n] |= live
                    work.append(n)
        return live_in[0]

    def surely_written(self):
        """What every path from the entry to a return writes."""
        count = len(self.blocks)
        at_start, result = [None] * count, EVERYTHING
        at_start[0], work = 0, [0]
        while work:
            number = work.pop()
            written = at_start[number]
            for _, writes in self.effects[number]:
                written |= writes
            if self.blocks[number][-1].op == 'rtl':
                result &= written
            for n in self.next[number]:
                new = written if at_start[n] is None else at_start[n] & written
                if new != at_start[n]:
                    at_start[n] = new
                    work.append(n)
        return result & ~M


def summarize(functions):
    """What each function reads from its caller and surely writes for it."""
    summaries = {f.name: (0, EVERYTHING & ~M) for f in functions}
    changed = True
    while changed:
        changed = False
        for f in functions:
            f.find_effects(summaries)
            new = (f.find_live(0) & ~M & REGISTERS, f.surely_written() & REGISTERS)
            old = summaries[f.name]
            new = (new[0] | old[0], new[1] & old[1])
            if new != old:
                summaries[f.name] = new
                changed = True
    return summaries


def find_wanted(functions, summaries, known_outside):
    """What is read after a return of each function, by any of its callers."""
    by_name = {f.name: f for f in functions}
    wanted = {f.name: UNKNOWN_FUNCTION[0] if f.name in known_outside else M for f in functions}
    for f in functions:
        f.find_effects(summaries)
    work = set(by_name)
    while work:
        f = by_name[work.pop()]
        f.find_live(wanted[f.name])
        for number in f.reached:
            block = f.blocks[number]
            if not any(ins.op == 'jsl' for ins in block):
                continue
            live = f.live_out[number]
            for ins, (reads, writes) in zip(reversed(block), reversed(f.effects[number])):
                if ins.op == 'jsl' and ins.arg in by_name and live & REGISTERS & ~wanted[ins.arg]:
                    wanted[ins.arg] |= live & REGISTERS
                    work.add(ins.arg)
                live = live & ~writes | reads
    return wanted


REMOVABLE = {'lda', 'ldx', 'ldy', 'tax', 'tay', 'txy', 'tyx', 'txa', 'tya', 'inx', 'dex', 'iny', 'dey', 'xba',
             'clc', 'sec', 'cmp', 'cpx', 'cpy', 'adc', 'sbc', 'and', 'ora', 'eor', 'sep', 'rep'}


def removable(ins, written):
    """Has no effect but the registers and flags it writes."""
    if ins.op in ('sta', 'stx', 'sty', 'stz'):
        return written != 0
    if ins.op in ('inc', 'dec', 'asl', 'lsr', 'rol', 'ror'):
        return ins.arg == '' or home_bit(ins.arg) is not None
    return ins.op in REMOVABLE and not is_hardware(ins.arg) and ins.arg[:1] not in ('[', '(')


def drop_dead(f, tally):
    """Remove what is overwritten before it is read."""
    for number, block in enumerate(f.blocks):
        if number not in f.reached:
            continue
        live = f.live_out[number]
        for ins, (reads, writes) in zip(reversed(block), reversed(f.effects[number])):
            if not writes & live and removable(ins, writes):
                ins.gone = True
                tally['dead ' + ('mode' if ins.op in ('sep', 'rep') else 'store' if ins.op[:2] == 'st' else 'value')] += 1
                continue
            live = live & ~writes | reads


class Values:
    """Which bytes hold the same value, within a stretch of straight code."""

    PLACES = {'a': (RC, RC + 1), 'x': (RC + 2, RC + 3), 'y': (RC + 4, RC + 5)}

    def __init__(self):
        self.count = 0
        self.value = {}                 # place: value
        self.since = {}                 # place: when it got the value
        self.flags_of = None            # NZ describe these values

    def copy(self):
        other = Values()
        other.count, other.flags_of = self.count, self.flags_of
        other.value, other.since = dict(self.value), dict(self.since)
        return other

    def new(self):
        self.count += 1
        return self.count

    def get(self, place):
        if place not in self.value:
            self.set(place, self.new())
            self.since[place] = 0
        return self.value[place]

    def set(self, place, value):
        if self.value.get(place) != value:
            self.value[place] = value
            self.count += 1
            self.since[place] = self.count

    def of(self, places):
        return tuple(self.get(p) for p in places)

    def assign(self, places, values):
        for place, value in zip(places, values):
            self.set(place, value)

    def forget_memory(self, frames=False):
        for place in [p for p in self.value if isinstance(p, tuple)]:
            if frames or not place[0].endswith('_sstk'):
                del self.value[place]

    def forget(self, written):
        """Give new values to the registers of a mask."""
        for place in range(RC):
            if written >> place & 1:
                self.set(place, self.new())
        for name, mask in (('x', X), ('y', Y)):
            if written & mask:
                self.assign(self.PLACES[name], (self.new(), self.new()))
        if written & AL:
            self.set(RC, self.new())
        if written & AH:
            self.set(RC + 1, self.new())
        if written & NZ:
            self.flags_of = None

    def older_home(self, first, size):
        """A zero page register that got the same bytes earlier."""
        wanted = self.of(range(first, first + size))
        best = None
        for start in range(RC - size + 1):
            if start != first and all(self.value.get(start + i) == wanted[i] for i in range(size)):
                age = max(self.since[start + i] for i in range(size))
                if age < min(self.since[first + i] for i in range(size)) and (best is None or age < best[0]):
                    best = age, start
        return None if best is None else best[1]


def constant(arg):
    """The two bytes of a plain immediate."""
    if re.fullmatch(r'#\d+', arg):
        number = int(arg[1:])
        return ('k', number & 255), ('k', number >> 8 & 255)
    return None


def reuse_values(f, summaries, tally):
    """Read registers that already hold the value; skip loads and tests that change nothing."""
    before = Counter(n for following in f.next for n in following)
    at_end = {}
    for number, block in enumerate(f.blocks):
        if number not in f.reached:
            continue
        values = at_end.get(number) if before[number] == 1 and number else None
        values = values.copy() if values else Values()
        for following in f.next[number]:
            if following > number and before[following] == 1:
                at_end[following] = values
        live = f.live_out[number]
        after = [0] * len(block)
        for i in range(len(block) - 1, -1, -1):
            after[i] = live
            reads, writes = f.effects[number][i]
            live = live & ~writes | reads
        for i, (ins, live) in enumerate(zip(block, after)):
            op, arg, wide = ins.op, ins.arg, ins.wide
            if ins.gone:
                continue
            # lda T; op U with U in the accumulator already   ->   op T
            if op == 'lda' and rc_number(arg) is not None:
                place = i + 1
                while place < len(block) - 1 and block[place].op in ('clc', 'sec'):
                    place += 1
                use = block[place] if place < len(block) else ins
                other = rc_number(use.arg)
                swaps = use.op in ('adc', 'and', 'ora', 'eor') or \
                    use.op == 'cmp' and not after[place] & (C | N | (A if wide else AL))
                size = 2 if wide else 1
                if swaps and other is not None and values.of(range(other, other + size)) == values.of((RC, RC + 1)[:size]) \
                        and values.of(range(rc_number(arg), rc_number(arg) + size)) != values.of((RC, RC + 1)[:size]):
                    use.arg = arg
                    ins.gone = True
                    tally['operands swapped'] += 1
                    continue
            # Read the older home of a copy: the copy may then turn out dead.
            pointer = re.fullmatch(r'([\[(])__rc(\d+)([\])](?:,y)?)', arg)
            home = rc_number(arg)
            if pointer:
                other = values.older_home(int(pointer[2]), 3 if pointer[1] == '[' else 2)
                if other is not None:
                    ins.arg = arg = '%s__rc%d%s' % (pointer[1], other, pointer[3])
                    tally['copy read'] += 1
            elif home is not None and op not in ('sta', 'stx', 'sty', 'stz', 'inc', 'dec', 'asl', 'lsr', 'rol', 'ror'):
                other = values.older_home(home, 2 if wide or op[-1] in 'xy' else 1)
                if other is not None:
                    home = other
                    ins.arg = arg = '__rc%d' % other
                    tally['copy read'] += 1
            size = 2 if wide or op in ('ldx', 'ldy', 'stx', 'sty') else 1
            memory = range(home, home + size) if home is not None else None
            named = memory_place(arg)
            if named:
                memory = [(named[0], named[1] + n) for n in range(size)]
            if op in ('lda', 'ldx', 'ldy'):
                target = Values.PLACES[op[-1]][:size]
                loaded = values.of(memory) if memory else constant(arg)
                if loaded is not None:
                    loaded = loaded[:size]
                    if values.of(target) == loaded and (not live & NZ or values.flags_of == loaded):
                        ins.gone = True
                        tally['load of what is there'] += 1
                        continue
                    if memory:
                        for source, move in (('a', {'x': 'tax', 'y': 'tay'}), ('x', {'a': 'txa', 'y': 'txy'}),
                                             ('y', {'a': 'tya', 'x': 'tyx'})):
                            if op[-1] in move and values.of(Values.PLACES[source][:size]) == loaded:
                                ins.op, ins.arg = move[op[-1]], ''
                                tally['register move'] += 1
                                break
                else:
                    loaded = tuple(values.new() for _ in range(size))
                values.assign(target, loaded)
                values.flags_of = loaded
                continue
            if op in ('sta', 'stx', 'sty', 'stz') and memory:
                stored = (('k', 0),) * size if op == 'stz' else values.of(Values.PLACES[op[-1]][:size])
                if values.of(memory) == stored:
                    ins.gone = True
                    tally['store of what is there'] += 1
                    continue
                values.assign(memory, stored)
                continue
            if op == 'cmp' and arg == '#0' and not live & C and values.flags_of == values.of(Values.PLACES['a'][:size]):
                ins.gone = True
                tally['test of known flags'] += 1
                continue
            if op in ('tax', 'tay', 'txa', 'tya', 'txy', 'tyx'):
                size = 2 if wide or op[2] != 'a' else 1
                moved = values.of(Values.PLACES[op[1]][:size])
                target = Values.PLACES[op[2]][:size]
                if values.of(target) == moved and (not live & NZ or values.flags_of == moved):
                    ins.gone = True
                    tally['load of what is there'] += 1
                    continue
                values.assign(target, moved)
                values.flags_of = moved
                continue
            writes = effect(ins, wide, summaries)[1]
            if op == 'jsl':
                writes = EVERYTHING     # surely written or not, it may change
                values.forget_memory()
            elif memory and named and op in ('inc', 'dec', 'asl', 'lsr', 'rol', 'ror'):
                values.assign(memory, [values.new() for _ in memory])
            elif arg and not named and home is None and op in ('sta', 'stx', 'sty', 'stz', 'inc', 'dec', 'asl', 'lsr', 'rol', 'ror'):
                values.forget_memory()
            values.forget(writes)
            if op == 'plp':
                values.flags_of = None
            elif op in WITH_A | {'inc', 'dec', 'asl', 'lsr', 'rol', 'ror', 'pla'} and op != 'cmp' and (arg == '' or op in WITH_A):
                values.flags_of = values.of(Values.PLACES['a'][:size])


def word_operand(arg):
    return arg.replace('mos_dbr7e16(', 'mos_dbr7e16_word(').replace('mos_dbr7f16(', 'mos_dbr7f16_word(')


def shorten_sequences(f, tally):
    """Rewrite a few fixed sequences of neighbours in a block."""
    for number, block in enumerate(f.blocks):
        if number not in f.reached:
            continue
        effects, live, after = f.effects[number], f.live_out[number], [0] * len(block)
        for i in range(len(block) - 1, -1, -1):
            after[i] = live
            live = live & ~effects[i][1] | effects[i][0]
        i = 0
        while i < len(block):
            first = block[i]
            i += 1
            rest = block[i:i + 4]
            ops = [r.op for r in rest]
            if any(r.gone for r in rest) or first.gone:
                continue
            # lda P; sta T; lda Q; (clc) op T   ->   lda Q; (clc) op P
            if first.op == 'lda' and ops[:2] == ['sta', 'lda']:
                middle = 1 if ops[2:3] in (['clc'], ['sec']) else 0
                if len(rest) > 2 + middle and ops[2 + middle] in WITH_A:
                    store, load, use = rest[0], rest[1], rest[2 + middle]
                    temporary = rc_number(store.arg)
                    if temporary is not None and use.arg == store.arg:
                        width = 3 if first.wide else 1
                        taken = width << temporary
                        apart = not is_hardware(first.arg) or load.arg[0] == '#' or rc_number(load.arg) is not None
                        if apart and not is_hardware(load.arg) and not after[i + 2 + middle] & taken \
                                and not effects[i + 1][0] & taken:
                            use.arg = first.arg
                            first.gone = store.gone = True
                            tally['operand used in place'] += 1
                            i += 2 + middle
                            continue
            # pla; pha with nothing reading A in between or after
            if first.op == 'pla' and ops[:1] == ['pha'] and first.wide == rest[0].wide \
                    and not after[i] & (effects[i - 1][1]):
                first.gone = rest[0].gone = True
                tally['pull and push'] += 1
                i += 1
                continue
            # sep; lda byte; rep; and #255   ->   lda word; and #255
            if first.op == 'sep' and first.wide and ops[:2] == ['lda', 'rep'] and not is_hardware(rest[0].arg) and rest[0].arg[0] != '#':
                load = rest[0]
                if len(rest) > 2 and ops[2] == 'and' and rest[2].arg == '#255':
                    first.gone = rest[1].gone = True
                    load.arg, load.wide = word_operand(load.arg), True
                    tally['byte widened'] += 1
                    i += 3
                elif len(rest) > 2 and ops[2] in ('beq', 'bne') and not after[i + 1] & AH:
                    first.gone = True
                    load.arg, load.wide = word_operand(load.arg), True
                    rest[1].op, rest[1].arg, rest[1].wide = 'and', '#255', True
                    tally['byte test widened'] += 1
                    i += 2


def with_live(f, number):
    """The block, its effects and what is live after each instruction."""
    block, effects, live = f.blocks[number], f.effects[number], f.live_out[number]
    after = [0] * len(block)
    for i in range(len(block) - 1, -1, -1):
        after[i] = live
        live = live & ~effects[i][1] | effects[i][0]
    return block, effects, after


STORES = ('sta', 'stx', 'sty', 'stz')
CHANGES = ('inc', 'dec', 'asl', 'lsr', 'rol', 'ror')


def named_operand(form, place, wide):
    """The operand of a variable's byte or word, in the form it was read before."""
    if form.startswith('mos_dbr'):
        form = form.replace('_word', '') + ('_word' if wide else '')
    return '%s(%s%s)' % (form, place[0], '+%d' % place[1] if place[1] else '')


def read_in_place(f, tally):
    """lda V; sta T; .. op T   ->   op V, when V still holds the value at every use."""
    for number in f.reached:
        block, effects, after = with_live(f, number)
        homes, forms = [None] * 32, {}      # variable byte each register byte was loaded from
        held = {'a': [None, None], 'x': [None, None], 'y': [None, None]}
        found = [None] * len(block)

        def drop(test):
            for bytes_ in (homes, *held.values()):
                for n, place in enumerate(bytes_):
                    if place and test(place):
                        bytes_[n] = None

        for i, ins in enumerate(block):
            op, arg = ins.op, ins.arg
            double = ins.wide or op in ('ldx', 'ldy', 'stx', 'sty', 'cpx', 'cpy')
            size = 2 if double else 1
            place, named = rc_number(arg), memory_place(arg)
            if place is not None and op not in STORES and op not in CHANGES:
                source = homes[place:place + size]
                if None not in source and all(s == (source[0][0], source[0][1] + n) for n, s in enumerate(source)):
                    found[i] = named_operand(forms[source[0][0]], source[0], double)
            if op in ('lda', 'ldx', 'ldy'):
                target = held[op[-1]]
                if named:
                    forms.setdefault(named[0], arg.split('(')[0])
                    target[:size] = [(named[0], named[1] + n) for n in range(size)]
                else:
                    target[:size] = homes[place:place + size] if place is not None else [None] * size
            elif op in ('sta', 'stx', 'sty') and place is not None:
                homes[place:place + size] = held[op[-1]][:size]
            elif op in ('tax', 'tay', 'txy', 'tyx'):
                held[op[2]][:] = held[op[1]]
            elif op in ('txa', 'tya'):
                held['a'][:size] = held[op[1]][:size]
            elif op in ('pla', 'plx', 'ply'):
                held[op[2]][:] = [None, None]
            elif op == 'jsl':
                homes[:] = [None] * 32
                for bytes_ in held.values():
                    bytes_[:] = [None, None]
            elif op in STORES or op in CHANGES and arg:
                if place is not None:
                    homes[place:place + size] = [None] * size
                elif named:
                    drop(lambda p: p[0] == named[0] and p[1] in range(named[1], named[1] + size))
                else:
                    drop(lambda p: not p[0].endswith('_sstk'))
            else:
                writes = effects[i][1]
                for name, mask in (('a', A), ('x', X), ('y', Y)):
                    if writes & mask:
                        held[name][:] = [None, None]
        for i, store in enumerate(block):
            place = rc_number(store.arg)
            if store.gone or place is None or store.op not in ('sta', 'stx', 'sty'):
                continue
            taken = (3 if store.wide or store.op != 'sta' else 1) << place
            uses, cost, end = [], -28, None
            for j in range(i + 1, len(block)):
                if effects[j][0] & taken:
                    operand = found[j]
                    if not operand or operand.startswith('mos24') and block[j].op[-1] in 'xy':
                        break
                    uses.append(j)
                    cost += 0 if operand.startswith('mos8') else 13 if operand.startswith('mos24') else 7
                elif effects[j][1] & taken and effects[j][1] & taken != taken or block[j].op == 'jsl':
                    break
                if not after[j] & taken or effects[j][1] & taken:
                    end = j
                    break
            if end is None or not uses or cost >= 0:
                continue
            for j in uses:
                block[j].arg = found[j]
            store.gone = True
            tally['read where it came from'] += 1


def fold_offsets(f, tally):
    """tya; clc; adc #k; tax; lda V,x   ->   lda V+k,y"""
    for number in f.reached:
        block = f.blocks[number]
        count, words, carry = 0, {}, None       # register or zero page word: (origin, offset)

        def word(place):
            nonlocal count
            if place not in words:
                count += 1
                words[place] = (count, 0)
            return words[place]

        for i, ins in enumerate(block):
            op, arg = ins.op, ins.arg
            number_, index = rc_number(arg), arg[-2:]
            if index in (',x', ',y') and op in WITH_A | {'lda', 'sta'}:
                found = re.fullmatch(r'(mos_dbr7e16(?:_word)?)\((?:([A-Za-z_.][\w.$]*)\+)?(\d+)?([A-Za-z_.][\w.$]*)?\),[xy]', arg)
                mine, other = ('x', 'y') if index == ',x' else ('y', 'x')
                here, there = word(mine), word(other)
                if found and here[0] == there[0] and here[1] > there[1]:
                    symbol = found[2] or found[4] or ''
                    offset = int(found[3] or 0) + here[1] - there[1]
                    ins.arg = '%s(%s%d),%s' % (found[1], symbol + '+' if symbol else '', offset, other)
                    tally['offset folded'] += 1
            wide = ins.wide
            if op in ('tax', 'tay', 'txy', 'tyx') or op in ('txa', 'tya') and wide:
                words[op[2]] = word(op[1])
            elif op in ('lda', 'ldx', 'ldy') and number_ is not None and (wide or op != 'lda'):
                words[op[-1]] = word(number_)
            elif op in ('sta', 'stx', 'sty') and number_ is not None and (wide or op != 'sta'):
                words[number_] = word(op[-1])
                words.pop(number_ - 1, None)
                words.pop(number_ + 1, None)
            elif op in ('inx', 'dex', 'iny', 'dey') or op in ('inc', 'dec') and not arg and wide:
                place = op[2] if op[2] in 'xy' else 'a'
                origin, offset = word(place)
                words[place] = (origin, offset + (1 if op[:2] == 'in' else -1))
            elif op == 'adc' and wide and carry == 0 and re.fullmatch(r'#\d+', arg) and int(arg[1:]) < 256:
                origin, offset = word('a')
                words['a'] = (origin, offset + int(arg[1:]))
            elif op == 'jsl':
                words.clear()
            elif op in STORES or op in CHANGES and arg:
                if number_ is not None:
                    for near in (number_ - 1, number_, number_ + 1):
                        words.pop(near, None)
            elif op not in STORES:
                name = op[-1] if op in ('ldx', 'ldy', 'plx', 'ply') else 'a'
                if op in WITH_A - {'cmp'} | {'lda', 'ldx', 'ldy', 'pla', 'plx', 'ply', 'xba', 'txa', 'tya'} | set(CHANGES):
                    words.pop(name, None)
            if op in ('clc', 'sec'):
                carry = 0 if op == 'clc' else 1
            elif op in ('adc', 'sbc', 'cmp', 'cpx', 'cpy', 'plp', 'jsl') or op in CHANGES:
                carry = None


def shift_by_nine(f, tally):
    """The low word of a 32-bit value >> 9 is the word one byte up, shifted once.

    The compiler builds it from both halves with a dozen shifts. This follows
    single bits, so it does not matter in which way."""
    for number in f.reached:
        block, effects, after = with_live(f, number)
        count, bits, carry = 0, {}, None        # place of a byte: its eight bits, low first
        forms, result = {}, []

        def fresh():
            nonlocal count
            count += 1
            return tuple((count, n) for n in range(8))

        def byte(place):
            if place not in bits:
                bits[place] = fresh()
            return bits[place]

        def shorter(value):
            """Instructions that load the wanted sixteen bits."""
            if any(b is None or b == 0 or b == 1 for b in value):
                return None
            low, middle, high = value[0][0], value[7][0], value[15][0]
            if value != tuple((low, n) for n in range(1, 8)) + tuple((middle, n) for n in range(8)) + ((high, 0),) \
                    or len({low, middle, high}) != 3:
                return None
            where = {}
            for place, content in bits.items():
                if place not in ('al', 'ah', 'xl', 'xh', 'yl', 'yh') and content[0] in ((low, 0), (middle, 0), (high, 0)) \
                        and content == tuple((content[0][0], n) for n in range(8)):
                    where.setdefault(content[0][0], []).append(place)

            def operand(place, wide):
                return '__rc%d' % place if isinstance(place, int) else named_operand(forms[place[0]], place, wide)

            def following(place, n):
                return place + n if isinstance(place, int) else (place[0], place[1] + n)

            for start in sorted(where.get(low, []), key=lambda p: isinstance(p, tuple)):
                if following(start, 1) in where.get(middle, []) and following(start, 2) in where.get(high, []) \
                        and (not isinstance(start, int) or start < 29):
                    return [('lda', operand(following(start, 2), True), True), ('lsr', '', True),
                            ('lda', operand(start, True), True), ('ror', '', True)]
            if len(where) == 3:
                return [('sep', '#32', True), ('lda', operand(where[high][0], False), False), ('lsr', '', False),
                        ('lda', operand(where[middle][0], False), False), ('xba', '', False),
                        ('lda', operand(where[low][0], False), False), ('rep', '#32', False), ('ror', '', True)]
            return None

        PAIRS = {'a': ('al', 'ah'), 'x': ('xl', 'xh'), 'y': ('yl', 'yh')}
        for i, ins in enumerate(block):
            op, arg, wide = ins.op, ins.arg, ins.wide
            double = wide or op in ('ldx', 'ldy', 'stx', 'sty', 'cpx', 'cpy')
            size = 2 if double else 1
            home, named = rc_number(arg), memory_place(arg)
            memory = [home + n for n in range(size)] if home is not None else \
                [(named[0], named[1] + n) for n in range(size)] if named else None
            if named:
                forms.setdefault(named[0], arg.split('(')[0])
            immediate = re.fullmatch(r'#(\d+)', arg)
            operand = [byte(p) for p in memory] if memory else \
                [tuple(int(immediate[1]) >> n & 1 for n in range(8 * k, 8 * k + 8)) for k in range(size)] if immediate else None
            accumulator = PAIRS['a'][:size]
            result.append(ins)
            if op in ('lda', 'ldx', 'ldy'):
                for n, place in enumerate(PAIRS[op[-1]][:size]):
                    bits[place] = operand[n] if operand else fresh()
            elif op in ('sta', 'stx', 'sty') and memory:
                for n, place in enumerate(PAIRS[op[-1]][:size]):
                    bits[memory[n]] = byte(place)
            elif op in ('tax', 'tay', 'txy', 'tyx', 'txa', 'tya'):
                moved = 2 if op[2] != 'a' or wide else 1
                for source, target in zip(PAIRS[op[1]][:moved], PAIRS[op[2]][:moved]):
                    bits[target] = byte(source)
            elif op == 'xba':
                bits['al'], bits['ah'] = byte('ah'), byte('al')
            elif op in ('and', 'ora', 'eor') and operand:
                for n, place in enumerate(accumulator):
                    ours = byte(place)
                    unknown = fresh()
                    new = []
                    for k in range(8):
                        p, q = ours[k], operand[n][k]
                        if op == 'and':
                            new.append(0 if p == 0 or q == 0 else p if q == 1 else q if p == 1 else unknown[k])
                        else:
                            new.append(p if q == 0 else q if p == 0 else unknown[k])
                    bits[place] = tuple(new)
            elif op in ('asl', 'lsr', 'rol', 'ror') and not arg:
                value = sum((byte(p) for p in accumulator), ())
                entering = 0 if op in ('asl', 'lsr') else carry if carry is not None else fresh()[0]
                if op in ('asl', 'rol'):
                    value, carry = (entering,) + value[:-1], value[-1]
                else:
                    value, carry = value[1:] + (entering,), value[0]
                for n, place in enumerate(accumulator):
                    bits[place] = value[8 * n:8 * n + 8]
            else:
                writes = effects[i][1]
                if op == 'jsl':
                    bits = {p: b for p, b in bits.items() if isinstance(p, tuple) and p[0].endswith('_sstk')}
                else:
                    if op in STORES or op in CHANGES:
                        if memory:
                            for place in memory:
                                bits.pop(place, None)
                        else:
                            bits = {p: b for p, b in bits.items() if not isinstance(p, tuple) or p[0].endswith('_sstk')}
                    if writes & A:
                        bits.pop('al', None)
                        if double:
                            bits.pop('ah', None)
                    if writes & X:
                        bits.pop('xl', None), bits.pop('xh', None)
                    if writes & Y:
                        bits.pop('yl', None), bits.pop('yh', None)
            if op in ('clc', 'sec'):
                carry = 0 if op == 'clc' else 1
            elif effects[i][1] & C and op not in ('asl', 'lsr', 'rol', 'ror') or op == 'jsl':
                carry = None
            if wide and op in ('ora', 'ror') and not arg.startswith('#') and not after[i] & (C | V):
                new = shorter(byte('al') + byte('ah'))
                before = [(r.op, r.arg) for r in result[-8:]]
                if new and before[-len(new):] != [n[:2] for n in new] and before[-4:-2] + before[-1:] != [n[:2] for n in new[:2] + new[-1:]]:
                    result[-1:] = [made(*n) for n in new]
                    tally['shift by nine'] += 1
        block[:] = result


def made(op, arg, wide):
    ins = Instruction(op, arg)
    ins.wide = wide
    return ins


def keep_flags(f, tally):
    """php .. plp around loads and stores that leave the wanted flags alone, or
    around code that can keep the tested value in a free index register."""
    for number, block in enumerate(f.blocks):
        if number not in f.reached:
            continue
        effects, live, after = f.effects[number], f.live_out[number], [0] * len(block)
        for i in range(len(block) - 1, -1, -1):
            after[i] = live
            live = live & ~effects[i][1] | effects[i][0]
        for i, first in enumerate(block):
            if first.op != 'php' or first.gone:
                continue
            j = i + 1
            while j < len(block) and block[j].op not in ('php', 'plp', 'pha', 'pla', 'phx', 'plx', 'phy', 'ply', 'jsl') \
                    and not block[j].arg.endswith(',s'):
                j += 1
            if j >= len(block) or block[j].op != 'plp' or block[j].wide != first.wide or block[j].gone:
                continue
            reads = writes = 0
            for r, w in effects[i + 1:j]:
                reads, writes = reads | r, writes | w
            wanted = after[j] & (C | NZ | V)
            if reads & (C | NZ | V) & ~writes:
                continue
            if not wanted & writes:
                first.gone = block[j].gone = True
                tally['flags left alone'] += 1
                continue
            tested = block[i - 1] if i else None
            a_flags = tested is not None and (tested.op in ('lda', 'and', 'ora', 'eor', 'txa', 'tya')
                                              or tested.op == 'cmp' and tested.arg == '#0')
            if a_flags and first.wide is not None and not wanted & (C | V) and not after[j] & A:
                for free, out, back in ((X, 'tax', 'txa'), (Y, 'tay', 'tya')):
                    if not (reads | writes | after[j]) & free:
                        first.op, block[j].op = out, back
                        tally['flags from a register'] += 1
                        break


def use_index_registers(f, tally):
    """sta T .. lda T with nothing else reading T   ->   tax .. txa"""
    for number, block in enumerate(f.blocks):
        if number not in f.reached:
            continue
        effects, live, after = f.effects[number], f.live_out[number], [0] * len(block)
        for i in range(len(block) - 1, -1, -1):
            after[i] = live
            live = live & ~effects[i][1] | effects[i][0]
        taken = [0] * len(block)                # index registers used here by an earlier change
        for i, store in enumerate(block):
            place = rc_number(store.arg)
            if store.op != 'sta' or place is None or store.gone or store.wide is None or after[i] & NZ:
                continue
            home = (3 if store.wide else 1) << place
            loads, busy, last = [], after[i] & (X | Y), None
            if not after[i] & home:
                continue
            free = (X | Y) & ~after[i]
            for j in range(i + 1, len(block)):
                reads, writes = effects[j]
                ins = block[j]
                if reads & home:
                    if ins.op == 'lda' and ins.arg == store.arg and ins.wide == store.wide and not ins.gone:
                        loads.append(j)
                    else:
                        break
                elif writes & home or ins.op == 'jsl':
                    break
                free &= ~(reads | writes | taken[j])
                if not after[j] & home:
                    last = j
                    break
                if not free:
                    break
            if last is None or not loads or not free:
                continue
            register = X if free & X else Y
            if after[last] & register:
                continue
            store.op, store.arg = ('tax' if register == X else 'tay'), ''
            for j in loads:
                block[j].op, block[j].arg = ('txa' if register == X else 'tya'), ''
            for j in range(i, last + 1):
                taken[j] |= register
            tally['kept in a register'] += 1


def shorten_jumps(f, tally):
    """Jump straight to the target, and not at all to the next instruction."""
    items = [i for i in f.items if isinstance(i, str) or not i.gone]
    position = {item: n for n, item in enumerate(items) if isinstance(item, str)}

    def instruction_at(label):
        n = position[label]
        while isinstance(items[n], str):
            n += 1
        return items[n]

    for n, item in enumerate(items):
        if isinstance(item, str) or item.op not in JUMPS:
            continue
        for _ in range(8):
            target = instruction_at(item.arg)
            if target.op not in JUMPS or target is item or target.arg == item.arg:
                break
            item.arg = target.arg
            tally['jump to a jump'] += 1
        if instruction_at(item.arg).op == 'rtl':
            item.op, item.arg = 'rtl', ''
            tally['jump to a return'] += 1
            continue
        following = n + 1
        while following < len(items) and isinstance(items[following], str):
            if items[following] == item.arg:
                item.gone = True
                tally['jump to the next'] += 1
                break
            following += 1
    items = [i for i in items if isinstance(i, str) or not i.gone]

    # Distances, from sizes that are never too small.
    def size(item):
        if isinstance(item, str):
            return 0
        if item.op in CONDITIONS or item.op == 'bra':
            return 2
        if item.op == 'brl':
            return 3
        if item.op == 'jsl' or 'mos24(' in item.arg:
            return 4
        if item.arg == '':
            return 1
        return 2 if item.arg.startswith(('[', '(', '__rc')) or item.op in ('sep', 'rep') else 3

    REACH = 120
    changed = True
    while changed:
        changed = False
        place, offsets = 0, []
        for item in items:
            offsets.append(place)
            place += size(item)
        position = {item: n for n, item in enumerate(items) if isinstance(item, str)}
        for n, item in enumerate(items):
            if isinstance(item, str) or item.op != 'brl' or abs(offsets[position[item.arg]] - offsets[n]) > REACH:
                continue
            before = items[n - 1]
            if not isinstance(before, str) and before.op in CONDITIONS:
                following = n + 1
                while following < len(items) and isinstance(items[following], str) and items[following] != before.arg:
                    following += 1
                if following < len(items) and items[following] == before.arg:
                    before.op, before.arg = OPPOSITE[before.op], item.arg
                    del items[n]
                    tally['branch over a jump'] += 1
                    changed = True
                    break
            item.op = 'bra'
            tally['short jump'] += 1
    f.items = items


def parse(lines):
    items = []
    for line in lines:
        text = line.split(';')[0].strip()
        if not text:
            continue
        if text.endswith(':'):
            items.append(text[:-1])
            continue
        found = re.fullmatch(r'([a-z]{3})(?:\s+(.*))?', text)
        if not found:
            raise Unsupported(text)
        items.append(Instruction(found[1], (found[2] or '').replace(' ', '')))
    return items


def written_out(f):
    """The function's lines, with the size of every constant spelled out."""
    lines = []
    for item in f.items:
        if isinstance(item, str):
            lines.append(item + ':')
            continue
        arg = item.arg
        if re.fullmatch(r'#\d+', arg) and item.op not in ('sep', 'rep') and (item.wide or item.op[-1] in 'xy'):
            arg = '#mos16(%s)' % arg[1:]
        lines.append('\t%s\t%s' % (item.op, arg) if arg else '\t' + item.op)
    return lines


ALL_STEPS = ('shifts', 'dead', 'places', 'values', 'offsets', 'sequences', 'flags', 'registers', 'jumps')


def tidy(text, rounds=6, steps=ALL_STEPS):
    """The tidied program and how often each kind of change was made."""
    lines, tally = text.split('\n'), Counter()
    names = {m[1] for m in re.finditer(r'(?m)^\s+\.type\s+([^,\s]+),@function', text)}
    # Functions named by anything but a call: exported, or their address is used.
    outside = set()
    for line in lines:
        if not re.match(r'\s+(jsl|\.type|\.size|\.section|\.addrsig_sym)\s|[^\s:;]+:', line):
            outside.update(names.intersection(re.findall(r'[\w.$]+', line.split(';')[0])))
    functions, places, start, name = [], [], None, None
    for number, line in enumerate(lines):
        if start is None:
            found = re.match(r'([^\s:;]+):', line)
            if found and found[1] in names:
                start, name = number + 1, found[1]
        elif re.match(r'\s+\.size\s', line):
            f = Function(name, parse(lines[start:number]))
            f.find_widths()
            functions.append(f)
            places.append((start, number))
            start = None
    for _ in range(rounds):
        before = sum(tally.values())
        summaries = summarize(functions)
        wanted = find_wanted(functions, summaries, outside)
        for f in functions:
            for name, step in (('shifts', shift_by_nine), ('dead', drop_dead), ('places', read_in_place),
                               ('values', lambda f, t: reuse_values(f, summaries, t)), ('offsets', fold_offsets),
                               ('sequences', shorten_sequences), ('flags', keep_flags),
                               ('registers', use_index_registers)):
                if name not in steps:
                    continue
                f.find_effects(summaries)
                f.find_live(wanted[f.name])
                step(f, tally)
                if name == 'shifts':
                    f.rebuild()
                f.find_blocks()
                f.find_widths()
                for block in f.blocks:      # the mode is already what is asked for
                    for ins in block:
                        if ins.op in ('sep', 'rep') and ins.wide is (ins.op == 'rep') and steps:
                            ins.gone = True
                            tally['mode already set'] += 1
                f.find_blocks()
                f.find_widths()
        if sum(tally.values()) == before:
            break
    result, copied = [], 0
    for f, (start, end) in zip(functions, places):
        if 'jumps' in steps:
            shorten_jumps(f, tally)
        result += lines[copied:start] + written_out(f)
        copied = end
    result += lines[copied:]
    return '\n'.join(result), dict(tally)


if __name__ == '__main__':
    source, target = sys.argv[1:3]
    with open(source) as file:
        tidied, counts = tidy(file.read(), *([6, ()] if '--unchanged' in sys.argv else []))
    with open(target, 'w', newline='\n') as file:
        file.write(tidied)
    for what, count in sorted(counts.items(), key=lambda c: -c[1]):
        print('%6d %s' % (count, what))
