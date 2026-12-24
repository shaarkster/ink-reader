# Rosetta + Ink, a package for Newtons

Rosetta reads a word, the small ink reader reads the same strokes, and the
likelier word goes first. The icon "Rosetta + Ink" in Extras has one switch.
It is off until you switch it on, and then stays on after a restart.

    python3 package/build.py --network small-model.bin [--einstein]

`--einstein` leaves out instructions the Einstein emulator does not have.
The package is `InkReader:cmrichmond`, version 1. Delete the one a Newton has
before you install another of the same version.
`build.py` lists the other options.

## Log handwriting

For finding out why a word was misread. While this is ticked, each word's
strokes, both readers' guesses and the word chosen go to a soup,
`InkReader:cmrichmond` on the default store, within about three seconds. It
keeps the newest 300 words. It is off after a restart; the words stay until
the package is deleted.

    python3 tools/read_log.py einstein.flash -o words

reads it from Einstein's store, which may be in use. **It logs passwords too**,
and a store erases late: what is deleted can be found in its bytes for a while.

## Where it works

| | |
|---|---|
| Einstein, with the US 2.1 ROM (717006) | works |
| newton-re | **does not work**: switched on, it stops at an address of Apple's ROM. newton-re has the full-size reader built in |
| a real MessagePad 2100 | not tried |

It uses addresses of that one ROM, and the word lists in it. They are checked
first, the lists to the last byte; if anything is not as expected, nothing is
changed.

## How it works

- The words are Apple's own, read where they lie in the ROM: about 73,800 in
  three lists. The package holds none of them, and is 124 KB.
- Rosetta hands each word's guesses over through one pointer. `Hook`
  (`join.cpp`) goes in there: guesses in, the better order out.
- `choose.inc` picks the word, from Rosetta's scores, the ink reader's, and
  how common a word is.
- Rosetta is not questioned when its word is listed, likely, and no other is
  near it: 64 of 226 words in our test, all of them right.
- Three repairs came from a writer's own mistakes, each for one word so far:
  an ending nobody writes (`;"`) counts against a guess, a degree sign has F
  or C after it if Rosetta offers one, and a long word may be less sure. Of 517
  words none that was right was lost.
- What Rosetta leaves as ink, or takes for a number, becomes the ink reader's
  word only if that is sure of it: four letters and a chance of e^-4, or two
  letters and e^4.25. Of 36 drawings and 400 numbers none passed.
- Words Rosetta took for one are cut at the gaps ("water on"), if Rosetta's guess is
  no listed word, the ink reader reads the whole very badly (under e^-8) and
  every piece well (over e^1, two letters or more). So "a" and "I" are not cut off.
- Where Rosetta's first guess has a degree sign it stands: the ink reader has none.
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
