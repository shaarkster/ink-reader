#!/usr/bin/env python3
"""Build the package "Ink Reader" (package/README.md).

Purpose
    Reads the self-test's word on this computer (selftest.inc), compiles the
    small reader and join.cpp for the Newton's processor, checks
    that the code can run from wherever the package lies, and packs it with a
    network and the script app.ns.in.  The words are the Newton's own, in its ROM.
Inputs
    A network (tools/small_model.py), not in the repository.  clang++ and LLVM's linker, 18 or later;
    Python 3.9 or later.
Output
    The package file (-o, default build/InkReader.pkg, with --einstein build/InkReader-einstein.pkg); the same
    inputs and compiler give the same bytes.
Invocation
    python3 package/build.py --network small-model.bin
        [--einstein] [--no-letters] [--no-user-words] [--clang PROGRAM] [--linker "PROGRAM ARGUMENT"] [-o OUT.pkg]
    --einstein leaves out the instructions the Einstein emulator has not.
    --no-user-words leaves out the Personal Word List (words.ns.in).
    --no-letters leaves out the writer's own letters (letters.inc, letters.ns.in).
    A trial (--test N): puts itself on, tells every word in the log for N half
    seconds, then removes itself (--end remove), switches itself off (--end
    off) or stays; --space 0-9 sets Rosetta's letterSpaceCursiveOption.
"""
import argparse, hashlib, os, re, shlex, struct, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT))
from newton.objects import pack
from newton.script import ScriptError, Source

FLAGS = '''-target armebv4-none-eabi -mfloat-abi=soft -ffreestanding -fPIC -fvisibility=hidden -fno-exceptions -fno-rtti
    -fno-unwind-tables -fno-jump-tables -fwrapv -O2 -Wall -Wextra -ffunction-sections -std=c++17'''.split()
# join: 7 KB less, a word read 1 % slower, by the count of instructions; its loops as they are written: comparing with the letters 1/9 less work.
# SmallReader: little put in line: 0.9 KB less, and no slower on a Newton
SMALLER = {'join': ['-Oz', '-mllvm', '-disable-lsr'], 'SmallReader': ['-mllvm', '-inline-threshold=5']}
LAYOUT = '''SECTIONS { . = 0; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) *(.bss*) *(.got*) }
    /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) } }'''
ENTRIES = ('Install', 'Remove', 'LogWords')      # and UseLetters and Stroke, unless --no-letters; in a trial Seen, which keeps the last words in memory
NAME, VERSION = 'InkReader:cmrichmond', 1        # a Newton refuses a package of the same name and version as one it has
DATE = 3880828800        # 2026-12-23, in seconds from 1904: fixed, so a build can be repeated
ENDS = {'remove': 'foreach p in GetPackages() do if StrEqual(p.title, "InkReader:cmrichmond") then '
                  'begin Print("join: removing"); SafeRemovePackage(p.id) end',
        'off': 'app:Turn(nil)', 'stay': ''}
# long multiplications; signed bytes with a register for the offset
NOT_IN_EINSTEIN = re.compile(r'\b(?:[us]m(?:ull|lal)\w*|(?:ldr|str)\w*sb\s+\w+, \[\w+, -?r).*')
# halfwords: the StrongARM has them, but the Newton's memory takes only bytes and words (TwoBytes in ../small/SmallReader.h)
NOT_IN_NEWTON = re.compile(r'\b(?:ldr|str)(?:eq|ne|[hc]s|lo|[hl][ios]|mi|pl|v[sc]|[gl][et])?s?h\s.*')


def run(*command):
    """==> what the program wrote; its complaints are shown."""
    try:
        return subprocess.run([str(c) for c in command], check=True, timeout=120, stdout=subprocess.PIPE).stdout
    except FileNotFoundError:
        sys.exit('build.py: no program %s (--clang, --linker)' % command[0])
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as e:
        sys.exit('build.py: %s' % e)


def linked(elf):
    """The linked file ==> its code, and where each function starts.  Refused
    if it writes to data of its own, or holds an absolute address."""
    def at(kind, offset):
        return struct.unpack_from('>' + kind, elf, offset)
    headers, = at('I', 32)
    _, count, names = at('HHH', 46)
    sections = [at('10I', headers + 40 * i) for i in range(count)]

    def name(table, offset):
        start = table[4] + offset
        return elf[start:elf.index(b'\0', start)].decode()
    by_name = {name(sections[names], s[0]): s for s in sections}
    if by_name.get('.data', (0,) * 10)[5]:
        sys.exit('build.py: the code has data it can write to')
    for s in sections:
        if s[1] in (4, 9):              # relocations: only those relative to their own place
            for i in range(0, s[5], s[9]):
                if at('I', s[4] + i + 4)[0] & 255 not in (3, 28, 29, 40):
                    sys.exit('build.py: the code holds an absolute address')
    symbols = by_name['.symtab']
    places = {}
    for i in range(0, symbols[5], 16):
        n, value, _ = at('3I', symbols[4] + i)
        places[name(sections[symbols[6]], n)] = value
    text = by_name['.text']
    return elf[text[4]:text[4] + text[5]], places


def test_sum(clang, network):
    """==> what the self-test (selftest.inc) must find with this network: this computer's reading, from the package's own sources."""
    with tempfile.TemporaryDirectory() as tmp:
        program, file = Path(tmp) / 'selftest', Path(tmp) / 'network.bin'
        file.write_bytes(network)
        run(*clang, '-std=c++17', '-O1', '-fwrapv', HERE / 'selftest.cpp', ROOT / 'small' / 'SmallReader.cpp', '-o', program)
        return int(run(program, file).split()[0], 16)


def machine_code(clang, linker, einstein, expected, trial=False, letters=True, words=True):
    """==> the code, and the places of ENTRIES in it."""
    flags = FLAGS + ['-DFOR_EINSTEIN'] * einstein + ['-DTRIAL'] * trial + ['-DLETTERS'] * letters + ['-DUSER_WORDS'] * words + ['-DTEST_SUM=%#xu' % expected]
    entries = ENTRIES + ('UseWords',) * words + ('UseLetters', 'Stroke') * letters + ('Seen',) * trial
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        objects = []
        for source in (HERE / 'join.cpp', ROOT / 'small' / 'SmallReader.cpp'):
            objects.append(tmp / (source.stem + '.o'))
            run(*clang, *flags, *SMALLER.get(source.stem, []), '-c', source, '-o', objects[-1])
            text = run(*clang, *flags, *SMALLER.get(source.stem, []), '-S', source, '-o', '-').decode()
            for name, which in (('a Newton', NOT_IN_NEWTON),) + (('Einstein', NOT_IN_EINSTEIN),) * einstein:
                bad = which.findall(text)
                if bad:
                    sys.exit('build.py: %s: instructions %s has not: %s' % (source.name, name, bad[:5]))
        (tmp / 'flat.ld').write_text(LAYOUT)
        keep = [x for e in entries[1:] for x in ('-u', e)]
        run(*linker, '-T', tmp / 'flat.ld', '--emit-relocs', '--gc-sections', '-e', entries[0], *keep, *objects, '-o', tmp / 'join.elf')
        code, places = linked((tmp / 'join.elf').read_bytes())
    return code, {e: places[e] for e in entries}


def script(places, build='', test=None, end='stay', space=-1):
    trial = ''
    if test is not None:
        trial = (HERE / 'test.ns.in').read_text(encoding='ascii')
        for mark, value in (('@TURNS@', str(test)), ('@END@', ENDS[end]), ('@SPACE@', str(space))):
            trial = trial.replace(mark, value)
    text = (HERE / 'app.ns.in').read_text(encoding='ascii').replace('@TEST@', trial).replace('@BUILD@', build)
    mine = 'UseLetters' in places
    words = 'UseWords' in places
    words_text = (HERE / 'words.ns.in').read_text(encoding='ascii') if words else ''
    text += words_text
    slots = '  toList: ijWords, GiveWords: func() begin local f := toList; return call f with (GetUserConfig(\'inkReaderWords)); end,\n'
    for mark, value in (('@WORDSLOTS@', slots), ('@TAKE@', '      if want and r >= 0 then :GiveWords();\n')):
        text = text.replace(mark, value if words else '')
    top = 228 if mine else 182
    text += (HERE / 'letters.ns.in').read_text(encoding='ascii') * mine
    for mark, value in (('@MINE@', '_proto: ijMine, ' * mine), ('@OWN@', ", 'useBox, ijUse, 'writtenView, ijWritten], useBox: nil, writtenView: nil" if mine else ']'),
                        ('@GIVE@', '      if want and r >= 0 then :GiveLetters();\n' * mine), ('@CLOSE@', '      :CloseLetters();\n' * mine),
                        ('@LINES@', ', ijUse, ijMyLetters, ijWritten, ijAsk' * mine + ', ijList, ijListAsk' * words),
                        ('@HIGH@', str(top + 34 if words else 228 if mine else 204)), ('@WTOP@', str(top)), ('@WBOT@', str(top + 16)), ('@WASK@', str(top + 1)), ('@WASKB@', str(top + 15)), ('@ROOM@', '514')):
        text = text.replace(mark, value)
    for name, place in places.items():
        text = text.replace('@%s@' % name, str(place))
    return text


def package(code, places, network, **trial):
    """==> the package's bytes."""
    with tempfile.TemporaryDirectory() as tmp:
        for name, data in (('join.bin', code), ('network.bin', network),
                           *((n, (HERE / n).read_bytes()) for n in ('icon-bits.png', 'icon-mask.png', 'icon-prefs.png'))):
            (Path(tmp) / name).write_bytes(data)
        build = hashlib.sha256(code + network).hexdigest()[:8]      # (which reader a sent word was read by)
        part = Source(script(places, build, **trial), tmp).value('part')
    return pack(part, NAME, "The ink reader's contributors", 'Ink Reader', VERSION, DATE)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--network', required=True, type=Path)
    ap.add_argument('--einstein', action='store_true')
    ap.add_argument('--no-letters', action='store_true')
    ap.add_argument('--no-user-words', action='store_true')
    ap.add_argument('--clang', default=os.environ.get('CLANG', 'clang++'))
    ap.add_argument('--linker', default=os.environ.get('LLD', 'ld.lld'))
    ap.add_argument('--test', type=int)
    ap.add_argument('--end', choices=ENDS, default='stay')
    ap.add_argument('--space', type=int, choices=range(10), default=-1)
    ap.add_argument('-o', '--output', type=Path)
    a = ap.parse_args()
    try:
        network = a.network.read_bytes()
    except OSError as e:
        sys.exit('build.py: %s' % e)
    if network[:8] != b'NINK\0\0\0\6' :
        sys.exit('build.py: not a small network (tools/small_model.py)')
    clang = shlex.split(a.clang)
    expected = test_sum(clang, network)
    code, places = machine_code(clang, shlex.split(a.linker), a.einstein, expected, a.test is not None, not a.no_letters, not a.no_user_words)
    try:
        data = package(code, places, network, test=a.test, end=a.end, space=a.space)
    except ScriptError as e:
        sys.exit('build.py: app.ns.in: %s' % e)
    out = a.output or ROOT / 'build' / ('InkReader-einstein.pkg' if a.einstein else 'InkReader.pkg')
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print('build.py: %d bytes of code, %d in all -> %s' % (len(code), len(data), out))


if __name__ == '__main__':
    main()
