# Rosetta + Ink, a package for Newtons

Rosetta reads a word, the small ink reader reads the same strokes, and the
likelier word goes first. The icon "Rosetta + Ink" in Extras has one switch.
It is off until you switch it on, and then stays on after a restart.

    python3 package/build.py --network small-model.bin --words small-words.bin --number 1 [--einstein]

`--einstein` leaves out instructions the Einstein emulator does not have.
`build.py` lists the other options.

## Where it works

| | |
|---|---|
| Einstein, with the US 2.1 ROM (717006) | works |
| newton-re | **does not work**: switched on, it stops at an address of Apple's ROM. newton-re has the full-size reader built in |
| a real MessagePad 2100 | not tried |

It uses addresses of that one ROM. They are checked first; if anything is not
as expected, nothing is changed.

## How it works

- Rosetta hands each word's guesses over through one pointer. `Hook`
  (`join.cpp`) goes in there: guesses in, the better order out.
- `choose.inc` picks the word, from Rosetta's scores, the ink reader's, and
  how common a word is.
- Rosetta is not questioned when its word is listed, likely, and no other is
  near it: 64 of 226 words in our test, all of them right.
- The reader counts again only what changed by more than 1/32 since the move
  before (`STILL`). Of 226 words, right alone / with Rosetta: exact 214 / 213,
  1/32 213 / 214, 1/16 210 / 212, 1/8 205 / 207.

## Still missing

- **It does not know a password field from another.** What is written there is
  read as well, and the last eight words, passwords too, stay in memory for the
  app's page to show. To be mended before any release.
- It must stay on the internal store: pull out a card it runs from, and its
  code is gone with it.
- It cannot learn the writer's hand, read words Rosetta left as ink, or join a
  word Rosetta has split.
