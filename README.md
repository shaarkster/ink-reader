# The ink reader

A small reader of handwritten words. It follows the pen's movements, not a
picture, and reads a whole word at once, on the device itself. It was made to
help Rosetta, the Apple Newton's own handwriting reader.

- [About the ink reader](docs/about.md): what it is and why, for everyone.
- [In depth](docs/in-depth.md): how it works, what was tried, how well it reads.
- [User guide](docs/user-guide.md): the package "Ink Reader", what to expect of
  it, and how to send in misread words.
- [The package for Newtons](package/README.md): how it is built and how it works.

## Status

The ink reader is **experimental**. It is a hobby project, not a commercial product: it is
provided as is, without any warranty (see the [licence](LICENSE)), and there is
no promise of support. Reports are welcome, and are looked at as time allows.

## Two readers, for now

| | full-size (`full/`) | small (`small/`) |
|---|---|---|
| Numbers | decimals | whole numbers only |
| Reads the ink as | curves, some 13 a word | the same curves (`small/curves.inc`) |
| Network | 983 KB | 74 KB, nearly all its weights -1, 0 or 1 |
| Used by | newton-re, built in | the package for Newtons |
| Can learn the writer's hand | yes | no |

They read about equally well, and share what is known of Rosetta's mistakes
and their own (`package/rules.inc`, `package/cut.inc`). One is to take the
other's place later: the small one, if it is fast enough everywhere. New work
goes into it where it can.

## What is not here

A network for the small reader, and any words. The full-size reader's
network is here (`network/model.bin`): a general one, which has practised no
one person's hand. Nor has the package's present one, which learned from
[public collections only](package/CREDITS.txt). The small reader uses the word lists in the Newton's own ROM
(US 2.1, 717006), which every Newton it is for has. On a computer
`readsmall` takes that ROM as a file, `rom.bin`, which newton-re's
`extract_rom.py` makes, or a list of your own, as the full-size reader does; its
bonuses can only be 0, 1.5, 3 and 4.5. The tools that make the
networks and that list are here.

## Build and test

The readers need a C++17 compiler and nothing else:

    cmake -S . -B build/host && cmake --build build/host && ctest --test-dir build/host

Everything, the package too, with clang and LLVM's linker (tried with clang 18)
and Python 3.9 or later:

    python3 run_tests.py [--clang clang++] [--linker ld.lld] [--qemu qemu-system-arm]

With QEMU it also runs the small reader as a Newton's processor would, and
wants the same answers as on this computer.

## Use it

    python3 tools/full_words.py my-words.txt -o words.tsv      # "word<TAB>bonus" lines
    python3 tools/full_model.py my-model/ -o ink-model.bin     # needs PyTorch
    python3 tools/small_model.py my-model/ -o small-model.bin
    build/host/readink network/model.bin words.tsv word.strokes      # or your ink-model.bin
    build/host/readsmall small-model.bin words.tsv word.strokes      # or rom.bin

A `.strokes` file has a line for each point, `x y ms flag`: flag 0 the pen
down, 1 moved, 2 up. In a program, use `full/InkReader.h` or
`small/SmallReader.h`.

## What is here

| | |
|---|---|
| `full/`, `small/` | the two readers, each with its test and a command to try it; `full/InkChooser.h` chooses between Rosetta's guesses and the full-size reader's, and `full/InkLetters.h` compares close ones with the writer's own letters |
| `network/` | the full-size reader's general network, and [what it learned from](network/CREDITS.txt) |
| `package/` | the package: the join with Rosetta, its script, its builder, and [what its network learned from](package/CREDITS.txt) |
| `newton/` | a NewtonScript compiler and package writer, in Python; from the [Writing Collector](https://github.com/shaarkster/writing-collector), with `try` added |
| `tools/` | make the networks and a word list; read the package's log and its notes |

MIT License; the network learned from data whose authors must be credited: see [the credits](CREDITS.md).
