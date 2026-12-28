#!/usr/bin/env python
"""Rewrite one C file as plain C89, for the Neo Geo Pocket's compiler.

Usage: plainC.py CLANG input.c output.c [clang options]

That compiler does not know bool, float, inline, local static structs or named
initialisers. It works out constants and sums of small types in 8 bits, where C
says 16. So the file is preprocessed with clang, constants are worked out here,
every change of type is written as a cast, and the rest is said in simpler words.
"""
import copy
import subprocess
import sys

from pycparser import c_ast, c_generator, c_parser

SIZES = {"unsigned char": (8, False), "char": (8, True), "signed char": (8, True),
         "short": (16, True), "unsigned short": (16, False), "int": (16, True), "unsigned int": (16, False),
         "unsigned": (16, False), "long": (32, True), "unsigned long": (32, False), "float": (0, True)}


def wrap(value, kind):
    bits, signed = SIZES[kind]
    if not bits:
        return float(value)
    value = int(value) & ((1 << bits) - 1)
    return value - (1 << bits) if signed and value >> (bits - 1) else value


def promoted(kind):
    if kind is None:
        return None
    return "int" if SIZES[kind][0] == 8 or kind == "short" else kind


def common_kind(a, b):
    for kind in ("float", "unsigned long", "long", "unsigned int", "unsigned"):
        if kind in (a, b):
            return "unsigned int" if kind == "unsigned" else kind
    return "int"


class Plain:
    def __init__(self, tree):
        self.typedefs = {}
        self.enum = {}
        self.types = {}  # of variables and functions
        self.aliases = {}  # typedefs
        self.structs = {}
        self.hoisted = []
        self.before = []  # goes in front of the current statement
        self.new_locals = []
        self.counter = 0
        self.long_calls = {}  # see long_call()
        self.tree = tree

    # ------------------------------------------------------------ constants

    def basic_kind(self, node):
        """The basic type that a cast or declaration names, or None."""
        while isinstance(node, (c_ast.Typename, c_ast.TypeDecl, c_ast.Decl)):
            node = node.type
        if isinstance(node, c_ast.Enum):
            return "unsigned char"
        if not isinstance(node, c_ast.IdentifierType):
            return None
        name = " ".join(node.names)
        name = self.typedefs.get(name, name)
        return name if name in SIZES else None

    def constant(self, node):
        """(value, type) of a constant expression, or None."""
        if isinstance(node, c_ast.Constant):
            text = node.value
            if node.type == "char":
                return (ord(eval(text)), "int")
            if "float" in node.type or "double" in node.type:
                return (float(text.rstrip("fFlL")), "float")
            if node.type == "string":
                return None
            digits = text.rstrip("uUlL")
            suffix = text[len(digits):].lower()
            value = int(digits, 8) if digits[0] == "0" and digits.isdigit() else int(digits, 0)
            kind = "unsigned long" if "u" in suffix and "l" in suffix else "long" if "l" in suffix else \
                "unsigned int" if "u" in suffix else "int"
            is_hex = not digits.isdigit()
            if kind == "int" and value > 0x7FFF:
                kind = "unsigned int" if is_hex and value <= 0xFFFF else "long"
            if kind == "unsigned int" and value > 0xFFFF:
                kind = "unsigned long"
            return (value, kind)
        if isinstance(node, c_ast.ID):
            return (self.enum[node.name], "int") if node.name in self.enum else None
        if isinstance(node, c_ast.Cast):
            kind = self.basic_kind(node.to_type)
            inner = self.constant(node.expr)
            return (wrap(inner[0], kind), kind) if kind and inner else None
        if isinstance(node, c_ast.UnaryOp) and node.op in "+-~!":
            inner = self.constant(node.expr)
            if not inner:
                return None
            value, kind = inner[0], promoted(inner[1])
            if node.op == "!":
                return (int(not value), "int")
            return (wrap({"+": value, "-": -value, "~": ~int(value)}[node.op], kind), kind)
        if isinstance(node, c_ast.TernaryOp):
            condition = self.constant(node.cond)
            return self.constant(node.iftrue if condition[0] else node.iffalse) if condition else None
        if isinstance(node, c_ast.BinaryOp):
            left, right = self.constant(node.left), self.constant(node.right)
            if not left or not right:
                return None
            return self.calculate(node.op, left, right)
        return None

    @staticmethod
    def calculate(op, left, right):
        if op in ("<<", ">>"):
            kind = promoted(left[1])
            return (wrap(left[0] << right[0] if op == "<<" else left[0] >> right[0], kind), kind)
        kind = common_kind(promoted(left[1]), promoted(right[1]))
        a, b = wrap(left[0], kind), wrap(right[0], kind)
        compare = {"==": a == b, "!=": a != b, "<": a < b, ">": a > b, "<=": a <= b, ">=": a >= b,
                   "&&": bool(a and b), "||": bool(a or b)}
        if op in compare:
            return (int(compare[op]), "int")
        if op in "/%":
            quotient = a / b if kind == "float" else int(abs(a) // abs(b)) * (1 if (a < 0) == (b < 0) else -1)
            return (wrap(quotient if op == "/" else a - quotient * b, kind), kind)
        value = {"+": lambda: a + b, "-": lambda: a - b, "*": lambda: a * b,
                 "&": lambda: a & b, "|": lambda: a | b, "^": lambda: a ^ b}[op]()
        return (wrap(value, kind), kind)

    @staticmethod
    def literal(value, kind):
        suffix = {"unsigned int": "u", "long": "L", "unsigned long": "UL"}.get(kind, "")
        if SIZES[kind][0] == 8 or kind == "unsigned short":
            suffix = ""
        node = c_ast.Constant("int", str(abs(value)) + suffix)
        return c_ast.UnaryOp("-", node) if value < 0 else node

    # ------------------------------------------------------------ expressions

    def is_boolean(self, node):
        if isinstance(node, c_ast.BinaryOp):
            return node.op in ("==", "!=", "<", ">", "<=", ">=", "&&", "||")
        if isinstance(node, c_ast.UnaryOp):
            return node.op == "!"
        if isinstance(node, c_ast.Constant):
            return node.value in ("0", "1", "0u", "1u")
        if isinstance(node, c_ast.TernaryOp):
            return self.is_boolean(node.iftrue) and self.is_boolean(node.iffalse)
        return self.is_bool(self.type_of(node))

    # ------------------------------------------------------------ types

    @staticmethod
    def is_bool(kind):
        return isinstance(kind, c_ast.IdentifierType) and kind.names == ["bool"]

    def kind_of(self, node):
        """The basic type of an expression, or None for a pointer or a struct."""
        found = self.constant(node)
        if found:
            return found[1]
        if isinstance(node, c_ast.BinaryOp):
            if node.op in ("==", "!=", "<", ">", "<=", ">=", "&&", "||"):
                return "int"
            left, right = self.kind_of(node.left), self.kind_of(node.right)
            if node.op in ("<<", ">>"):
                return promoted(left)
            return common_kind(promoted(left), promoted(right)) if left and right else None
        if isinstance(node, c_ast.UnaryOp) and node.op in ("-", "~", "+", "!"):
            return promoted(self.kind_of(node.expr))
        if isinstance(node, c_ast.UnaryOp) and node.op not in ("*", "&", "sizeof"):  # ++ and --
            return self.kind_of(node.expr)
        if isinstance(node, c_ast.Assignment):
            return self.kind_of(node.lvalue)
        if isinstance(node, c_ast.TernaryOp):
            left, right = self.kind_of(node.iftrue), self.kind_of(node.iffalse)
            return common_kind(promoted(left), promoted(right)) if left and right else None
        kind = self.type_of(node)
        return "unsigned char" if self.is_bool(kind) else self.basic_kind(kind)

    def is_long(self, node):
        return SIZES.get(self.kind_of(node), (0,))[0] == 32

    def is_small(self, node):
        return not self.constant(node) and SIZES.get(self.kind_of(node), (0,))[0] == 8

    def bits(self, node):
        return SIZES.get(self.kind_of(node), (0,))[0]

    @staticmethod
    def widened(node, kind="int"):
        name = c_ast.TypeDecl(None, [], None, c_ast.IdentifierType(kind.split()))
        return c_ast.Cast(c_ast.Typename(None, [], None, name), node)

    def compares_as_it_is(self, node):
        """Two small values of the same type, or one and a constant that fits it."""
        for small, other in ((node.left, node.right), (node.right, node.left)):
            if self.is_small(small):
                kind, found = self.kind_of(small), self.constant(other)
                if self.kind_of(other) == kind or (found and wrap(found[0], kind) == found[0]):
                    return True
        return False

    def widen(self, node):
        """Write out the conversions from 8 bits to more that C makes by itself."""
        if isinstance(node, c_ast.BinaryOp) and node.op not in ("&&", "||"):
            compares = node.op in ("==", "!=", "<", ">", "<=", ">=")
            if compares and self.compares_as_it_is(node):
                return
            for side in ("left", "right"):
                if self.is_small(getattr(node, side)):
                    setattr(node, side, self.widened(getattr(node, side)))
        elif isinstance(node, c_ast.UnaryOp) and node.op in ("-", "~") and self.is_small(node.expr):
            node.expr = self.widened(node.expr)
        elif isinstance(node, c_ast.Assignment) and not self.constant(node.rvalue):
            if self.bits(node.lvalue) > self.bits(node.rvalue) > 0:
                node.rvalue = self.widened(node.rvalue, self.kind_of(node.lvalue))

    def resolved(self, kind):
        """Look through declarations and typedefs, but stop at bool."""
        while True:
            if isinstance(kind, (c_ast.TypeDecl, c_ast.Decl, c_ast.Typename)):
                kind = kind.type
            elif isinstance(kind, c_ast.IdentifierType) and not self.is_bool(kind) and kind.names[0] in self.aliases:
                kind = self.aliases[kind.names[0]]
            else:
                return kind

    def type_of(self, node):
        """The type of a variable, field, element or function result, or None."""
        kind = None
        if isinstance(node, c_ast.ID):
            kind = self.types.get(node.name)
        elif isinstance(node, c_ast.Cast):
            kind = node.to_type
        elif isinstance(node, (c_ast.ArrayRef, c_ast.FuncCall)):
            kind = getattr(self.type_of(node.name), "type", None)
        elif isinstance(node, c_ast.UnaryOp) and node.op == "*":
            kind = getattr(self.type_of(node.expr), "type", None)
        elif isinstance(node, c_ast.UnaryOp) and node.op == "&":
            kind = c_ast.PtrDecl([], self.type_of(node.expr))
        elif isinstance(node, c_ast.StructRef):
            owner = self.type_of(node.name)
            if node.type == "->":
                owner = self.resolved(owner.type)
            fields = owner.decls or self.structs[owner.name].decls
            kind = next(f.type for f in fields if f.name == node.field.name)
        return self.resolved(kind)

    def to_boolean(self, node):
        return node if self.is_boolean(node) else c_ast.BinaryOp("!=", node, c_ast.Constant("int", "0"))

    def expression(self, node):
        """Work out what is constant, and store only 0 or 1 in a bool."""
        if node is None:
            return None
        found = self.constant(node)
        if found and found[1] != "float":
            return self.literal(*found)
        for name, child in node.children():
            if isinstance(child, (c_ast.Typename, c_ast.TypeDecl)):
                continue
            new = self.expression(child)
            if "[" in name:
                field, index = name[:-1].split("[")
                getattr(node, field)[int(index)] = new
            else:
                setattr(node, name, new)
        if isinstance(node, c_ast.Assignment) and node.op == "=" and self.is_bool(self.type_of(node.lvalue)):
            node.rvalue = self.to_boolean(node.rvalue)
        self.widen(node)
        if isinstance(node, c_ast.BinaryOp) and node.op in ("+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"):
            # The compiler crashes on p->x / 5, and for a long p->x it works out p->x + 1 as p->x + p->x.
            for side in ("left", "right"):
                field = getattr(node, side)
                if isinstance(field, c_ast.StructRef) and (node.op in "/%" or self.is_long(field)):
                    setattr(node, side, self.temporary(self.type_of(field), field))
            if node.op in "*/%" and self.is_long(node):
                return self.long_call(node)
        # These two would lose a pointer while it works out the index or the next argument.
        if isinstance(node, c_ast.Assignment) and isinstance(node.lvalue, c_ast.ArrayRef) \
                and isinstance(node.rvalue, c_ast.UnaryOp) and node.rvalue.op == "&":
            node.rvalue = self.temporary(self.type_of(node.rvalue), node.rvalue)
        if isinstance(node, c_ast.FuncCall) and node.args:
            node.args.exprs = [self.temporary(self.type_of(value), value)
                               if isinstance(value, c_ast.StructRef) and self.is_long(value) else value
                               for value in node.args.exprs]
        assert not (isinstance(node, c_ast.Assignment) and node.op in ("*=", "/=", "%=") and self.is_long(node.lvalue))
        return node

    def long_call(self, node):
        """Multiply or divide with a function of src/port/ngp_start.c.

        The compiler's own way overwrites a register it still uses.
        """
        kind = self.kind_of(node)
        name = {"*": "Times", "/": "Divide", "%": "Remainder"}[node.op]
        name = ("unsigned" if kind == "unsigned long" else "long") + name
        self.long_calls[name] = kind
        values = [side if self.bits(side) == 32 and not self.constant(side) else self.widened(side, kind)
                  for side in (node.left, node.right)]
        self.types[name] = c_ast.FuncDecl(None, c_ast.TypeDecl(name, [], None, c_ast.IdentifierType(kind.split())))
        return c_ast.FuncCall(c_ast.ID(name), c_ast.ExprList(values))

    def temporary(self, kind, value):
        """Work a value out before the statement it is in."""
        self.counter += 1
        name = f"value_{self.counter}"
        self.types[name] = kind
        declared = c_ast.TypeDecl(name, [], None, kind)
        self.new_locals.append(c_ast.Decl(name, [], [], [], [], declared, None, None))
        self.before.append(c_ast.Assignment("=", c_ast.ID(name), value))
        return c_ast.ID(name)

    def switch(self, node, names):
        """The same choice as a chain of ifs, or None when a case runs on into the next."""
        cases, values = [], []
        for item in node.stmt.block_items:
            while True:  # case 1: case 2: ... is a case inside a case
                values.append(None if isinstance(item, c_ast.Default) else item.expr)
                if len(item.stmts) == 1 and isinstance(item.stmts[0], (c_ast.Case, c_ast.Default)):
                    item = item.stmts[0]
                else:
                    break
            if not item.stmts:
                continue
            body = item.stmts
            if len(body) == 1 and isinstance(body[0], c_ast.Compound):
                body = body[0].block_items
            cases.append((values, body))
            values = []
        for index, (_, body) in enumerate(cases):
            if isinstance(body[-1], c_ast.Break):
                body.pop()
            elif not isinstance(body[-1], c_ast.Return) and index != len(cases) - 1:
                return None
        if any(Breaks().inside(s) for _, body in cases for s in body):
            return None
        kind = self.type_of(node.cond)
        chosen = self.temporary(kind if isinstance(kind, c_ast.IdentifierType) else c_ast.IdentifierType(["int"]),
                                self.expression(node.cond))
        chain = None
        for values, body in sorted(cases, key=lambda c: None not in c[0]):
            body = self.block(c_ast.Compound(body), names)
            if None in values:
                chain = body
                continue
            test = None
            for value in values:
                equal = c_ast.BinaryOp("==", chosen, self.expression(value))
                test = c_ast.BinaryOp("||", test, equal) if test else equal
            chain = c_ast.If(test, body, chain)
        return chain

    def initialiser(self, node, kind):
        if isinstance(node, c_ast.InitList):
            values = []
            for item in node.exprs or []:
                if isinstance(item, c_ast.NamedInitializer):
                    place = self.constant(item.name[0])[0]
                    values += [c_ast.Constant("int", "0")] * (place + 1 - len(values))
                    values[place] = self.initialiser(item.expr, None)
                else:
                    values.append(self.initialiser(item, None))
            return c_ast.InitList(values)
        return self.expression(node)

    # ------------------------------------------------------------ declarations

    def collect(self, node):
        """Enum values, and the types of everything outside functions."""
        if isinstance(node, c_ast.Enum) and node.values:
            value = -1
            for item in node.values.enumerators:
                value = self.constant(item.value)[0] if item.value else value + 1
                self.enum[item.name] = value
        if isinstance(node, (c_ast.Struct, c_ast.Union)) and node.name and node.decls:
            self.structs[node.name] = node
        for _, child in node.children():
            if not isinstance(node, c_ast.FuncDef) or child is node.decl:
                self.collect(child)
        if isinstance(node, c_ast.Typedef):
            self.aliases[node.name] = node.type
            kind = self.basic_kind(node.type)
            if kind:
                self.typedefs[node.name] = kind
        if isinstance(node, c_ast.Decl) and node.name:
            self.types[node.name] = node.type

    def simple_types(self, node):
        """An enum is a byte. Array sizes are numbers."""
        for name, child in node.children():
            if isinstance(child, c_ast.Enum):
                setattr(node, name, c_ast.IdentifierType(["unsigned", "char"]))
            else:
                self.simple_types(child)
        if isinstance(node, c_ast.ArrayDecl) and node.dim is not None:
            node.dim = self.expression(node.dim)
        if isinstance(node, c_ast.Decl):
            node.funcspec = []
            node.align = []

    def statement(self, node, names):
        """One statement as a list of simpler ones. `names` renames hoisted local statics."""
        outer, self.before = self.before, []
        items = self.plain_statement(node, names)
        items, self.before = self.before + items, outer
        return items

    def plain_statement(self, node, names):
        if node is None:
            return []
        if isinstance(node, c_ast.Compound):
            return [self.block(node, names)]
        if isinstance(node, c_ast.If):
            node.cond = self.expression(node.cond)
            node.iftrue = self.body(node.iftrue, names)
            if isinstance(node.iffalse, c_ast.If):  # not a block: the compiler allows only 19 inside each other
                chain = self.statement(node.iffalse, names)
                node.iffalse = chain[0] if len(chain) == 1 else c_ast.Compound(chain)
            elif node.iffalse:
                node.iffalse = self.body(node.iffalse, names)
        elif isinstance(node, (c_ast.While, c_ast.DoWhile)):
            node.cond = self.expression(node.cond)
            assert not self.before, "a loop's condition has to be worked out every time"
            node.stmt = self.body(node.stmt, names)
        elif isinstance(node, c_ast.For):
            node.cond, node.next = self.expression(node.cond), self.expression(node.next)
            assert not self.before, "a loop's condition has to be worked out every time"
            node.stmt = self.body(node.stmt, names)
            if isinstance(node.init, c_ast.DeclList):
                items, node.init = node.init.decls + [node], None
                return [self.block(c_ast.Compound(items), names, done=node)]
            node.init = self.expression(node.init)
        elif isinstance(node, c_ast.Switch):
            chain = self.switch(node, names)
            if chain:
                return [chain]
            node.cond = self.expression(node.cond)
            node.stmt = self.body(node.stmt, names)
        elif isinstance(node, (c_ast.Case, c_ast.Default)):
            if isinstance(node, c_ast.Case):
                node.expr = self.expression(node.expr)
            node.stmts = [self.block(c_ast.Compound(node.stmts), names)] if node.stmts else []
        elif isinstance(node, c_ast.Return):
            node.expr = self.expression(node.expr)
            if self.returns_bool and node.expr is not None:
                node.expr = self.to_boolean(node.expr)
            elif node.expr is not None and not self.constant(node.expr):
                if SIZES.get(self.returns, (0,))[0] > self.bits(node.expr) > 0:
                    node.expr = self.widened(node.expr, self.returns)
        elif not isinstance(node, (c_ast.Break, c_ast.Continue, c_ast.EmptyStatement)):
            node = self.expression(node)
        return [node]

    def body(self, node, names):
        return self.block(node if isinstance(node, c_ast.Compound) else c_ast.Compound([node]), names)

    def block(self, node, names, done=None):
        declared, rest, statics = [], [], []
        outer, self.new_locals = self.new_locals, declared
        names = dict(names)
        for item in node.block_items or []:
            if item is done:
                rest.append(item)
            elif not isinstance(item, c_ast.Decl):
                rest += self.statement(item, names)
            elif "static" in item.storage:
                self.types[item.name] = item.type
                statics.append(item)
            else:
                self.types[item.name] = item.type
                self.simple_types(item)
                item.quals = []
                if item.init is not None and not isinstance(item.init, c_ast.InitList) \
                        and not isinstance(item.type, c_ast.ArrayDecl):
                    if isinstance(item.type, c_ast.TypeDecl):
                        item.type.quals = []
                    value = c_ast.Assignment("=", c_ast.ID(item.name), item.init)
                    rest += self.statement(value, names)
                    item.init = None
                elif item.init is not None:
                    item.init = self.initialiser(item.init, None)
                declared.append(item)
        self.new_locals = outer
        moved = {item.name: self.hoist(item) for item in statics + declared if item.init is None or item in statics}
        kept = [item for item in declared if item.name not in moved.values()]
        code = c_ast.Compound(kept + rest)
        self.rename(code, moved)
        return code

    def hoist(self, item):
        """Make a local variable a static one of the file, and return its new name.

        The compiler sometimes overwrites a register that still holds a variable,
        so none are left to be kept in registers. No function here calls itself,
        and the interrupt shares none with the rest of the game.
        """
        self.counter += 1
        new = f"{self.function}_{item.name}_{self.counter}"
        self.types[item.name] = self.types[new] = item.type
        kind = item.type
        while not isinstance(kind, c_ast.TypeDecl):
            kind = kind.type
        kind.declname = new
        item.name = new
        item.storage = ["static"]
        self.simple_types(item)
        if item.init is not None:
            item.init = self.initialiser(item.init, None)
        self.hoisted.append(item)
        return new

    def hoist_parameters(self, function):
        """Begin by copying the parameters to variables that are not in registers either."""
        moved, copies = {}, []
        parameters = function.decl.type.args.params if function.decl.type.args else []
        for item in parameters:
            if isinstance(item, c_ast.Decl):  # not (void)
                kind = copy.deepcopy(item.type)
                if isinstance(kind, c_ast.ArrayDecl):
                    kind = c_ast.PtrDecl([], kind.type)
                name = item.name
                moved[name] = self.hoist(c_ast.Decl(name, [], [], [], [], kind, None, None))
                copies.append(c_ast.Assignment("=", c_ast.ID(moved[name]), c_ast.ID(name)))
        self.rename(function.body, moved)
        function.body.block_items = copies + (function.body.block_items or [])

    def rename(self, node, names):
        if isinstance(node, c_ast.ID) and node.name in names:
            node.name = names[node.name]
        for name, child in node.children():
            if isinstance(node, c_ast.StructRef) and name == "field":
                continue
            self.rename(child, names)

    # ------------------------------------------------------------ the file

    def convert(self):
        self.collect(self.tree)
        out = []
        used = Names()
        for item in self.tree.ext:
            used.visit(item)
        for item in self.tree.ext:
            if isinstance(item, c_ast.FuncDef):
                if "static" in item.decl.storage and item.decl.name not in used.found:
                    continue
                self.function, self.hoisted = item.decl.name, []
                returned = self.resolved(item.decl.type.type)
                self.returns_bool = self.is_bool(returned)
                self.returns = self.basic_kind(returned)
                for parameter in item.decl.type.args.params if item.decl.type.args else []:
                    if isinstance(parameter, c_ast.Decl):
                        self.types[parameter.name] = parameter.type
                self.simple_types(item.decl)
                item.body = self.block(item.body, {})
                self.hoist_parameters(item)
                out += self.hoisted + [item]
                continue
            if isinstance(item, c_ast.Decl):
                if isinstance(item.type, c_ast.Enum):
                    continue
                if item.init is not None:
                    item.init = self.initialiser(item.init, None)
            self.simple_types(item)
            out.append(item)
        return c_ast.FileAST(out)


class Breaks(c_ast.NodeVisitor):
    """Is there a break that belongs to the switch around this statement?"""

    def inside(self, node):
        self.found = False
        self.visit(node)
        return self.found

    def visit_Break(self, node):
        self.found = True

    def visit_For(self, node):
        pass

    visit_While = visit_DoWhile = visit_Switch = visit_For


class Names(c_ast.NodeVisitor):
    def __init__(self):
        self.found = set()

    def visit_ID(self, node):
        self.found.add(node.name)


def main():
    clang, source, output, *options = sys.argv[1:]
    text = subprocess.run([clang, "-E", "-P", "-nostdinc", "-D__attribute__(x)=", *options, source],
                          check=True, capture_output=True, text=True).stdout
    plain = Plain(c_parser.CParser().parse(text, source))
    tree = plain.convert()
    with open(output, "w", newline="\n") as f:
        for name, kind in plain.long_calls.items():
            f.write(f"extern {kind} {name}({kind} a, {kind} b);\n")
        f.write(c_generator.CGenerator().visit(tree))


if __name__ == "__main__":
    main()
