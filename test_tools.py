#!/usr/bin/env python3
"""Tests of the package builder (newton/, package/build.py) and the word list tool.  No compiler is needed.
python3 test_tools.py"""
import importlib.util, struct, subprocess, sys, tempfile, unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))
from newton.objects import Array, Binary, Magic, Symbol, pack, unpack
from newton.script import ScriptError, Source


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, ROOT / path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


build = load('build_package', 'package/build.py')
read_log = load('read_log', 'tools/read_log.py')
S = Symbol


def code(text):
    return Source('f := %s;' % text).value('f')[S('instructions')].data.hex(' ')


class Script(unittest.TestCase):
    # what newton-re's compiler (the Newton's own, rebuilt) makes of the same functions
    def test_try(self):
        self.assertEqual(code('func(x) begin try begin x:foo(); Print(1); end onexception |evt.ex| do Print(2); 3 end'),
                         '18 27 00 4c c9 7b 19 38 00 24 1a 29 00 07 00 07 5f 00 1c 27 00 08 1a 29 00 07 00 07 27 00 0c 02')
        self.assertEqual(code('func(x) begin local y := try x:foo() onexception |evt.ex.a| do Print(2) '
                              'onexception |evt.ex| do begin Print(4); 5 end; y end'),
                         '18 27 00 48 19 27 00 68 ca 7b 1a 38 07 00 07 5f 00 26 27 00 08 1b 29 5f 00 23 27 00 10 1b 29 00 '
                         '27 00 14 07 00 07 a4 7c 02')

    def test_refused(self):
        for text, why in (('a := func() begin try 1 end;', "expected 'onexception'"), ('a := func() loop 1;', 'not understood'), ('a := b;', 'b is not defined'),
                          ('a := func(x) begin try begin %s end onexception |evt.ex| do 1 end;' % ('x:foo();' * 3000), 'too long')):
            with self.subTest(text[:40]), self.assertRaisesRegex(ScriptError, why):
                Source(text).value('a')

    def test_brief(self):
        long = Source('a := {t: brief("It is so.")}; f := func() brief("It is so.");')
        kept, f = long.value('a')[S('t')], long.value('f')
        self.assertEqual((kept.cls, kept.data), (S('data'), b'It is so.\0'))
        self.assertEqual(f[S('literals')][0].data, kept.data)
        self.assertEqual(code('func() brief("a")'), code("func() ExtractCString('x, 0)"))
        for text in ('brief(1)', 'brief("a", "b")', 'brief("\\u2026")', 'brief("")'):
            with self.subTest(text), self.assertRaisesRegex(ScriptError, 'brief takes'):
                Source('a := %s;' % text).value('a')

    def test_round(self):
        o = {S('a'): [1, -1, None, True, Magic(3)], S('b'): 'text', S('e'): Binary(S('bits'), b'12345'), S('f'): Array(S('odd'), [S('A')])}
        head, back = unpack(pack(o, 'T:x', 'c', 'i', 2, 7))
        self.assertEqual((head['name'], head['version'], back[S('b')], back[S('e')].data), ('T:x', 2, 'text', b'12345'))
        self.assertEqual(list(back[S('a')]), o[S('a')])

    def test_equal_constants_are_one(self):
        size = lambda o: len(pack({S('a'): o}, 'T:x', 'c', 'i'))
        for make in (lambda n: {S('x'): n, S('y'): None}, lambda n: Array(S('odd'), [n, S('z')]), lambda n: Binary(S('bits'), b'123%d' % n)):
            one, two = make(1), make(2)
            self.assertEqual(size([one, make(1)]), size([one, one]))
            self.assertGreater(size([one, two]), size([one, one]))
            _, back = unpack(pack({S('a'): [one, make(1), two]}, 'T:x', 'c', 'i'))
            got = back[S('a')]
            self.assertIs(got[0], got[1])
            self.assertIsNot(got[0], got[2])
        self.assertGreater(size([Array(S('odd'), [1]), [1]]), size([[1], [1]]))
        self.assertGreater(size([{S('x'): 1}, {S('y'): 1}]), size([{S('x'): 1}, {S('x'): 1}]))


class Package(unittest.TestCase):
    PLACES = {'Install': 4, 'Remove': 8, 'Seen': 12, 'LogWords': 16}

    def test_the_package(self):
        make = lambda **trial: build.package(b'code', self.PLACES, b'network', **trial)
        data = make()
        self.assertEqual(data, make())
        head, part = unpack(data)
        self.assertEqual((head['name'], head['version'], head['size']), ('InkReader:cmrichmond', 1, len(data)))
        form = part[S('theForm')]
        self.assertEqual([form[S(n)][S('offset')] for n in ('on', 'off', 'keep')], [4, 8, 16])
        self.assertNotIn(S('seen'), form)       # (the last words are kept in a trial alone)
        self.assertEqual((form[S('on')][S('code')].data, form[S('network')].data), (b'code', b'network'))
        for end in build.ENDS:
            self.assertGreater(len(make(test=10, end=end, space=5)), len(data))


class Log(unittest.TestCase):
    POINTS = [0x80000000 | 80 << 16 | 40, 81 << 16 | 0xfff8, 0x80000000 | 0x7ff8 << 16]

    def record(self, number, when, chosen='caf\u00e9', points=POINTS):
        text = lambda t: t.encode('mac_roman').ljust(len(t) // 4 * 4 + 4, b'\0')
        body = text(chosen) + struct.pack('>I', 147) + text('tke') + struct.pack('>i', -65536) + text(chosen)
        return b'WORD' + struct.pack('>8I', 9 + len(body) // 4 + len(points), number, when, 3, 30 << 16 | 2, 1, 1, len(points)) + body + struct.pack('>%dI' % len(points), *points)

    def test_a_log(self):
        a, b, c = self.record(2, 7), self.record(1, 7), self.record(9, 6, 'was', [])
        found = read_log.records(b'xxxWORD' + a + b'x' + b + a[:20] + b'WORDWORD' + c + a + b'WOR')
        self.assertEqual([r[:2] for r in found], [(6, 9), (7, 1), (7, 2)])
        self.assertEqual(found[2][2:], (3, 2, 30, 'caf\u00e9', [('tke', 147)], [('caf\u00e9', -65536)], tuple(self.POINTS)))
        self.assertEqual(read_log.strokes(self.POINTS), '10.0 5.0 0 0\n10.125 -1.0 10 1\n-1.0 0.0 20 0\n')

    def test_damaged(self):
        good = self.record(1, 7)
        for i in range(len(good) // 4):
            read_log.records(good[:4 * i])
            for v in (0, 1, 0x7fffffff, 0xffffffff):
                read_log.records(good[:4 * i] + struct.pack('>I', v) + good[4 * i + 4:])
        self.assertEqual(read_log.records(good[:-1]), [])

    NOTE = ('Ink Reader words (2)\nink-reader-words 1\nTake out what is private.\nb 0 1 2 3 4\nw caf&#233;\nm R&#38;D\nn 1 7 3 2 30\n'
            'r 147 tke\ni -65536 caf&#233;\ns 80 40 A!@^\ns -8 0 \nw a b\nn 2 7 2 1 0\ns 0 0 "@??\n+ !?~AA\nend\n')

    def test_a_note(self):
        first, second = [(7, 1, 3, 2, 30, 'caf\u00e9', [('tke', 147)], [('caf\u00e9', -65536)], tuple(self.POINTS), 'R&D')], [
            (7, 2, 2, 1, 0, 'a b', [], [], (0x80000000,), '')]
        whole = self.NOTE.replace('"@??\n+ !?~AA', '')
        for text in (whole, whole.replace('\n', '\r'), 'Hello,\n> ' + whole.replace('\n', '\n> ')):
            self.assertEqual(read_log.noted(text), (first + second, 0))
        self.assertEqual(read_log.noted(whole + whole), ((first + second) * 2, 0))
        self.assertEqual(read_log.noted(self.NOTE)[1], 1)            # (an odd number of differences)
        self.assertEqual(read_log.moves('"@??!@N!?~A'), [(2048, -40), (-32, 1)])

    def test_which(self):
        note = self.NOTE.replace('m R', 'm WORD').encode()
        self.assertEqual(read_log.read(note), read_log.noted(note.decode()))
        self.assertEqual(read_log.read(self.record(1, 7)), ([read_log.records(self.record(1, 7))[0] + (None,)], 0))
        self.assertEqual(read_log.read(b''), ([], 0))

    def test_a_damaged_note(self):
        for i in range(len(self.NOTE)):
            read_log.noted(self.NOTE[:i])
            for c in ' \n"!~\u00e9':
                read_log.noted(self.NOTE[:i] + c + self.NOTE[i + 1:])


class Network(unittest.TestCase):
    """network/model.bin: whole (tools/full_model.py's header gives its length), its credits beside it."""
    def test_whole(self):
        data = (ROOT / 'network/model.bin').read_bytes()
        name, version, letters, hidden, layers, inputs = struct.unpack('>4s5i', data[:24])
        self.assertEqual((name, version), (b'NINK', 1))
        gates = sum(2 * 4 * hidden * ((2 * hidden if n else inputs) + hidden + 1) for n in range(layers))
        self.assertEqual(len(data), 24 + letters + 4 * (gates + (letters + 1) * (2 * hidden + 1)))
        self.assertIn('CC BY 4.0', (ROOT / 'network/CREDITS.txt').read_text(encoding='utf-8'))


class Words(unittest.TestCase):
    def run_full(self, *a):
        return subprocess.run([sys.executable, str(ROOT / 'tools/full_words.py'), *map(str, a)], capture_output=True, text=True, timeout=60)

    def test_list(self):
        with tempfile.TemporaryDirectory() as tmp:
            given, full = (Path(tmp) / n for n in ('given', 'words.tsv'))
            given.write_text('the\t4.5\ncat\ncats\nhat\t3\nhats\n', encoding='ascii')
            r = self.run_full(given, '-o', full)
            self.assertEqual((r.returncode, full.read_text()), (0, 'cat\ncats\nhat\t3\nhats\nthe\t4.5\n\t5\n'))

    def test_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            bad, out = Path(tmp) / 'bad', Path(tmp) / 'out'
            for text in ('Word\t2\n', 'a\t1\na\t2\n', 'a\tnan\n', 'a\t101\n', 'x' * 68 + '\n', ''):
                bad.write_text(text, encoding='ascii')
                self.assertNotEqual(self.run_full(bad, '-o', out).returncode, 0, text)
                self.assertFalse(out.exists())


if __name__ == '__main__':
    unittest.main()
