#!/usr/bin/env python3
"""Tests of the package builder (newton/, package/build.py) and the word list tools.  No compiler is needed.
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
small_words = load('small_words', 'tools/small_words.py')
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

    def test_round(self):
        o = {S('a'): [1, -1, None, True, Magic(3)], S('b'): 'text', S('e'): Binary(S('bits'), b'12345'), S('f'): Array(S('odd'), [S('A')])}
        head, back = unpack(pack(o, 'T:x', 'c', 'i', 2, 7))
        self.assertEqual((head['name'], head['version'], back[S('b')], back[S('e')].data), ('T:x', 2, 'text', b'12345'))
        self.assertEqual(list(back[S('a')]), o[S('a')])


class Package(unittest.TestCase):
    PLACES = {'Install': 4, 'Remove': 8, 'Seen': 12, 'LogWords': 16}

    def test_the_package(self):
        make = lambda **trial: build.package(b'code', self.PLACES, b'network', b'words', **trial)
        data = make()
        self.assertEqual(data, make())
        head, part = unpack(data)
        self.assertEqual((head['name'], head['version'], head['size']), ('InkReader:cmrichmond', 1, len(data)))
        form = part[S('theForm')]
        self.assertEqual([form[S(n)][S('offset')] for n in ('on', 'off', 'seen')], [4, 8, 12])
        self.assertEqual((form[S('on')][S('code')].data, form[S('network')].data, form[S('words')].data), (b'code', b'network', b'words'))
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


class Words(unittest.TestCase):
    def run_full(self, *a):
        return subprocess.run([sys.executable, str(ROOT / 'tools/full_words.py'), *map(str, a)], capture_output=True, text=True, timeout=60)

    def test_both_lists(self):
        with tempfile.TemporaryDirectory() as tmp:
            given, full, small = (Path(tmp) / n for n in ('given', 'words.tsv', 'small.bin'))
            given.write_text('the\t4.5\ncat\ncats\nhat\t3\nhats\n', encoding='ascii')
            r = self.run_full(given, '-o', full)
            self.assertEqual((r.returncode, full.read_text()), (0, 'cat\ncats\nhat\t3\nhats\nthe\t4.5\n\t5\n'))
            subprocess.run([sys.executable, str(ROOT / 'tools/small_words.py'), str(full), str(small)], check=True, timeout=60, stdout=subprocess.DEVNULL)
            data = small.read_bytes()
            count, entries = struct.unpack_from('>2L', data, 8)
            back = small_words.words(struct.unpack_from('>%dL' % entries, data, 80))
            bonus = struct.unpack_from('>16l', data, 16)
            self.assertEqual({w: bonus[b] / 65536 for w, b in back.items()}, {'the': 4.5, 'cat': 0, 'cats': 0, 'hat': 3, 'hats': 0})

    def test_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            bad, out = Path(tmp) / 'bad', Path(tmp) / 'out'
            for text in ('Word\t2\n', 'a\t1\na\t2\n', 'a\tnan\n', 'a\t101\n', 'x' * 68 + '\n', ''):
                bad.write_text(text, encoding='ascii')
                self.assertNotEqual(self.run_full(bad, '-o', out).returncode, 0, text)
                self.assertFalse(out.exists())


if __name__ == '__main__':
    unittest.main()
