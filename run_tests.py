#!/usr/bin/env python3
"""Test it all.

Purpose
    test_tools.py; the readers' own tests, compiled with the compiler's
    undefined behaviour checks; and the package built, for a Newton and for
    Einstein, from the tests' tiny network.
Output
    A line a step; the whole output of a step that fails; status 0 if all
    passed.  What cannot be tried for want of a program is said.
Invocation
    python3 run_tests.py [--clang clang++] [--linker "ld.lld"]
"""
import argparse, concurrent.futures, os, shlex, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CHECKED = '-std=c++17 -O1 -fwrapv -Wall -Wextra -Werror -fsanitize=undefined -fsanitize-trap=undefined'.split()


class Failed(Exception):
    pass


def step(name, *command):
    try:
        r = subprocess.run(command, cwd=HERE, timeout=120, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        out, status = r.stdout.decode('utf-8', 'replace'), r.returncode
    except subprocess.TimeoutExpired as e:
        out, status = (e.stdout or b'').decode('utf-8', 'replace'), 'no end after %d s' % e.timeout
    if status != 0:
        raise Failed('%s\nFAILED: %s (status %s)' % (out, name, status))
    print('passed: ' + name, flush=True)


def together(*jobs):
    """The jobs side by side; the first failure ends the tests, once all are done."""
    with concurrent.futures.ThreadPoolExecutor() as pool:
        for done in [pool.submit(*job) for job in jobs]:
            done.result()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--clang', default=os.environ.get('CLANG', 'clang++'))
    ap.add_argument('--linker', default=os.environ.get('LLD', 'ld.lld'))
    a = ap.parse_args()
    clang, linker = shlex.split(a.clang), shlex.split(a.linker)
    jobs = [(step, 'the tools and the package builder', sys.executable, 'test_tools.py')]
    if not shutil.which(clang[0]):
        together(*jobs)
        print('not tried: the readers and the package (no %s: --clang)' % clang[0])
        return
    with tempfile.TemporaryDirectory() as tmp:
        def reader(name, folder, *others):
            program = os.path.join(tmp, name)
            step(name + ' compiled', *clang, *CHECKED, '%s/test_%s.cpp' % (folder, name), '%s/%s.cpp' % (folder, name), *others, '-o', program)
            step(name, program, tmp)

        def package(name, *options):
            step('the package for ' + name, sys.executable, 'package/build.py', '--network', os.path.join(tmp, 'small-model.bin'),
                 '--clang', a.clang, '--linker', a.linker,
                 '-o', os.path.join(tmp, name + '.pkg'), *options)
        together(*jobs, (reader, 'InkReader', 'full'), (reader, 'InkChooser', 'full'),
                 (reader, 'InkLetters', 'full', 'full/InkReader.cpp'), (reader, 'SmallReader', 'small'))
        choose = os.path.join(tmp, 'choose')
        step('the choice compiled', *clang, *CHECKED, 'package/test_choose.cpp', 'small/SmallReader.cpp', '-o', choose)
        step('the choice', choose)
        if not shutil.which(linker[0]):
            print('not tried: the package (no %s: --linker)' % linker[0])
            return
        together((package, 'a Newton'), (package, 'Einstein', '--einstein'), (package, 'a Newton, without letters', '--no-letters'))


if __name__ == '__main__':
    try:
        main()
    except Failed as e:
        sys.exit(str(e))
