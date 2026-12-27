"""A NewtonScript compiler for application source files.

Purpose
    Source(text, directory).value("name") gives the object a definition of
    the file makes, its functions compiled to the Newton's byte codes (as
    published in Apple's "Newton Formats"), for objects.pack().
The source file
    `name := expression;` definitions, in any order; each may use the others
    by name.  An expression is made of numbers (with + and -), "strings",
    'symbols, nil, true, [arrays] ([class: ...] for one of another class),
    {frames}, @names (the system's prototypes, MAGIC below), the constants in
    CONSTANTS, `func(...) ...`, and
        binary('class, "file")           the file's bytes
        bitmap('class, "file.png")       a black and white picture
        brief("text")                    text at a byte a character, for ExtractCString
    Files are found beside the source.  // and /* */ comments.  In a string:
    \\" \\\\ \\n \\t and \\uXXXX, four hexadecimal digits.
In a function
    local, :=, if, while, for, foreach, begin, return, func (closures too),
    try ... onexception, call ... with, messages (:, :?, inherited), paths,
    [] {} and the operators; brief("text") is the text itself, kept at a byte
    a character and made a string when it is asked for.  What is not here (loop, repeat, break, exists,
    characters, reals) stops the build with the line's number.
"""
import os, re, struct, zlib

from .objects import Array, Binary, Magic, Symbol, Word

# the system's objects and constants the source names, from the Newton
# Programmer's Guide's interface files; add to them as they are needed
MAGIC = {"defRotateFunc": 588, "fontSystem10": 87, "fontSystem10Bold": 88, "protoApp": 157, "protoCheckbox": 164,
         "protoFloatNGo": 180, "protoFrameFormat": 52, "protoInfoButton": 478, "protoLabelInputLine": 189,
         "protoLabelPicker": 190, "protoPrefsRollItem": 385, "protoRoutingSlip": 209, "protoStaticText": 218, "protoStatus": 219,
         "protoTextButton": 226, "protoTitle": 229, "protoUpDownScroller": 656, "routeDuplicateIcon": 292}
CONSTANTS = {"vVisible": 1, "vReadOnly": 2, "vClickable": 512, "vStrokesAllowed": 1024, "vGesturesAllowed": 2048,
             "vNumbersAllowed": 8192, "vjRightH": 1, "vjCenterH": 2, "vjFullH": 3, "vjCenterV": 4,
             "vjBottomV": 8, "vjFullV": 12, "vjParentCenterH": 16, "vjParentRightH": 32, "vjParentFullH": 48,
             "vjParentCenterV": 64, "vjParentBottomV": 128, "vjParentFullV": 192, "vjSiblingRightH": 512,
             "vjSiblingLeftH": 2048, "vApplication": 4, "vClipping": 32, "vFloating": 64,
             "oneLineOnly": 0x800000, "kNotifyAlert": 3}

TOKEN = re.compile(r"""
    (?P<space>\s+|//[^\n]*|/\*.*?\*/) | (?P<number>0[xX][0-9a-fA-F]+|\d+)(?![\w.]) |
    (?P<string>"(?:[^"\\\n]|\\.)*") | (?P<bar>\|[^|\n]+\|) | (?P<name>[A-Za-z_]\w*) |
    (?P<op>:=|:\?|<=|>=|<>|&&|[-+*/&=<>()\[\]{},;:.'@])""", re.X | re.S)
KEYWORDS = set("""and begin break by call constant do deeply div else end exists for foreach func global if in inherited
                  local loop mod native nil not onexception or repeat return self then to true try until while with""".split())
COMPARE = {"=": 4, "<>": 6, "<": 10, ">": 11, ">=": 12, "<=": 13}
FAST = {"length": (18, 1), "clone": (19, 1), "setclass": (20, 2), "addarrayslot": (21, 2), "stringer": (22, 1),
        "classof": (24, 1), "band": (14, 2), "bor": (15, 2), "bnot": (16, 1)}


class ScriptError(Exception):
    pass


def unquote(s):
    def one(m):
        c = m.group(1)
        if c[0] == "u":
            return chr(int(c[1:], 16))
        if c not in ESCAPES:
            raise ScriptError("unknown escape \\%s in %s" % (c, s))
        return ESCAPES[c]
    return re.sub(r"\\(u[0-9a-fA-F]{4}|.)", one, s[1:-1])


ESCAPES = {"n": "\r", "t": "\t", '"': '"', "\\": "\\"}      # (the Newton's line break is a return)


class Parser:
    """Source text to trees: tuples, the first item saying what each is."""
    def __init__(self, text):
        self.text, self.tokens, self.i, at = text, [], 0, 0
        while at < len(text):
            m = TOKEN.match(text, at)
            if not m:
                raise ScriptError("line %d: cannot read %r" % (self.line(at), text[at:at + 12]))
            if m.lastgroup != "space":
                kind, s = m.lastgroup, m.group()
                if kind == "name" and s.lower() in KEYWORDS:
                    kind, s = "key", s.lower()
                elif kind == "bar":
                    kind, s = "name", s[1:-1]
                self.tokens.append((kind, s, at))
            at = m.end()
        self.tokens.append(("end of file", "", at))

    def line(self, at):
        return self.text.count("\n", 0, at) + 1

    def fail(self, why):
        kind, s, at = self.tokens[self.i]
        raise ScriptError("line %d: %s, at %s" % (self.line(at), why, repr(s) if s else kind))

    def next_is(self, *what):
        kind, s, _ = self.tokens[self.i]
        return kind in ("op", "key") and s in what

    def take(self, *what):
        if self.next_is(*what):
            self.i += 1
            return self.tokens[self.i - 1][1]
        return None

    def need(self, what):
        if not self.take(what):
            self.fail("expected '%s'" % what)

    def name(self):
        kind, s, _ = self.tokens[self.i]
        if kind != "name":
            self.fail("expected a name")
        self.i += 1
        return Symbol(s)

    def slot(self):
        """A slot's or a message's name, which may look like a keyword."""
        if self.tokens[self.i][0] == "key":
            self.i += 1
            return Symbol(self.tokens[self.i - 1][1])
        return self.name()

    def definitions(self):
        out = {}
        while self.tokens[self.i][0] != "end of file":
            n = self.name()
            if n in out:
                self.fail("%s is defined twice" % n)
            self.need(":=")
            out[n] = self.expression()
            self.need(";")
        return out

    def listed(self, end, one):
        out = []
        while not self.take(end):
            out.append(one())
            if not self.take(","):
                self.need(end)
                break
        return out

    # statements are expressions: each has a value
    def expression(self):
        if self.take("if"):
            test = self.expression()
            self.need("then")
            yes = self.expression()
            back = self.i
            self.take(";")              # (`; else` is allowed)
            if self.take("else"):
                return ("if", test, yes, self.expression())
            self.i = back
            return ("if", test, yes, None)
        if self.take("while"):
            test = self.expression()
            self.need("do")
            return ("while", test, self.expression())
        if self.take("for"):
            var = self.name()
            self.need(":=")
            first = self.expression()
            self.need("to")
            last = self.expression()
            by = self.expression() if self.take("by") else ("const", 1)
            self.need("do")
            return ("for", var, first, last, by, self.expression())
        if self.take("foreach"):
            var, index = self.name(), None
            if self.take(","):
                index, var = var, self.name()
            self.need("in")
            over = self.expression()
            self.need("do")
            return ("foreach", index, var, over, self.expression())
        if self.take("try"):
            body, handlers = [self.expression()], []
            while self.take(";") and not self.next_is("onexception"):
                body.append(self.expression())
            self.need("onexception")
            while True:
                name = self.name()
                self.need("do")
                handlers.append((name, self.expression()))
                back = self.i
                self.take(";")          # (`; onexception` is allowed)
                if not self.take("onexception"):
                    self.i = back
                    return ("try", ("begin", body), [n for n, _ in handlers], [t for _, t in handlers])
        if self.take("return"):
            return ("return", ("const", None) if self.next_is(";", "end", "else") else self.expression())
        if self.take("local"):
            out = []
            while True:
                n = self.name()
                out.append((n, self.expression() if self.take(":=") else None))
                if not self.take(","):
                    return ("local", out)
        left = self.either()
        if self.take(":="):
            if left[0] not in ("var", "dot", "index"):
                self.fail("cannot assign to this")
            return ("set", left, self.expression())
        return left

    def binary(self, below, ops):
        left = below()
        while True:
            op = self.take(*ops)
            if not op:
                return left
            left = ("op", op, left, below())

    def either(self):
        left = self.negated()
        while True:
            op = self.take("and", "or")
            if not op:
                return left
            left = (op, left, self.negated())

    def negated(self):
        if self.take("not"):
            return ("not", self.negated())
        return self.binary(self.joined, COMPARE)

    def joined(self):
        parts = [self.sum()]
        while True:
            op = self.take("&", "&&")
            if not op:
                return parts[0] if len(parts) == 1 else ("join", parts)
            if op == "&&":
                parts.append(("const", " "))
            parts.append(self.sum())

    def sum(self):
        return self.binary(self.product, ("+", "-"))

    def product(self):
        return self.binary(self.unary, ("*", "/", "div", "mod"))

    def unary(self):
        if self.take("-"):
            e = self.unary()
            return ("const", -e[1]) if e[0] == "const" and type(e[1]) is int else ("call", Symbol("negate"), [e])
        return self.postfix()

    def postfix(self):
        e = ("inherited",) if self.take("inherited") else ("self",) if self.next_is(":", ":?") else self.primary()
        if e[0] == "inherited" and not self.next_is(":", ":?"):
            self.fail("expected a message after inherited")
        while True:
            if self.take("."):
                if self.take("("):
                    e = ("dot", e, self.expression())
                    self.need(")")
                else:
                    e = ("dot", e, ("const", self.slot()))
            elif self.take("["):
                e = ("index", e, self.expression())
                self.need("]")
            elif self.next_is(":", ":?") and self.tokens[self.i + 1][0] in ("name", "key") \
                    and self.tokens[self.i + 2][1] == "(":
                op = self.take(":", ":?")
                n = self.slot()
                self.need("(")
                e = ("send", op == ":?", e, n, self.listed(")", self.expression))
            else:
                return e

    def primary(self):
        kind, s, _ = self.tokens[self.i]
        if kind in ("number", "string"):
            self.i += 1
            return ("const", int(s, 0) if kind == "number" else unquote(s))
        if kind == "name":
            n = self.name()
            if self.take("("):
                return ("call", n, self.listed(")", self.expression))
            return ("var", n)
        if self.take("nil"):
            return ("const", None)
        if self.take("true"):
            return ("const", True)
        if self.take("self"):
            return ("self",)
        if self.take("'"):
            return ("const", self.slot())
        if self.take("@"):
            return ("magic", self.name())
        if self.take("("):
            e = self.expression()
            self.need(")")
            return ("group", e) if e[0] == "join" else e
        if self.take("["):
            cls = Symbol("array")
            if self.tokens[self.i][0] == "name" and self.tokens[self.i + 1][:2] == ("op", ":") \
                    and self.tokens[self.i + 3][1] != "(":
                cls = self.name()
                self.need(":")
            return ("array", cls, self.listed("]", self.expression))
        if self.take("{"):
            def pair():
                n = self.slot()
                self.need(":")
                return n, self.expression()
            pairs = self.listed("}", pair)
            if len({n for n, _ in pairs}) != len(pairs):
                self.fail("a slot is given twice in the frame before this")
            return ("frame", pairs)
        if self.take("begin"):
            out = []
            while not self.take("end"):
                out.append(self.expression())
                if not self.take(";"):
                    self.need("end")
                    break
            return ("begin", out)
        if self.take("call"):
            f = self.postfix()
            self.need("with")
            self.need("(")
            return ("apply", f, self.listed(")", self.expression))
        if self.take("func"):
            self.need("(")
            return ("func", self.listed(")", self.name), self.expression())
        self.fail("not understood")


def brief(t):
    """A call of brief: its text as a C string."""
    if len(t[2]) != 1 or t[2][0][0] != "const" or not isinstance(t[2][0][1], str) or not re.fullmatch(r"[ -~]+", t[2][0][1]):
        raise ScriptError("brief takes one string, of plain characters")
    return Binary(Symbol("data"), t[2][0][1].encode("ascii") + b"\0")


class Function:
    """Compiles one function.  Its arguments and locals are numbered from 3;
    those a function inside it uses are kept in its argFrame, found by name."""
    CONST, CALL, INVOKE, SEND, RESEND, BRANCH, IF_TRUE, IF_FALSE, FIND, GET, FRAME, ARRAY, GET_PATH, SET_PATH, \
        SET, FIND_SET, INCR, LOOP, FAST, HANDLERS = 4, 5, 6, 7, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25
    POP, RETURN, SELF, CLOSE, NEXT, DONE, POP_HANDLERS = 0, 2, 3, 4, 5, 6, 7

    def __init__(self, tree, outer=None):
        _, self.args, self.body = tree
        self.outer, self.code, self.literals, self.keys = outer, [], [], {}
        self.names = {}                 # name -> its number
        for n in self.args:
            self.names[n] = len(self.names) + 3
        self.free = set()               # what it, or one inside it, finds outside itself
        self.uses_self, self.shared = False, set()
        self.scan(self.body)
        self.count = len(self.names)
        self.closure = outer is not None and (bool(self.free) or self.uses_self)

    def scan(self, t):
        """The names made and used, before any code: a name may be used by an
        inner function before or after its `local`."""
        used = set()
        inner = []

        def walk(t):
            if isinstance(t, list):
                for x in t:
                    walk(x)
            if not isinstance(t, tuple) or not t:
                return
            if t[0] == "func":
                inner.append(Function(t, self))
                return
            if t[0] == "local":
                for n, value in t[1]:
                    self.names.setdefault(n, len(self.names) + 3)
                    walk(value)
                return
            if t[0] == "foreach":
                for n in t[1:3]:
                    if n is not None:
                        self.names.setdefault(n, len(self.names) + 3)
            if t[0] == "for":
                self.names.setdefault(t[1], len(self.names) + 3)
            if t[0] == "var":
                used.add(t[1])
            if t[0] in ("self", "inherited"):
                self.uses_self = True
            for x in t[1:]:
                walk(x)
        walk(t)
        for f in inner:
            self.shared |= f.free & set(self.names)
            self.free |= f.free - set(self.names)
            self.uses_self |= f.uses_self
        self.free |= {n for n in used - set(self.names) if CONSTANTS_LOWER.get(n.lower()) is None}

    # code is a list of [operation, operand] and of labels, put into bytes at the end
    def emit(self, a, b=0):
        self.code.append([a, b])

    def fast(self, n):
        self.emit(self.FAST, n)

    def label(self):
        return [None, 0]

    def put(self, label):
        self.code.append(label)

    def literal(self, o):
        key = (type(o), o) if isinstance(o, (Symbol, int, str)) else id(o)
        if key not in self.keys:
            self.keys[key] = len(self.literals)
            self.literals.append(o)
        return self.keys[key]

    def push(self, o):
        word = 2 if o is None else 26 if o is True else o << 2 if type(o) is int else None
        if word is not None and -32768 <= word <= 32767:
            self.emit(self.CONST, word & 0xFFFF)
        else:
            self.emit(3, self.literal(o))

    def store(self, name):
        if name in self.names and name not in self.shared:
            self.emit(self.SET, self.names[name])
        else:
            self.emit(self.FIND_SET, self.literal(name))

    def load(self, name):
        if name in self.names and name not in self.shared:
            self.emit(self.GET, self.names[name])
        else:
            self.emit(self.FIND, self.literal(name))

    def hidden(self):
        self.count += 1
        return self.count + 2

    def values(self, trees):
        for t in trees:
            self.value(t)

    def effect(self, t):
        """The tree's code, no value left."""
        kind = t[0]
        if kind == "begin":
            for x in t[1]:
                self.effect(x)
        elif kind == "local":
            for n, v in t[1]:
                if v is not None:
                    self.value(v)
                    self.store(n)
        elif kind == "set" and t[1][0] == "var":
            self.value(t[2])
            self.store(t[1][1])
        elif kind == "set" and t[1][0] == "dot":
            self.path(t[1])
            self.value(t[2])
            self.emit(self.SET_PATH, 0)
        elif kind == "if":
            no, end = self.label(), self.label()
            self.value(t[1])
            self.emit(self.IF_FALSE, no)
            self.effect(t[2])
            if t[3] is not None:
                self.emit(self.BRANCH, end)
            self.put(no)
            if t[3] is not None:
                self.effect(t[3])
                self.put(end)
        elif kind == "try":
            self.tried(t, self.effect)
        else:
            self.value(t)
            self.emit(0, self.POP)

    def tried(self, t, code):
        """try ... onexception; `code` is effect or value."""
        _, body, names, handlers = t
        starts, out, end = [self.label() for _ in names], self.label(), self.label()
        for n, start in zip(names, starts):
            self.push(n)
            self.emit(self.CONST, start)
        self.emit(self.HANDLERS, len(names))
        code(body)
        self.emit(0, self.POP_HANDLERS)
        self.emit(self.BRANCH, end)
        for start, handler in zip(starts, handlers):
            self.put(start)
            code(handler)
            if start is not starts[-1]:
                self.emit(self.BRANCH, out)
        self.put(out)
        self.emit(0, self.POP_HANDLERS)
        self.put(end)

    def path(self, t):
        """The frame of a.b.c and the way into it: one step, or a path of them."""
        steps = []
        while t[0] == "dot" and t[2][0] == "const" and isinstance(t[2][1], Symbol):
            steps.insert(0, t[2][1])
            t = t[1]
        if not steps:
            self.value(t[1])
            self.value(t[2])
            return
        self.value(t)
        self.push(steps[0] if len(steps) == 1 else Array(Symbol("pathExpr"), steps))

    def value(self, t):
        """The tree's code, its value left on the stack."""
        kind = t[0]
        if kind == "const":
            self.push(t[1])
        elif kind == "call" and t[1].lower() == "brief":
            self.value(("call", Symbol("ExtractCString"), [("const", brief(t)), ("const", 0)]))
        elif kind == "var":
            c = CONSTANTS_LOWER.get(t[1].lower())
            if c is not None and t[1] not in self.names:
                self.push(c)
            else:
                self.load(t[1])
        elif kind == "self":
            self.emit(0, self.SELF)
        elif kind == "group":
            self.value(t[1])
        elif kind == "func":
            f = Function(t, self)
            self.emit(3, self.literal(f.frame()))
            if f.closure:
                self.emit(0, self.CLOSE)
        elif kind == "begin":
            for x in t[1][:-1]:
                self.effect(x)
            self.value(t[1][-1] if t[1] else ("const", None))
        elif kind == "local":
            self.effect(t)
            self.push(None)
        elif kind == "set":
            left = t[1]
            if left[0] == "var":
                self.effect(t)
                self.load(left[1])
            elif left[0] == "dot":
                self.path(left)
                self.value(t[2])
                self.emit(self.SET_PATH, 1)
            else:
                self.values([left[1], left[2], t[2]])
                self.fast(3)
        elif kind == "dot":
            self.path(t)
            self.emit(self.GET_PATH, 1)
        elif kind == "index":
            self.values(t[1:])
            self.fast(2)
        elif kind == "not":
            self.value(t[1])
            self.fast(5)
        elif kind in ("and", "or"):
            short, end = self.label(), self.label()
            self.value(t[1])
            self.emit(self.IF_FALSE if kind == "and" else self.IF_TRUE, short)
            self.value(t[2])
            self.emit(self.BRANCH, end)
            self.put(short)
            self.push(None if kind == "and" else True)
            self.put(end)
        elif kind == "op":
            self.values(t[2:])
            if t[1] == "mod":
                self.push(Symbol("mod"))
                self.emit(self.CALL, 2)
            else:
                self.fast({"+": 0, "-": 1, "*": 7, "/": 8, "div": 9, **COMPARE}[t[1]])
        elif kind == "join":
            self.values(t[1])
            self.push(Symbol("array"))
            self.emit(self.ARRAY, len(t[1]))
            self.fast(22)
        elif kind == "array":
            self.values(t[2])
            self.push(t[1])
            self.emit(self.ARRAY, len(t[2]))
        elif kind == "frame":
            self.values(v for _, v in t[1])
            self.emit(3, self.literal(Array(6 if any(n == Symbol("_proto") for n, _ in t[1]) else 2,
                                            [None] + [n for n, _ in t[1]])))
            self.emit(self.FRAME, len(t[1]))
        elif kind == "call":
            self.values(t[2])
            quick = FAST.get(t[1].lower())
            if quick and quick[1] == len(t[2]):
                self.fast(quick[0])
            else:
                self.push(t[1])
                self.emit(self.CALL, len(t[2]))
        elif kind == "apply":
            self.values(t[2])
            self.value(t[1])
            self.emit(self.INVOKE, len(t[2]))
        elif kind == "send":
            _, maybe, to, name, args = t
            self.values(args)
            if to[0] != "inherited":
                self.value(to)
            self.push(name)
            self.emit((self.RESEND if to[0] == "inherited" else self.SEND) + maybe, len(args))
        elif kind == "try":
            self.tried(t, self.value)
        elif kind == "return":
            self.value(t[1])
            self.emit(0, self.RETURN)
        elif kind == "if":
            no, end = self.label(), self.label()
            self.value(t[1])
            self.emit(self.IF_FALSE, no)
            self.value(t[2])
            self.emit(self.BRANCH, end)
            self.put(no)
            self.value(t[3] or ("const", None))
            self.put(end)
        elif kind == "while":
            test, again = self.label(), self.label()
            self.emit(self.BRANCH, test)
            self.put(again)
            self.effect(t[2])
            self.put(test)
            self.value(t[1])
            self.emit(self.IF_TRUE, again)
            self.push(None)
        elif kind == "for":
            _, var, first, last, by, body = t
            if var in self.shared:
                raise ScriptError("%s: a for's variable cannot be used by a function inside it" % var)
            limit, step, test, again = self.hidden(), self.hidden(), self.label(), self.label()
            for v, n in (first, self.names[var]), (last, limit), (by, step):
                self.value(v)
                self.emit(self.SET, n)
            self.emit(self.GET, step)
            self.emit(self.GET, self.names[var])
            self.emit(self.BRANCH, test)
            self.put(again)
            self.effect(body)
            self.emit(self.GET, step)
            self.emit(self.INCR, self.names[var])
            self.put(test)
            self.emit(self.GET, limit)
            self.emit(self.LOOP, again)
            self.push(None)
        elif kind == "foreach":
            _, index, var, over, body = t
            it, test, again = self.hidden(), self.label(), self.label()
            self.value(over)
            self.push(None)
            self.fast(17)
            self.emit(self.SET, it)
            self.emit(self.BRANCH, test)
            self.put(again)
            for n, field in (var, 1), (index, 0):
                if n is not None:
                    self.emit(self.GET, it)
                    self.push(field)
                    self.fast(2)
                    self.store(n)
            self.effect(body)
            self.emit(self.GET, it)
            self.emit(0, self.NEXT)
            self.put(test)
            self.emit(self.GET, it)
            self.emit(0, self.DONE)
            self.emit(self.IF_FALSE, again)
            self.push(None)
            self.push(None)             # (the iterator let go)
            self.emit(self.SET, it)
        else:
            raise ScriptError("%s cannot be used in a function" % kind)

    def frame(self):
        """==> the function's frame."""
        for n in self.args:
            if n in self.shared:
                self.emit(self.GET, self.names[n])
                self.emit(self.FIND_SET, self.literal(n))
        self.value(self.body)
        self.emit(0, self.RETURN)
        # each branch is three bytes; the rest one, or three from 7 on
        at = 0
        places = {}
        for c in self.code:
            if c[0] is None:
                places[id(c)] = at
            else:
                at += 3 if isinstance(c[1], list) or c[1] > 6 else 1
        if at > 0xFFFF:
            raise ScriptError("a function is too long")
        out = bytearray()
        for a, b in (c for c in self.code if c[0] is not None):
            if isinstance(b, list):
                to = places[id(b)]
                if a == self.CONST:             # (a handler's place, an integer)
                    if to > 0x1FFF:
                        raise ScriptError("a function is too long for its onexception")
                    to <<= 2
                out += struct.pack(">BH", a << 3 | 7, to)
            elif b > 6:
                out += struct.pack(">BH", a << 3 | 7, b)
            else:
                out.append(a << 3 | b)
        slots = None
        if self.closure or self.shared:
            slots = {Symbol(n): None for n in ("_nextArgFrame", "_parent", "_implementor")}
            slots.update((n, None) for n in self.names if n in self.shared)
        return {Symbol("class"): Word(0x32), Symbol("instructions"): Binary(Symbol("instructions"), bytes(out)),
                Symbol("literals"): Array(Symbol("literals"), self.literals), Symbol("argFrame"): slots,
                Symbol("numArgs"): self.count - len(self.args) << 16 | len(self.args)}


CONSTANTS_LOWER = {k.lower(): v for k, v in CONSTANTS.items()}
MAGIC_LOWER = {k.lower(): v for k, v in MAGIC.items()}


def picture(path):
    """A black and white PNG ==> the Newton's bits: a header (the bytes of a
    row, the bounds), then the rows, a set bit black (a dark point: of a colour, its red is looked at)."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ScriptError("%s is no PNG" % path)
    at, packed, white = 8, b"", None
    while at < len(data):
        n, kind = struct.unpack_from(">I4s", data, at)
        body = data[at + 8:at + 8 + n]
        if kind == b"IHDR":
            width, height, depth, color, _, _, laced = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            white = [sum(body[i:i + 3]) > 382 for i in range(0, len(body), 3)]
        elif kind == b"IDAT":
            packed += body
        at += 12 + n
    samples = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color]     # (in a point)
    if laced or (depth != 8 and not (depth == 1 and samples == 1)):
        raise ScriptError("%s: only a PNG of 1 or 8 bits, not interlaced, can be used" % path)
    raw, wide, step = zlib.decompress(packed), (width * samples * depth + 7) // 8, max(1, samples * depth // 8)
    row_bytes = (width + 31) // 32 * 4
    out, above = b"", bytes(wide)
    for y in range(height):
        filtered, row = raw[y * (wide + 1)], bytearray(raw[y * (wide + 1) + 1:(y + 1) * (wide + 1)])
        for x in range(wide):
            a, b, c = row[x - step] if x >= step else 0, above[x], above[x - step] if x >= step else 0
            if filtered == 4:
                p = a + b - c
                guess = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            else:
                guess = (0, a, b, (a + b) // 2)[filtered]
            row[x] = row[x] + guess & 255
        above = bytes(row)
        if depth == 1:
            points = [row[x >> 3] >> (7 - (x & 7)) & 1 for x in range(width)]
        else:
            points = [row[x * samples] for x in range(width)]
        if color == 3:
            bits = [not white[p] for p in points]
        else:
            bits = [p * 2 < (1 << depth) for p in points]
        bits += [False] * (row_bytes * 8 - width)
        out += int("".join("01"[b] for b in bits), 2).to_bytes(row_bytes, "big")
    return struct.pack(">IHHhhhh", 0, row_bytes, 0, 0, 0, height, width) + out


class Source:
    """A source file's definitions, each made once, when first asked for."""
    def __init__(self, text, directory="."):
        self.trees, self.directory = Parser(text).definitions(), directory
        self.made, self.making = {}, []

    def value(self, name):
        name = Symbol(name)
        if name in self.made:
            return self.made[name]
        if name not in self.trees:
            raise ScriptError("%s is not defined" % name)
        if name in self.making:
            raise ScriptError("%s is made of itself" % name)
        self.making.append(name)
        self.made[name] = self.make(self.trees[name])
        self.making.pop()
        return self.made[name]

    def make(self, t):
        kind = t[0]
        if kind == "const":
            return t[1]
        if kind == "var":
            c = CONSTANTS_LOWER.get(t[1].lower())
            return self.value(t[1]) if c is None else c
        if kind == "magic":
            if t[1].lower() not in MAGIC_LOWER:
                raise ScriptError("@%s is not in newton/script.py's MAGIC" % t[1])
            return Magic(MAGIC_LOWER[t[1].lower()])
        if kind == "op" and t[1] in "+-":
            a, b = self.make(t[2]), self.make(t[3])
            if type(a) is int and type(b) is int:
                return a + b if t[1] == "+" else a - b
        if kind == "array":
            return Array(t[1], [self.make(x) for x in t[2]])
        if kind == "frame":
            return {n: self.make(x) for n, x in t[1]}
        if kind == "func":
            return Function(t).frame()
        if kind == "call" and t[1].lower() == "brief":
            return brief(t)
        if kind == "call" and t[1].lower() in ("binary", "bitmap") and len(t[2]) == 2:
            cls, name = self.make(t[2][0]), self.make(t[2][1])
            path = os.path.join(self.directory, name)
            if t[1].lower() == "bitmap":
                return Binary(cls, picture(path))
            with open(path, "rb") as f:
                return Binary(cls, f.read())
        raise ScriptError("%s cannot be used outside a function" % (t[1] if kind in ("op", "call") else kind))
