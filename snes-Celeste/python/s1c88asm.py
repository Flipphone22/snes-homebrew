#!/usr/bin/env python3
"""Assembler and linker for the Pokemon mini's S1C88 CPU.

All source files are assembled together, so there are no object files:

    s1c88asm.py -o game.min -m game.map --layout LAYOUT file.s ...

LAYOUT lists the areas in placement order, separated by commas.  NAME@ADDR
fixes an area's start; otherwise it follows the area before it, rounded up
to a multiple of ALIGN when written NAME%ALIGN.  A name in
parentheses holds only reserved space (RAM) and puts no bytes in the image.
Example: "HEADER@0x2100,CODE,CONST,(DATA)@0x14E0,(STACK)".

Syntax follows the PokeMini emulator's disassembly ("MOV A, [X+#ss]"):
registers A B L H BA HL X Y SP N F I XI YI U V; "#expr" is an immediate;
memory is [HL] [X] [Y] [X+e] [Y+e] [X+L] [Y+L] [SP+e] [N+e] or [e].
An absolute [e] whose high byte equals --npage is assembled as [N+e].
Branches and calls take a label and use the short form when it reaches.

A file given with -l is a library file: it is only assembled when it defines
a global symbol that the program uses and nothing else defines.

Directives: .area NAME, .globl sym, .module name, .db/.byte, .dw/.word,
.ds n, .ascii "text", .org addr (inside an area), sym = expr.
A symbol is local to its file unless the file names it in .globl.
The linker defines s_NAME and l_NAME (start and length) for every area.
"""

import argparse
import re
import sys

OPCODES = """
00 ADD A,A
01 ADD A,B
02 ADD A,#nn
03 ADD A,[HL]
04 ADD A,[N+#nn]
05 ADD A,[#nnnn]
06 ADD A,[X]
07 ADD A,[Y]
08 ADC A,A
09 ADC A,B
0A ADC A,#nn
0B ADC A,[HL]
0C ADC A,[N+#nn]
0D ADC A,[#nnnn]
0E ADC A,[X]
0F ADC A,[Y]
10 SUB A,A
11 SUB A,B
12 SUB A,#nn
13 SUB A,[HL]
14 SUB A,[N+#nn]
15 SUB A,[#nnnn]
16 SUB A,[X]
17 SUB A,[Y]
18 SBC A,A
19 SBC A,B
1A SBC A,#nn
1B SBC A,[HL]
1C SBC A,[N+#nn]
1D SBC A,[#nnnn]
1E SBC A,[X]
1F SBC A,[Y]
20 AND A,A
21 AND A,B
22 AND A,#nn
23 AND A,[HL]
24 AND A,[N+#nn]
25 AND A,[#nnnn]
26 AND A,[X]
27 AND A,[Y]
28 OR A,A
29 OR A,B
2A OR A,#nn
2B OR A,[HL]
2C OR A,[N+#nn]
2D OR A,[#nnnn]
2E OR A,[X]
2F OR A,[Y]
30 CMP A,A
31 CMP A,B
32 CMP A,#nn
33 CMP A,[HL]
34 CMP A,[N+#nn]
35 CMP A,[#nnnn]
36 CMP A,[X]
37 CMP A,[Y]
38 XOR A,A
39 XOR A,B
3A XOR A,#nn
3B XOR A,[HL]
3C XOR A,[N+#nn]
3D XOR A,[#nnnn]
3E XOR A,[X]
3F XOR A,[Y]
40 MOV A,A
41 MOV A,B
42 MOV A,L
43 MOV A,H
44 MOV A,[N+#nn]
45 MOV A,[HL]
46 MOV A,[X]
47 MOV A,[Y]
48 MOV B,A
49 MOV B,B
4A MOV B,L
4B MOV B,H
4C MOV B,[N+#nn]
4D MOV B,[HL]
4E MOV B,[X]
4F MOV B,[Y]
50 MOV L,A
51 MOV L,B
52 MOV L,L
53 MOV L,H
54 MOV L,[N+#nn]
55 MOV L,[HL]
56 MOV L,[X]
57 MOV L,[Y]
58 MOV H,A
59 MOV H,B
5A MOV H,L
5B MOV H,H
5C MOV H,[N+#nn]
5D MOV H,[HL]
5E MOV H,[X]
5F MOV H,[Y]
60 MOV [X],A
61 MOV [X],B
62 MOV [X],L
63 MOV [X],H
64 MOV [X],[N+#nn]
65 MOV [X],[HL]
66 MOV [X],[X]
67 MOV [X],[Y]
68 MOV [HL],A
69 MOV [HL],B
6A MOV [HL],L
6B MOV [HL],H
6C MOV [HL],[N+#nn]
6D MOV [HL],[HL]
6E MOV [HL],[X]
6F MOV [HL],[Y]
70 MOV [Y],A
71 MOV [Y],B
72 MOV [Y],L
73 MOV [Y],H
74 MOV [Y],[N+#nn]
75 MOV [Y],[HL]
76 MOV [Y],[X]
77 MOV [Y],[Y]
78 MOV [N+#nn],A
79 MOV [N+#nn],B
7A MOV [N+#nn],L
7B MOV [N+#nn],H
7D MOV [N+#nn],[HL]
7E MOV [N+#nn],[X]
7F MOV [N+#nn],[Y]
80 INC A
81 INC B
82 INC L
83 INC H
84 INC N
85 INC [N+#nn]
86 INC [HL]
87 INC SP
88 DEC A
89 DEC B
8A DEC L
8B DEC H
8C DEC N
8D DEC [N+#nn]
8E DEC [HL]
8F DEC SP
90 INC BA
91 INC HL
92 INC X
93 INC Y
94 TST A,B
95 TST [HL],#nn
96 TST A,#nn
97 TST B,#nn
98 DEC BA
99 DEC HL
9A DEC X
9B DEC Y
9C AND F,#nn
9D OR F,#nn
9E XOR F,#nn
9F MOV F,#nn
A0 PUSH BA
A1 PUSH HL
A2 PUSH X
A3 PUSH Y
A4 PUSH N
A5 PUSH I
A6 PUSHX
A7 PUSH F
A8 POP BA
A9 POP HL
AA POP X
AB POP Y
AC POP N
AD POP I
AE POPX
AF POP F
B0 MOV A,#nn
B1 MOV B,#nn
B2 MOV L,#nn
B3 MOV H,#nn
B4 MOV N,#nn
B5 MOV [HL],#nn
B6 MOV [X],#nn
B7 MOV [Y],#nn
B8 MOV BA,[#nnnn]
B9 MOV HL,[#nnnn]
BA MOV X,[#nnnn]
BB MOV Y,[#nnnn]
BC MOV [#nnnn],BA
BD MOV [#nnnn],HL
BE MOV [#nnnn],X
BF MOV [#nnnn],Y
C0 ADD BA,#nnnn
C1 ADD HL,#nnnn
C2 ADD X,#nnnn
C3 ADD Y,#nnnn
C4 MOV BA,#nnnn
C5 MOV HL,#nnnn
C6 MOV X,#nnnn
C7 MOV Y,#nnnn
C8 XCHG BA,HL
C9 XCHG BA,X
CA XCHG BA,Y
CB XCHG BA,SP
CC XCHG A,B
CD XCHG A,[HL]
D0 SUB BA,#nnnn
D1 SUB HL,#nnnn
D2 SUB X,#nnnn
D3 SUB Y,#nnnn
D4 CMP BA,#nnnn
D5 CMP HL,#nnnn
D6 CMP X,#nnnn
D7 CMP Y,#nnnn
D8 AND [N+#nn],#nn
D9 OR [N+#nn],#nn
DA XOR [N+#nn],#nn
DB CMP [N+#nn],#nn
DC TST [N+#nn],#nn
DD MOV [N+#nn],#nn
DE PACK
DF UNPACK
E0 CALLC #ss
E1 CALLNC #ss
E2 CALLZ #ss
E3 CALLNZ #ss
E4 JC #ss
E5 JNC #ss
E6 JZ #ss
E7 JNZ #ss
E8 CALLC #ssss
E9 CALLNC #ssss
EA CALLZ #ssss
EB CALLNZ #ssss
EC JC #ssss
ED JNC #ssss
EE JZ #ssss
EF JNZ #ssss
F0 CALL #ss
F1 JMP #ss
F2 CALL #ssss
F3 JMP #ssss
F4 JMP HL
F5 JDBNZ #ss
F6 SWAP A
F7 SWAP [HL]
F8 RET
F9 RETI
FA RETSKIP
FB CALL [#nnnn]
FC CINT #nn
FD JINT #nn
FF NOP
CE00 ADD A,[X+#ss]
CE01 ADD A,[Y+#ss]
CE02 ADD A,[X+L]
CE03 ADD A,[Y+L]
CE04 ADD [HL],A
CE05 ADD [HL],#nn
CE06 ADD [HL],[X]
CE07 ADD [HL],[Y]
CE08 ADC A,[X+#ss]
CE09 ADC A,[Y+#ss]
CE0A ADC A,[X+L]
CE0B ADC A,[Y+L]
CE0C ADC [HL],A
CE0D ADC [HL],#nn
CE0E ADC [HL],[X]
CE0F ADC [HL],[Y]
CE10 SUB A,[X+#ss]
CE11 SUB A,[Y+#ss]
CE12 SUB A,[X+L]
CE13 SUB A,[Y+L]
CE14 SUB [HL],A
CE15 SUB [HL],#nn
CE16 SUB [HL],[X]
CE17 SUB [HL],[Y]
CE18 SBC A,[X+#ss]
CE19 SBC A,[Y+#ss]
CE1A SBC A,[X+L]
CE1B SBC A,[Y+L]
CE1C SBC [HL],A
CE1D SBC [HL],#nn
CE1E SBC [HL],[X]
CE1F SBC [HL],[Y]
CE20 AND A,[X+#ss]
CE21 AND A,[Y+#ss]
CE22 AND A,[X+L]
CE23 AND A,[Y+L]
CE24 AND [HL],A
CE25 AND [HL],#nn
CE26 AND [HL],[X]
CE27 AND [HL],[Y]
CE28 OR A,[X+#ss]
CE29 OR A,[Y+#ss]
CE2A OR A,[X+L]
CE2B OR A,[Y+L]
CE2C OR [HL],A
CE2D OR [HL],#nn
CE2E OR [HL],[X]
CE2F OR [HL],[Y]
CE30 CMP A,[X+#ss]
CE31 CMP A,[Y+#ss]
CE32 CMP A,[X+L]
CE33 CMP A,[Y+L]
CE34 CMP [HL],A
CE35 CMP [HL],#nn
CE36 CMP [HL],[X]
CE37 CMP [HL],[Y]
CE38 XOR A,[X+#ss]
CE39 XOR A,[Y+#ss]
CE3A XOR A,[X+L]
CE3B XOR A,[Y+L]
CE3C XOR [HL],A
CE3D XOR [HL],#nn
CE3E XOR [HL],[X]
CE3F XOR [HL],[Y]
CE40 MOV A,[X+#ss]
CE41 MOV A,[Y+#ss]
CE42 MOV A,[X+L]
CE43 MOV A,[Y+L]
CE44 MOV [X+#ss],A
CE45 MOV [Y+#ss],A
CE46 MOV [X+L],A
CE47 MOV [Y+L],A
CE48 MOV B,[X+#ss]
CE49 MOV B,[Y+#ss]
CE4A MOV B,[X+L]
CE4B MOV B,[Y+L]
CE4C MOV [X+#ss],B
CE4D MOV [Y+#ss],B
CE4E MOV [X+L],B
CE4F MOV [Y+L],B
CE50 MOV L,[X+#ss]
CE51 MOV L,[Y+#ss]
CE52 MOV L,[X+L]
CE53 MOV L,[Y+L]
CE54 MOV [X+#ss],L
CE55 MOV [Y+#ss],L
CE56 MOV [X+L],L
CE57 MOV [Y+L],L
CE58 MOV H,[X+#ss]
CE59 MOV H,[Y+#ss]
CE5A MOV H,[X+L]
CE5B MOV H,[Y+L]
CE5C MOV [X+#ss],H
CE5D MOV [Y+#ss],H
CE5E MOV [X+L],H
CE5F MOV [Y+L],H
CE60 MOV [HL],[X+#ss]
CE61 MOV [HL],[Y+#ss]
CE62 MOV [HL],[X+L]
CE63 MOV [HL],[Y+L]
CE68 MOV [X],[X+#ss]
CE69 MOV [X],[Y+#ss]
CE6A MOV [X],[X+L]
CE6B MOV [X],[Y+L]
CE78 MOV [Y],[X+#ss]
CE79 MOV [Y],[Y+#ss]
CE7A MOV [Y],[X+L]
CE7B MOV [Y],[Y+L]
CE80 SAL A
CE81 SAL B
CE82 SAL [N+#nn]
CE83 SAL [HL]
CE84 SHL A
CE85 SHL B
CE86 SHL [N+#nn]
CE87 SHL [HL]
CE88 SAR A
CE89 SAR B
CE8A SAR [N+#nn]
CE8B SAR [HL]
CE8C SHR A
CE8D SHR B
CE8E SHR [N+#nn]
CE8F SHR [HL]
CE90 ROLC A
CE91 ROLC B
CE92 ROLC [N+#nn]
CE93 ROLC [HL]
CE94 ROL A
CE95 ROL B
CE96 ROL [N+#nn]
CE97 ROL [HL]
CE98 RORC A
CE99 RORC B
CE9A RORC [N+#nn]
CE9B RORC [HL]
CE9C ROR A
CE9D ROR B
CE9E ROR [N+#nn]
CE9F ROR [HL]
CEA0 NOT A
CEA1 NOT B
CEA2 NOT [N+#nn]
CEA3 NOT [HL]
CEA4 NEG A
CEA5 NEG B
CEA6 NEG [N+#nn]
CEA7 NEG [HL]
CEA8 EX BA,A
CEAE HALT
CEAF STOP
CEB0 AND B,#nn
CEB1 AND L,#nn
CEB2 AND H,#nn
CEB3 MOV H,V
CEB4 OR B,#nn
CEB5 OR L,#nn
CEB6 OR H,#nn
CEB8 XOR B,#nn
CEB9 XOR L,#nn
CEBA XOR H,#nn
CEBC CMP B,#nn
CEBD CMP L,#nn
CEBE CMP H,#nn
CEBF CMP N,#nn
CEC0 MOV A,N
CEC1 MOV A,F
CEC2 MOV N,A
CEC3 MOV F,A
CEC4 MOV U,#nn
CEC5 MOV I,#nn
CEC6 MOV XI,#nn
CEC7 MOV YI,#nn
CEC8 MOV A,V
CEC9 MOV A,I
CECA MOV A,XI
CECB MOV A,YI
CECC MOV U,A
CECD MOV I,A
CECE MOV XI,A
CECF MOV YI,A
CED0 MOV A,[#nnnn]
CED1 MOV B,[#nnnn]
CED2 MOV L,[#nnnn]
CED3 MOV H,[#nnnn]
CED4 MOV [#nnnn],A
CED5 MOV [#nnnn],B
CED6 MOV [#nnnn],L
CED7 MOV [#nnnn],H
CED8 MUL L,A
CED9 DIV HL,A
CEE0 JL #ss
CEE1 JLE #ss
CEE2 JG #ss
CEE3 JGE #ss
CEE4 JO #ss
CEE5 JNO #ss
CEE6 JP #ss
CEE7 JNP #ss
CEE8 JNX0 #ss
CEE9 JNX1 #ss
CEEA JNX2 #ss
CEEB JNX3 #ss
CEEC JX0 #ss
CEED JX1 #ss
CEEE JX2 #ss
CEEF JX3 #ss
CEF0 CALLL #ss
CEF1 CALLLE #ss
CEF2 CALLG #ss
CEF3 CALLGE #ss
CEF4 CALLO #ss
CEF5 CALLNO #ss
CEF6 CALLNS #ss
CEF7 CALLS #ss
CEF8 CALLNX0 #ss
CEF9 CALLNX1 #ss
CEFA CALLNX2 #ss
CEFB CALLNX3 #ss
CEFC CALLX0 #ss
CEFD CALLX1 #ss
CEFE CALLX2 #ss
CEFF CALLX3 #ss
CF00 ADD BA,BA
CF01 ADD BA,HL
CF02 ADD BA,X
CF03 ADD BA,Y
CF04 ADC BA,BA
CF05 ADC BA,HL
CF06 ADC BA,X
CF07 ADC BA,Y
CF08 SUB BA,BA
CF09 SUB BA,HL
CF0A SUB BA,X
CF0B SUB BA,Y
CF0C SBC BA,BA
CF0D SBC BA,HL
CF0E SBC BA,X
CF0F SBC BA,Y
CF18 CMP BA,BA
CF19 CMP BA,HL
CF1A CMP BA,X
CF1B CMP BA,Y
CF20 ADD HL,BA
CF21 ADD HL,HL
CF22 ADD HL,X
CF23 ADD HL,Y
CF24 ADC HL,BA
CF25 ADC HL,HL
CF26 ADC HL,X
CF27 ADC HL,Y
CF28 SUB HL,BA
CF29 SUB HL,HL
CF2A SUB HL,X
CF2B SUB HL,Y
CF2C SBC HL,BA
CF2D SBC HL,HL
CF2E SBC HL,X
CF2F SBC HL,Y
CF38 CMP HL,BA
CF39 CMP HL,HL
CF3A CMP HL,X
CF3B CMP HL,Y
CF40 ADD X,BA
CF41 ADD X,HL
CF42 ADD Y,BA
CF43 ADD Y,HL
CF44 ADD SP,BA
CF45 ADD SP,HL
CF48 SUB X,BA
CF49 SUB X,HL
CF4A SUB Y,BA
CF4B SUB Y,HL
CF4C SUB SP,BA
CF4D SUB SP,HL
CF5C CMP SP,BA
CF5D CMP SP,HL
CF60 ADC BA,#nnnn
CF61 ADC HL,#nnnn
CF62 SBC BA,#nnnn
CF63 SBC HL,#nnnn
CF68 ADD SP,#nnnn
CF6A SUB SP,#nnnn
CF6C CMP SP,#nnnn
CF6E MOV SP,#nnnn
CF70 MOV BA,[SP+#ss]
CF71 MOV HL,[SP+#ss]
CF72 MOV X,[SP+#ss]
CF73 MOV Y,[SP+#ss]
CF74 MOV [SP+#ss],BA
CF75 MOV [SP+#ss],HL
CF76 MOV [SP+#ss],X
CF77 MOV [SP+#ss],Y
CF78 MOV SP,[#nnnn]
CF7C MOV [#nnnn],SP
CFB0 PUSH A
CFB1 PUSH B
CFB2 PUSH L
CFB3 PUSH H
CFB4 POP A
CFB5 POP B
CFB6 POP L
CFB7 POP H
CFB8 PUSHA
CFB9 PUSHAX
CFBC POPA
CFBD POPAX
CFC0 MOV BA,[HL]
CFC1 MOV HL,[HL]
CFC2 MOV X,[HL]
CFC3 MOV Y,[HL]
CFC4 MOV [HL],BA
CFC5 MOV [HL],HL
CFC6 MOV [HL],X
CFC7 MOV [HL],Y
CFD0 MOV BA,[X]
CFD1 MOV HL,[X]
CFD2 MOV X,[X]
CFD3 MOV Y,[X]
CFD4 MOV [X],BA
CFD5 MOV [X],HL
CFD6 MOV [X],X
CFD7 MOV [X],Y
CFD8 MOV BA,[Y]
CFD9 MOV HL,[Y]
CFDA MOV X,[Y]
CFDB MOV Y,[Y]
CFDC MOV [Y],BA
CFDD MOV [Y],HL
CFDE MOV [Y],X
CFDF MOV [Y],Y
CFE0 MOV BA,BA
CFE1 MOV BA,HL
CFE2 MOV BA,X
CFE3 MOV BA,Y
CFE4 MOV HL,BA
CFE5 MOV HL,HL
CFE6 MOV HL,X
CFE7 MOV HL,Y
CFE8 MOV X,BA
CFE9 MOV X,HL
CFEA MOV X,X
CFEB MOV X,Y
CFEC MOV Y,BA
CFED MOV Y,HL
CFEE MOV Y,X
CFEF MOV Y,Y
CFF0 MOV SP,BA
CFF1 MOV SP,HL
CFF2 MOV SP,X
CFF3 MOV SP,Y
CFF4 MOV HL,SP
CFF5 MOV HL,PC
CFF8 MOV BA,SP
CFF9 MOV BA,PC
CFFA MOV X,SP
CFFD MOV A,E
CFFE MOV Y,SP
"""

REGISTERS = {"A", "B", "L", "H", "BA", "HL", "X", "Y", "SP", "N", "F", "I",
             "XI", "YI", "U", "V", "PC", "E"}

SHORT_BRANCH = "#ss"
LONG_BRANCH = "#ssss"

INVERSE = {"JL": "JGE", "JGE": "JL", "JLE": "JG", "JG": "JLE", "JO": "JNO",
           "JNO": "JO", "JP": "JNP", "JNP": "JP"}


class AsmError(Exception):
    pass


def parse_table():
    """Return {mnemonic: [(opcode bytes, operand patterns)]}."""
    table = {}
    for line in OPCODES.strip().split("\n"):
        code, text = line.split(" ", 1)
        mnemonic, _, operands = text.partition(" ")
        patterns = tuple(operands.split(",")) if operands else ()
        table.setdefault(mnemonic, []).append((bytes.fromhex(code), patterns))
    return table


TABLE = parse_table()
BRANCHES = {m for m, forms in TABLE.items()
            if any(p and p[-1] in (SHORT_BRANCH, LONG_BRANCH) for _, p in forms)}


# ---------------------------------------------------------------- expressions

TOKEN = re.compile(r"\s*(0x[0-9A-Fa-f]+|\$[0-9A-Fa-f]+|0b[01]+|\d+|"
                   r"[A-Za-z_.$][\w.$]*|<<|>>|[-+*/%&|^~()<>])")


class Expr:
    """A parsed expression, evaluated later against a symbol lookup."""

    def __init__(self, text):
        self.text = text.strip()
        self.tokens = []
        pos = 0
        while pos < len(text):
            if text[pos:].strip() == "":
                break
            m = TOKEN.match(text, pos)
            if not m:
                raise AsmError("bad expression: " + text)
            self.tokens.append(m.group(1))
            pos = m.end()
        if not self.tokens:
            raise AsmError("empty expression")

    def symbols(self):
        return [t for t in self.tokens if re.match(r"[A-Za-z_.$]", t) and not
                re.match(r"\$[0-9A-Fa-f]+$", t)]

    def value(self, lookup):
        self.pos = 0
        self.lookup = lookup
        result = self._binary(0)
        if self.pos != len(self.tokens):
            raise AsmError("bad expression: " + self.text)
        return result

    LEVELS = [("|",), ("^",), ("&",), ("<<", ">>"), ("+", "-"), ("*", "/", "%")]

    def _binary(self, level):
        if level == len(self.LEVELS):
            return self._unary()
        left = self._binary(level + 1)
        while self.pos < len(self.tokens) and self.tokens[self.pos] in self.LEVELS[level]:
            op = self.tokens[self.pos]
            self.pos += 1
            right = self._binary(level + 1)
            if left is None or right is None:
                left = None
                continue
            left = {"|": lambda: left | right, "^": lambda: left ^ right,
                    "&": lambda: left & right, "<<": lambda: left << right,
                    ">>": lambda: left >> right, "+": lambda: left + right,
                    "-": lambda: left - right, "*": lambda: left * right,
                    "/": lambda: left // right, "%": lambda: left % right}[op]()
        return left

    def _unary(self):
        if self.pos >= len(self.tokens):
            raise AsmError("bad expression: " + self.text)
        token = self.tokens[self.pos]
        self.pos += 1
        if token in ("-", "~", "<", ">", "+"):
            v = self._unary()
            if v is None:
                return None
            return {"-": -v, "~": ~v, "<": v & 0xFF, ">": (v >> 8) & 0xFF, "+": v}[token]
        if token == "(":
            v = self._binary(0)
            if self.pos >= len(self.tokens) or self.tokens[self.pos] != ")":
                raise AsmError("missing ) in " + self.text)
            self.pos += 1
            return v
        if token.startswith("0x"):
            return int(token, 16)
        if token.startswith("0b"):
            return int(token[2:], 2)
        if re.match(r"\$[0-9A-Fa-f]+$", token):
            return int(token[1:], 16)
        if token.isdigit():
            return int(token)
        return self.lookup(token)


# ------------------------------------------------------------------ operands

MEMORY = re.compile(r"^\[\s*(HL|X|Y|SP|N)?\s*(?:([+-])\s*(.*?))?\s*\]$", re.I)


def parse_operand(text):
    """Return (kind, value): ('reg', name), ('imm', Expr), ('mem', base, Expr|'L'|None),
    or ('expr', Expr)."""
    text = text.strip()
    if text.upper() in REGISTERS:
        return ("reg", text.upper())
    if text.startswith("#"):
        return ("imm", Expr(text[1:]))
    if text.startswith("["):
        m = MEMORY.match(text)
        if m and m.group(1):
            base = m.group(1).upper()
            if m.group(2) is None:
                return ("mem", base, None)
            if m.group(3).upper() == "L" and m.group(2) == "+":
                return ("mem", base, "L")
            sign = "-" if m.group(2) == "-" else ""
            return ("mem", base, Expr(sign + "(" + m.group(3) + ")"))
        return ("mem", "ABS", Expr(text[1:-1]))
    return ("expr", Expr(text))


def split_operands(text):
    parts, depth, current = [], 0, ""
    for ch in text:
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += ch
    if current.strip():
        parts.append(current)
    return [p.strip() for p in parts]


# -------------------------------------------------------------- source model

class Item:
    """One statement placed in an area."""

    def __init__(self, module, line, kind, payload):
        self.module = module
        self.line = line
        self.kind = kind          # 'insn', 'data', 'space', 'label', 'org'
        self.payload = payload
        self.size = 0
        self.choice = None        # chosen (opcode, patterns) for instructions
        self.address = None


class Module:
    def __init__(self, name):
        self.name = name
        self.symbols = {}         # local name -> (area, item) or Expr
        self.exports = set()


class Assembler:
    def __init__(self, npage):
        self.npage = npage
        self.areas = {}           # name -> list of Item
        self.modules = []
        self.globals = {}         # name -> module defining it
        self.area_start = {}
        self.area_size = {}

    # ------------------------------------------------------------ reading

    def read(self, path):
        module = Module(path)
        self.modules.append(module)
        area = None
        with open(path, encoding="latin-1") as f:
            lines = f.read().split("\n")
        for number, raw in enumerate(lines, 1):
            where = "%s:%d" % (path, number)
            try:
                area = self._statement(module, area, strip_comment(raw), where)
            except AsmError as e:
                raise AsmError("%s: %s" % (where, e))
        for name in module.exports:
            if name in module.symbols:
                if name in self.globals:
                    raise AsmError("%s defined in %s and %s" % (name, self.globals[name].name, path))
                self.globals[name] = module

    def _statement(self, module, area, text, where):
        text = text.strip()
        while True:
            m = re.match(r"^([A-Za-z_.$][\w.$]*|\d+\$)\s*::?\s*(.*)$", text)
            if not m:
                break
            if area is None:
                raise AsmError("label outside an area")
            item = Item(module, where, "label", m.group(1))
            self._define(module, m.group(1), (area, item))
            if text[m.end(1):].lstrip().startswith("::"):
                module.exports.add(m.group(1))
            self.areas[area].append(item)
            text = m.group(2).strip()
        if not text:
            return area
        m = re.match(r"^([A-Za-z_.$][\w.$]*)\s*(?:=|\.equ\b)\s*(.+)$", text)
        if m:
            self._define(module, m.group(1), Expr(m.group(2)))
            return area
        word, rest = re.match(r"(\S+)\s*(.*)$", text).groups()
        word = word.lower() if word.startswith(".") else word.upper()
        rest = rest.strip()
        if word == ".area":
            name = rest.split()[0]
            self.areas.setdefault(name, [])
            return name
        if word in (".module", ".optsdcc", ".title", ".sbttl", ".list", ".nlist"):
            return area
        if word == ".globl":
            for name in rest.split(","):
                module.exports.add(name.strip())
            return area
        if area is None:
            raise AsmError("statement outside an area: " + text)
        items = self.areas[area]
        if word in (".db", ".byte", ".fcb"):
            items.append(Item(module, where, "data", (1, [Expr(x) for x in split_operands(rest)])))
        elif word in (".dw", ".word", ".fdb"):
            items.append(Item(module, where, "data", (2, [Expr(x) for x in split_operands(rest)])))
        elif word in (".ds", ".blkb", ".rmb"):
            items.append(Item(module, where, "space", Expr(rest)))
        elif word in (".ascii", ".str", ".asciz"):
            m = re.match(r'^"(.*)"$', rest)
            if not m:
                raise AsmError("bad string")
            data = m.group(1).encode("latin-1").decode("unicode_escape").encode("latin-1")
            if word == ".asciz":
                data += b"\0"
            items.append(Item(module, where, "bytes", data))
        elif word == ".org":
            items.append(Item(module, where, "org", Expr(rest)))
        elif word.startswith("."):
            raise AsmError("unknown directive " + word)
        else:
            if word not in TABLE:
                raise AsmError("unknown instruction " + word)
            operands = [parse_operand(x) for x in split_operands(rest)]
            items.append(Item(module, where, "insn", (word, operands)))
        return area

    def _define(self, module, name, value):
        if name in module.symbols:
            raise AsmError("symbol defined twice: " + name)
        module.symbols[name] = value

    # ------------------------------------------------------------ symbols

    def lookup(self, module, name, strict):
        if name.startswith("s_") and name[2:] in self.area_start:
            return self.area_start[name[2:]]
        if name.startswith("l_") and name[2:] in self.area_size:
            return self.area_size[name[2:]]
        owner = module if name in module.symbols else self.globals.get(name)
        if owner is None:
            if strict:
                raise AsmError("undefined symbol " + name)
            return None
        value = owner.symbols[name]
        if isinstance(value, Expr):
            return value.value(lambda n: self.lookup(owner, n, strict))
        area, item = value
        if item.address is None:
            if strict:
                raise AsmError("unplaced symbol " + name)
            return None
        return item.address

    # ------------------------------------------------------------ choosing

    def candidates(self, item):
        mnemonic, operands = item.payload
        found = []
        for code, patterns in TABLE[mnemonic]:
            if len(patterns) == len(operands) and all(
                    compatible(p, o) for p, o in zip(patterns, operands)):
                found.append((code, patterns))
        if not found:
            raise AsmError("%s: no form of %s takes these operands" % (item.line, mnemonic))
        return found

    def forms(self, item):
        """Every encoding of the instruction as (size, opcode, patterns).

        A conditional branch that only has a short form also gets an
        expansion: the inverted short branch over a long JMP.
        """
        forms = [(len(c) + sum(operand_size(p) for p in ps), c, ps)
                 for c, ps in self.candidates(item)]
        mnemonic = item.payload[0]
        if mnemonic in INVERSE and not any(p[-1] == LONG_BRANCH for _, _, p in forms):
            forms.append((len(forms[0][1]) + 1 + 3, "expand", (SHORT_BRANCH,)))
        return forms

    def choose(self, item, address, strict):
        """Pick the shortest form whose operands fit; return its size.

        Symbols not placed yet are assumed to fit, so layout starts short and
        only grows.
        """
        lookup = lambda n: self.lookup(item.module, n, strict)
        best = None
        for size, code, patterns in self.forms(item):
            if size < item.size:
                continue          # never shrink, so layout settles
            end = address + size
            if code == "expand":
                ok = True
            else:
                ok = all(fits(p, o, lookup, end, self.npage)
                         for p, o in zip(patterns, item.payload[1]))
            if ok and (best is None or size < best[0]):
                best = (size, code, patterns)
        if best is None:
            raise AsmError("%s: operand out of range in %s" % (item.line, item.payload[0]))
        item.choice = (best[1], best[2])
        return best[0]

    # ------------------------------------------------------------ layout

    def layout(self, spec, strict=False):
        address = 0
        changed = False
        for name, start, ram, align in spec:
            if start is not None:
                address = start
            address += -address % align
            self.area_start[name] = address
            begin = address
            for item in self.areas.get(name, []):
                item.address = address
                if item.kind == "label":
                    size = 0
                elif item.kind == "org":
                    target = item.payload.value(lambda n: self.lookup(item.module, n, True))
                    if target < address:
                        raise AsmError("%s: .org goes backwards" % item.line)
                    size = target - address
                elif item.kind == "space":
                    size = item.payload.value(lambda n: self.lookup(item.module, n, True))
                elif item.kind == "bytes":
                    size = len(item.payload)
                elif item.kind == "data":
                    size = item.payload[0] * len(item.payload[1])
                else:
                    size = self.choose(item, address, strict)
                if size != item.size:
                    changed = True
                    item.size = size
                address += size
            if self.area_size.get(name) != address - begin:
                changed = True
            self.area_size[name] = address - begin
        return changed

    def link(self, spec):
        for items in self.areas.values():
            for item in items:
                item.address = None
        known = {name for name, _, _, _ in spec}
        for name in self.areas:
            if name not in known and any(i.kind != "label" for i in self.areas[name]):
                raise AsmError("area %s is not in the layout" % name)
        for _ in range(50):
            if not self.layout(spec):
                break
        else:
            raise AsmError("layout did not settle")
        self.layout(spec, strict=True)

    # ------------------------------------------------------------ output

    def image(self, spec):
        image = bytearray()
        for name, _, ram, _ in spec:
            if ram:
                for item in self.areas.get(name, []):
                    if item.kind in ("insn", "data", "bytes"):
                        raise AsmError("%s: code or data in RAM area %s" % (item.line, name))
                continue
            for item in self.areas.get(name, []):
                data = self.encode(item)
                if not data:
                    continue
                end = item.address + len(data)
                if len(image) < end:
                    image.extend(b"\xFF" * (end - len(image)))
                image[item.address:end] = data
        return image

    def encode(self, item):
        lookup = lambda n: self.lookup(item.module, n, True)
        if item.kind in ("label", "space", "org"):
            if item.kind == "org" and item.size:
                return b"\xFF" * item.size
            return b""
        if item.kind == "bytes":
            return item.payload
        if item.kind == "data":
            width, values = item.payload
            out = bytearray()
            for e in values:
                v = e.value(lookup)
                if not -(1 << (8 * width - 1)) <= v < (1 << (8 * width)):
                    raise AsmError("%s: value %d does not fit" % (item.line, v))
                out += (v & ((1 << (8 * width)) - 1)).to_bytes(width, "little")
            return bytes(out)
        code, patterns = item.choice
        end = item.address + item.size
        if code == "expand":
            # Inverted short branch over "JMP target"; displacements count
            # from the last byte of the instruction, so 4 skips the JMP.
            mnemonic, operands = item.payload
            skip = [c for c, ps in TABLE[INVERSE[mnemonic]] if ps == (SHORT_BRANCH,)][0]
            jump = [c for c, ps in TABLE["JMP"] if ps == (LONG_BRANCH,)][0]
            target = operands[0][1].value(lookup) - end + 1
            out = bytearray(skip) + bytes([4]) + bytearray(jump) + (target & 0xFFFF).to_bytes(2, "little")
            if not -32768 <= target <= 32767 and not 0 <= target + end - 1 <= 0xFFFF:
                raise AsmError("%s: branch out of range" % item.line)
            return bytes(out)
        out = bytearray(code)
        for p, o in zip(patterns, item.payload[1]):
            out += operand_bytes(p, o, lookup, end, self.npage)
        if len(out) != item.size:
            raise AsmError("%s: size changed while encoding" % item.line)
        return bytes(out)

    def symbol_map(self):
        rows = []
        for module in self.modules:
            for name, value in module.symbols.items():
                v = self.lookup(module, name, False)
                if v is not None and not isinstance(value, Expr):
                    rows.append((v, name, "" if name in module.exports else module.name))
        for name in self.area_start:
            rows.append((self.area_start[name], "s_" + name, ""))
            rows.append((self.area_size[name], "l_" + name, ""))
        rows.sort()
        return "\n".join("%06X %s%s" % (v, n, "  ; " + m if m else "") for v, n, m in rows) + "\n"


# ------------------------------------------------------------ operand rules

def operand_size(pattern):
    if "#nnnn" in pattern or "#ssss" in pattern:
        return 2
    if "#nn" in pattern or "#ss" in pattern:
        return 1
    return 0


def compatible(pattern, operand):
    kind = operand[0]
    if kind == "reg":
        return pattern == operand[1]
    if kind == "imm":
        return pattern in ("#nn", "#nnnn")
    if kind == "expr":
        return pattern in (SHORT_BRANCH, LONG_BRANCH)
    base, offset = operand[1], operand[2]
    if base == "ABS":
        return pattern in ("[#nnnn]", "[N+#nn]")
    if offset is None:
        return pattern == "[%s]" % base
    if offset == "L":
        return pattern == "[%s+L]" % base
    return pattern in ("[%s+#ss]" % base, "[%s+#nn]" % base)


def fits(pattern, operand, lookup, end, npage):
    expr = operand[1] if operand[0] in ("imm", "expr") else (
        operand[2] if operand[0] == "mem" and isinstance(operand[2], Expr) else None)
    if expr is None:
        return True
    v = expr.value(lookup)
    if v is None:
        return True
    if pattern == SHORT_BRANCH:
        return -128 <= v - end + 1 <= 127
    if pattern == LONG_BRANCH:
        return -32768 <= v - end + 1 <= 32767 or 0 <= v <= 0xFFFF
    if pattern == "[N+#nn]" and operand[1] == "ABS":
        return npage is not None and (v >> 8) == npage
    if pattern in ("[N+#nn]",):
        return 0 <= v <= 255
    if pattern.endswith("#ss]"):
        return -128 <= v <= 127
    if pattern == "#nn":
        return -128 <= v <= 255
    if pattern in ("#nnnn", "[#nnnn]"):
        return -32768 <= v <= 0xFFFF
    return True


def operand_bytes(pattern, operand, lookup, end, npage):
    size = operand_size(pattern)
    if size == 0:
        return b""
    expr = operand[1] if operand[0] in ("imm", "expr") else operand[2]
    v = expr.value(lookup)
    if pattern in (SHORT_BRANCH, LONG_BRANCH):
        v = v - end + 1
    if not fits(pattern, operand, lookup, end, npage):
        raise AsmError("operand out of range (%s = %d)" % (expr.text, v))
    return (v & ((1 << (8 * size)) - 1)).to_bytes(size, "little")


def strip_comment(line):
    out, quoted = "", False
    for ch in line:
        if ch == '"':
            quoted = not quoted
        if ch == ";" and not quoted:
            break
        out += ch
    return out


def scan_symbols(path):
    """(globals defined, names used) of a source file, from its text."""
    defined, exported, used = set(), set(), set()
    with open(path, encoding="latin-1") as f:
        for raw in f:
            text = strip_comment(raw).strip()
            m = re.match(r"^([A-Za-z_.$][\w.$]*)\s*(::?)\s*(.*)$", text)
            if m:
                defined.add(m.group(1))
                if m.group(2) == "::":
                    exported.add(m.group(1))
                text = m.group(3)
            if text.lower().startswith(".globl"):
                exported.update(n.strip() for n in text[6:].split(","))
                continue
            if text.startswith(".area") or text.startswith(".module"):
                continue
            used.update(re.findall(r"[A-Za-z_.$][\w.$]*", text.split(None, 1)[1] if " " in text or "\t" in text else ""))
    return exported & defined, used - defined


def select_libraries(sources, libraries):
    """The library files the program needs, in the order given."""
    defined, needed = set(), set()
    for path in sources:
        d, u = scan_symbols(path)
        defined |= d
        needed |= u
    scanned = {path: scan_symbols(path) for path in libraries}
    chosen = []
    changed = True
    while changed:
        changed = False
        for path in libraries:
            d, u = scanned[path]
            if path not in chosen and d & (needed - defined):
                chosen.append(path)
                defined |= d
                needed |= u
                changed = True
    return [path for path in libraries if path in chosen]


def parse_layout(text):
    spec = []
    for part in text.split(","):
        part = part.strip()
        name, _, start = part.partition("@")
        name, _, align = name.partition("%")
        ram = name.startswith("(")
        name = name.strip("()")
        spec.append((name, int(start, 0) if start else None, ram, int(align, 0) if align else 1))
    return spec


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("-o", "--output", required=True)
    parser.add_argument("-m", "--map")
    parser.add_argument("--layout", required=True)
    parser.add_argument("--npage", type=lambda s: int(s, 0),
                        help="page of the N register, for [N+nn] short addressing")
    parser.add_argument("--pad", type=lambda s: int(s, 0), default=0x10000,
                        help="pad the image to a multiple of this size")
    parser.add_argument("-l", "--library", action="append", default=[],
                        help="a file assembled only if the program needs it")
    parser.add_argument("sources", nargs="+")
    args = parser.parse_args()
    spec = parse_layout(args.layout)
    asm = Assembler(args.npage)
    try:
        for path in args.sources + select_libraries(args.sources, args.library):
            asm.read(path)
        asm.link(spec)
        image = asm.image(spec)
    except AsmError as e:
        sys.exit("s1c88asm: %s" % e)
    if args.pad:
        image.extend(b"\xFF" * (-len(image) % args.pad))
    with open(args.output, "wb") as f:
        f.write(image)
    if args.map:
        with open(args.map, "w") as f:
            f.write(asm.symbol_map())


if __name__ == "__main__":
    main()
