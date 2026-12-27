"""Newton objects in Python, and NewtonOS 2 packages of them.

Purpose
    pack() writes a package of one form part; unpack() reads one back (for
    the tests and for looking at packages).  The layout is the one Apple
    published in "Newton Formats": a directory, then each part's objects,
    every one a header (size and kind), a word for the garbage collector and
    a class or map, on four-byte boundaries.
How objects are shown in Python
    None, True, int            nil, true, integers
    str                        a string (class 'string)
    Symbol, Char, Magic        a symbol, a character, a magic pointer (@n)
    list / Array(cls)          a plain array / one of a given class
    dict                       a frame, its slots in order, keyed by Symbol
    Binary(cls, data)          any other binary object
    Word                       any other immediate (a function's class, 0x32)
"""
import struct

NIL, TRUE, SYMBOL_CLASS = 0x02, 0x1A, 0x55552
BINARY, ARRAY, FRAME = 0x40, 0x41, 0x43
HEADER = 52                 # the directory before its parts' entries
PART_ENTRY = 32


class Symbol(str):
    """A symbol: upper and lower case are the same to the Newton."""
    def __eq__(self, other):
        return isinstance(other, Symbol) and self.lower() == other.lower()

    def __ne__(self, other):
        return not self == other

    def __hash__(self):
        return hash(self.lower())

    def __repr__(self):
        return "'" + str(self)


class Char(str):
    pass


class Magic(int):
    def __repr__(self):
        return "@%d" % int(self)


class Word(int):
    """An immediate of a kind with no name here, as its word."""


class Array(list):
    def __init__(self, cls, items=()):
        super().__init__(items)
        self.cls = cls


class Binary:
    def __init__(self, cls, data):
        self.cls, self.data = cls, data

    def __repr__(self):
        return "<%s, %d bytes>" % (self.cls, len(self.data))


def symbol_hash(name):
    return sum(ord(c) for c in name.upper()) * 0x9E3779B9 & 0xFFFFFFFF


def immediate(o):
    """The word of an object that is no pointer, or None."""
    if o is None:
        return NIL
    if o is True:
        return TRUE
    if isinstance(o, Magic):
        return o << 2 | 3
    if isinstance(o, Word):
        return int(o)
    if isinstance(o, int):
        if not -(1 << 29) <= o < 1 << 29:
            raise ValueError("%d is too large for a Newton integer" % o)
        return o << 2 & 0xFFFFFFFF
    if isinstance(o, Char):
        return ord(o) << 4 | 6
    return None


class _Writer:
    """Lays objects out from `base`, the first of them first."""
    def __init__(self, base):
        self.base, self.out = base, bytearray()
        self.symbols, self.maps, self.strings, self.placed = {}, {}, {}, {}
        self.same = {}          # what is in a package cannot change: equal constants are one object
        self.keep = []          # (placed goes by id(): its objects must live)

    def _place(self, kind, cls, body):
        """==> the object's offset; body bytes, its size given by them."""
        at = len(self.out)
        size = 12 + len(body)
        self.out += struct.pack(">III", size << 8 | kind, 0, cls) + body
        self.out += b"\0" * (-size % 4)
        return at

    def _ref(self, at):
        return self.base + at | 1

    def _set(self, at, word):
        struct.pack_into(">I", self.out, at, word)

    def symbol(self, s):
        if s not in self.symbols:
            body = struct.pack(">I", symbol_hash(s)) + s.encode("ascii") + b"\0"
            self.symbols[s] = self._ref(self._place(BINARY, SYMBOL_CLASS, body))
        return self.symbols[s]

    def map(self, keys):
        if keys not in self.maps:
            words = [NIL] + [self.symbol(k) for k in keys]
            flags = 4 if Symbol("_proto") in keys else 0
            self.maps[keys] = self._ref(self._place(ARRAY, flags << 2, struct.pack(">%dI" % len(words), *words)))
        return self.maps[keys]

    @staticmethod
    def _constant(o):
        """==> what makes o equal to another; None: it holds more than symbols and immediates."""
        if isinstance(o, Binary):
            return BINARY, o.cls, bytes(o.data)
        items = o.values() if isinstance(o, dict) else o
        words = tuple(i if isinstance(i, Symbol) else immediate(i) for i in items)
        if None in words:
            return None
        return (FRAME, tuple(o), words) if isinstance(o, dict) else (ARRAY, getattr(o, "cls", Symbol("array")), words)

    def add(self, o):
        """==> the word for o, which is laid out if it was not yet."""
        word = immediate(o)
        if word is not None:
            return word
        if isinstance(o, Symbol):
            return self.symbol(o)
        if isinstance(o, str):
            if o not in self.strings:
                body = o.encode("utf-16-be") + b"\0\0"
                at = self._place(BINARY, 0, body)
                self.strings[o] = self._ref(at)
                self._set(at + 8, self.symbol(Symbol("string")))
            return self.strings[o]
        if id(o) in self.placed:
            return self.placed[id(o)]
        key = self._constant(o)
        if key in self.same:
            return self.same[key]
        self.keep.append(o)
        if isinstance(o, Binary):
            at = self._place(BINARY, 0, o.data)
            self.placed[id(o)] = self.same[key] = self._ref(at)
            self._set(at + 8, self.add(o.cls))
            return self._ref(at)
        # room first, the slots after: an object may hold itself
        items = list(o.values()) if isinstance(o, dict) else list(o)
        at = self._place(FRAME if isinstance(o, dict) else ARRAY, 0, bytes(4 * len(items)))
        self.placed[id(o)] = self._ref(at)
        if key is not None:
            self.same[key] = self._ref(at)
        if isinstance(o, dict):
            self._set(at + 8, self.map(tuple(o)))
        else:
            self._set(at + 8, self.add(getattr(o, "cls", Symbol("array"))))
        for i, item in enumerate(items):
            self._set(at + 12 + 4 * i, self.add(item))
        return self._ref(at)


def pack(part_frame, name, copyright, info, version=1, date=0, part_flags=0x81):
    """==> the bytes of a package of one form part."""
    texts, data = [], b""
    for t in (copyright, name):
        b = t.encode("utf-16-be") + b"\0\0"
        texts.append((len(data), len(b)))
        data += b
    b = info.encode("ascii") + b"\0"
    info_ref = (len(data), len(b))
    data += b
    directory = HEADER + PART_ENTRY + len(data)
    data += b"\0" * (-directory % 4)
    directory += -directory % 4
    w = _Writer(directory)
    w.add(Array(None, [part_frame]))
    w._set(4, 1)                # objects on four-byte boundaries
    size = len(w.out)
    head = struct.pack(">8s4sII4HIIIIII", b"package1", b"xxxx", 0, version, *texts[0], *texts[1],
                       directory + size, date, 0, 0, directory, 1)
    part = struct.pack(">III4sII4H", 0, size, size, b"form", 0, part_flags, *info_ref, 0, 0)
    return head + part + data + bytes(w.out)


def unpack(data):
    """==> (the directory as a dict, the first part's frame)."""
    if data[:8] != b"package1":
        raise ValueError("not a package this can read")
    flags, version, co, cl, no, nl, size, date, _, _, directory, parts = struct.unpack_from(">II4HIIIIII", data, 12)
    text = HEADER + PART_ENTRY * parts
    head = {"name": data[text + no:text + no + nl - 2].decode("utf-16-be"), "flags": flags, "version": version,
            "copyright": data[text + co:text + co + cl - 2].decode("utf-16-be"), "size": size, "date": date}
    start = directory + struct.unpack_from(">I", data, HEADER)[0]
    seen = {}

    def ref(r):
        if r & 3 == 0:
            return (r ^ 1 << 31) - (1 << 31) >> 2
        if r & 3 == 3:
            return Magic(r >> 2)
        if r & 3 == 2:
            if r in (NIL, TRUE):
                return None if r == NIL else True
            if r & 15 == 6:
                return Char(chr(r >> 4))
            return Word(r)
        at = r - 1
        if at in seen:
            return seen[at]
        word, _, cls = struct.unpack_from(">III", data, at)
        kind, length = word & 0x43, (word >> 8) - 12
        body = data[at + 12:at + 12 + length]
        if kind == BINARY:
            if cls == SYMBOL_CLASS:
                o = Symbol(body[4:-1].decode("ascii"))
            else:
                c = ref(cls)
                o = body[:-2].decode("utf-16-be") if c == Symbol("string") else Binary(c, body)
            seen[at] = o
            return o
        words = struct.unpack(">%dI" % (length // 4), body)
        if kind == ARRAY:
            o = seen[at] = Array(None)
            o.cls = ref(cls)
            o += [ref(x) for x in words]
            return o
        o = seen[at] = {}
        keys = []
        m = cls
        while m != NIL:
            n = (struct.unpack_from(">I", data, m - 1)[0] >> 8) // 4 - 3
            up, *names = struct.unpack_from(">%dI" % n, data, m - 1 + 12)
            keys = [ref(x) for x in names] + keys
            m = up
        for k, x in zip(keys, words):
            o[k] = ref(x)
        return o
    return head, ref(start | 1)[0]
