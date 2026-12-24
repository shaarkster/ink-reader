# Ink Reader, a package for Newtons

Rosetta reads a word, the small ink reader reads the same strokes, and the
likelier word goes first. The settings are a page in the Newton's Prefs, which
the icon "Ink Reader" in Extras opens too. Reading is off until you switch it
on, and then stays on after a restart.

    python3 package/build.py --network small-model.bin [--einstein]

`--einstein` leaves out instructions the Einstein emulator does not have.
The package is `InkReader:cmrichmond`, version 1. Delete the one a Newton has
before you install another of the same version.
`build.py` lists the other options.

## Log handwriting

For finding out why a word was misread. While this is ticked, each word's
strokes, both readers' guesses and the word chosen go to a soup,
`InkReader:cmrichmond` on the default store, within about three seconds. It
keeps the newest 300 words. It is off after a reset, but not after the Newton
was only switched off; the words stay until they are copied (below) or the
package is deleted.

    python3 tools/read_log.py einstein.flash -o words

reads it from Einstein's store, which may be in use. **It logs passwords too**,
and a store erases late: what is deleted can be found in its bytes for a while.

**Send words...** lists what is logged, the newest first. The words that have
something written beside them, and if wished the word before and after each, go
into the Notepad as text, and then the whole log is deleted. The log stands
still while the list is open. The same program reads the note's text, and says
what was meant; `Tell` in `app.ns.in` describes the lines:

    python3 tools/read_log.py note.txt -o words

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
  three lists. The package holds none of them, and is about 140 KB.
- Rosetta hands each word's guesses over through one pointer. `Hook`
  (`join.cpp`) goes in there: guesses in, the better order out.
- `choose.inc` picks the word, from Rosetta's scores, the ink reader's, and
  how common a word is. What is known of the mistakes of both, the rules
  below, is in `rules.inc`, and `cut.inc` cuts words Rosetta joined: newton-re
  uses these two files as well, with the full-size reader.
- Rosetta is not questioned when its word is listed, has the best score there
  is, and no other is near it. (With a score up to 100 let through, 14 of
  1,900 words went wrong for it.)
- Decades ("60s", "'50s", "1980s", from 1700 to 2099) count as listed words,
  and the ink reader expects an s after such a number: "19705" becomes
  "1970s". A lone digit of Rosetta's becomes "I" if the ink reader is as good
  as sure of it.
- On 1,801 words by four writers the ink reader never learned from, kept back
  until the choice was made: Rosetta alone 61% right, the package before these
  rules 83%, with them 85%, and with a network that also practised on extra
  numbers 87%.
- Three repairs came from a writer's own mistakes, each for one word so far:
  an ending nobody writes (`;"`) counts against a guess, a degree sign has F
  or C after it if Rosetta offers one, and a long word may be less sure. Of 517
  words none that was right was lost.
- What Rosetta leaves as ink, or takes for a number, becomes the ink reader's
  word only if that is sure of it: four letters and a chance of e^-4, or two
  letters and e^4.25. Of 36 drawings and 400 numbers none passed. A number
  Rosetta itself hardly believes (a score of 400 or worse, `#00.` for "too.")
  gives way to three letters and e^-4. Of 757 first guesses without a letter
  no right one was lost.
- Words Rosetta took for one are cut at the gaps ("water on"), if Rosetta's guess is
  no listed word, the ink reader reads the whole badly (under e^-4.5) and
  every piece well (over e^1, two letters or more). So "a" and "I" are not cut off.
  Of 3,756 single words 2 were cut, both misread before; of 728 numbers and
  360 drawings none.
- Where Rosetta's first guess has a degree sign it stands: the ink reader has none.
- The reader counts again only what changed by more than 1/32 since the move
  before (`STILL`). Of 226 words, right alone / with Rosetta: exact 214 / 213,
  1/32 213 / 214, 1/16 210 / 212, 1/8 205 / 207.

## Still missing

- **It does not know a password field from another.** What is written there is
  read as well, and the last eight words, passwords too, stay in memory for the
  tests to look at (nothing shows them). To be mended before any release.
- It must stay on the internal store: pull out a card it runs from, and its
  code is gone with it.
- It cannot learn the writer's hand, read words Rosetta left as ink, or join a
  word Rosetta has split.
