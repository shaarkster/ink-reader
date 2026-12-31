# Ink Reader, a package for Newtons

Rosetta reads a word, the small ink reader reads the same strokes, and the
likelier word goes first. The settings are a page in the Newton's Prefs, which
the icon "Ink Reader" in Extras opens too. Reading is off until you switch it
on, and then stays on after a restart.

    python3 package/build.py --network small-model.bin [--einstein]

`--einstein` leaves out instructions the Einstein emulator does not have.
`--no-letters` leaves out [My Letters](#my-letters), about 17 KB.
The package is `InkReader:cmrichmond`, version 1. Delete the one a Newton has
before you install another of the same version.
Give [CREDITS.txt](CREDITS.txt) with every copy: the network learned from data
whose authors must be credited.
`build.py` lists the other options. The same compiler also builds a small
program for this computer, which needs its C library.

## The self-test

Before it takes over from Rosetta, when you switch it on and after each
restart while it is on, Ink Reader reads a made-up word built into the package
and compares the answer, every guess and score, with the one this computer got
when it built the package (`selftest.inc`, `build.py`). The same: it switches
on, and you see nothing. Otherwise it stays off and says why:

- the answer is wrong, or the test stopped with an error (then up to some 60 KB of memory is
  not given back until a restart);
- there is not enough memory to try (it tries again after the next restart);
- the test never finished last time, because the Newton froze or was reset
  while it ran (tick the box to try again).

**What it does not see:** the Newton's own word lists (it reads with three
made-up words, so the lists in ROM are checked by their sum alone), the
Personal Word List, the comparison with My Letters, cutting joined words, and
damage to the parts of the network this word does not use (mostly letters it
cannot spell). A fault that shows only now and then may pass. Whether it catches the fault that
garbled words on a real MessagePad 2100 is not proved: that shows only on the
machine itself.

## Log handwriting

For finding out why a word was misread. While this is ticked, each word's
strokes, both readers' guesses and the word chosen go to a soup,
`InkReader:cmrichmond` on the default store, within about three seconds. It
keeps the newest 300 words. It is off after a reset, but not after the Newton
was only switched off; the words stay until they are copied (below) or the
package is deleted.

    python3 tools/read_log.py einstein.flash -o words

reads it from Einstein's store, which may be in use. **It may log passwords** ([which](#still-missing)),
and a store erases late: what is deleted can be found in its bytes for a while.

**Send words...** lists what is logged, the newest first. The words that have
something written beside them, and if wished the word before and after each, go
into the Notepad as text, and then the whole log is deleted. The log stands
still while the list is open. The same program reads the note's text, and says
what was meant; `Tell` in `app.ns.in` describes the lines:

    python3 tools/read_log.py note.txt -o words

## My Letters

**Use my letters to help check words** lets the writer's own letters help to
choose between close guesses. **My Letters...** is the page to write them on:
0-9, A-Z and a-z, each in two boxes. The small X in a box empties it. An
experiment, and off until it is ticked.

Each box is saved as it is written, in a soup of its own,
`InkReader letters:cmrichmond` on the internal store. **It stays when the
package is deleted**, so that a new version finds the letters: use **Forget...**
on the page first to be rid of them.

## The Personal Word List

**Experimental, and off until "Use my Word List" is ticked** on the page (kept as
`inkReaderWords` in the user configuration, which stays when the package is
deleted: a later version finds the box as it was). Then a word that is only on
the Newton's Personal Word List counts as a word, a little under one of the
built-in lists (-10), both in the ink reader's search and in the choice.

The words are added by hand: with Printing, the only way the ink reader works,
the Newton adds none itself, whatever "Add new words to Personal Word List"
says (the ROM's `AddAutoAdd`, 0x001aaee4, gives up while Rosetta reads). Words
that Cursive added earlier count like any other.

On 707 saved words by the owner, with the unusual ones of them listed, 7 more
were right and none spoilt; with 20 of Rosetta's misreadings listed as well, 7
and about 5. So a list with misread words on it does harm. In Einstein three
words of the owner's, read wrongly before, were right once they were listed.

The list is read where it lies, as Rosetta reads it: nothing is copied, so a
change counts from the next word. For each word, dictionary 31 is found in the
ROM's list of dictionaries (`gDictList`) and checked whole (`CheckUserList`);
missing, empty, over 32 KB or odd in any way, that word is read as without it.
Its bytes may move when memory is allocated, so their address is taken again
after every allocation and only offsets are kept. Nothing changes the list
during a word: the hook runs in the application task, as adding words does, and
calls no script and nothing that waits.

After a restart there is no list until the Newton loads it, as for Rosetta.
`build.py --no-user-words` leaves all this out.

## Where it works

| | |
|---|---|
| Einstein, with the US 2.1 ROM (717006) | works |
| newton-re | **does not work**: switched on, it stops at an address of Apple's ROM. newton-re has the full-size reader built in |
| a real MessagePad 2100, with the same ROM | works since 29 December 2026; [builds before that must not be used there](#on-a-real-messagepad-2100) |

It uses addresses of that one ROM, and the word lists in it. They are checked
first, the lists to the last byte; if anything is not as expected, nothing is
changed.

## How it works

- The words are Apple's own, read where they lie in the ROM: about 73,800 in
  three lists. The package holds none of them, and is about 150 KB. The writer's
  own can be read too ([above](#the-personal-word-list)).
- Rosetta hands each word's guesses over through one pointer. `Hook`
  (`join.cpp`) goes in there: guesses in, the better order out.
- `choose.inc` picks the word, from Rosetta's scores, the ink reader's, and
  how common a word is. What is known of the mistakes of both, the rules
  below, is in `rules.inc`, `cut.inc` cuts words Rosetta joined, and `inside.inc`
  makes capitals small inside a sentence: newton-re uses these three files as
  well, with the full-size reader.
- Rosetta is not questioned when its word is listed, has the best score there
  is, and no other is near it. (With a score up to 100 let through, 14 of
  1,900 words went wrong for it.)
- Decades ("60s", "'50s", "1980s", from 1700 to 2099) count as listed words,
  and the ink reader expects an s after such a number: "19705" becomes
  "1970s". A lone digit of Rosetta's becomes "I" if the ink reader is as good
  as sure of it.
- The reader takes each movement of the pen as one curve, some 13 a word, instead of
  some 130 short steps. By a count of ARM instructions a word takes 8 million, not 75, and
  55 KB of memory, not 227 (24 KB more while the curves are made). On a Boox Note Mini C, in
  Einstein, a word took 0.12 s, before 0.45 to 0.5. On a MessagePad 2100 it typically takes 0.15 s ([below](#on-a-real-messagepad-2100)).
- Beside Rosetta, before / with curves and the rules here: 1,764 single words by 30 others 1,524 /
  1,597 right; the owner's 713 saved words 672 / 669, with their capitals 655 / 653; 466 more in
  notes 429 / 428, with capitals 421 / 419; a fresh note of 71 words 62 / 62, with capitals
  59 / 61. The other figures below were measured with the reader before, unless they say otherwise.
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
  letters and e^3.5 for ink, e^4.25 for a number. Of 36 drawings none passed (with curves), nor of
  400 numbers. A number
  Rosetta itself hardly believes (a score of 400 or worse, `#00.` for "too.")
  gives way to three letters and e^-4. Of 757 first guesses without a letter
  no right one was lost.
- `letters.inc` lets the writer's own letters help: each close guess is drawn in
  them and laid over the ink, and one little worse but more like the ink is taken,
  if it is a listed word without a digit, and no rare one of two letters ("ot"). `letters.ns.in` is
  the page to write them on, and `UseLetters` takes them from its soup. In a trial outside the
  package, on the owner's 713 words 660 right became 672, on 1,764 by 30 others
  1,449 became 1,520. All letters written twice are 9 KB; about 27 KB
  more is borrowed while a word is chosen. By a count of instructions a guess
  takes a twenty-fifth of the time the reading does, and after 0.2 s no more are compared.
- Rosetta's own word stays if it is as good as sure of it and the ink reader reads
  nothing well (under e^-10; before curves e^-4): "AWOL" had become "took". Of 2,844 words 7 were
  mended, none spoiled.
- A capital inside a sentence becomes small (`inside.inc`) if the first letter is no taller
  than a small one beside the others (c, o, s, u, v, w and z, whose two forms are
  alike), or if the ink reader does not have the capital e^4 = 50 times likelier, and the word is
  listed with a small letter: "paris" is not, "mark" is, so a Mark may
  lose his capital. So does a word all in capitals, "OF", if the ink reader has it small;
  acronyms are not listed, and stay. Of one writer's 44 wrong capitals 23 were
  mended and 2 right ones spoiled, both after a period that was not read. A word Rosetta is sure of
  is not looked at. The package knows only the word before, in the same paragraph: a
  new line of a list there counts as the same sentence, and 11 of 137 right capitals
  would be lost in such places.
- Words Rosetta took for one are cut at the gaps ("water on"), if Rosetta's guess is
  no listed word, the ink reader reads the whole badly (under e^-4.5) and
  every piece well (over e^1, two letters or more). So "a" and "I" are not cut off.
  Of 3,756 single words 2 were cut, both misread before; of 728 numbers and
  360 drawings none.
  All pieces together may take three times the reading of the whole, no more.
- Where Rosetta's first guess has a degree sign it stands: the ink reader has none.
  Only a digit and the sign alone ("9°") give way, to a listed word the ink reader
  is sure of and Rosetta has near ("go").

## On a real MessagePad 2100

First tried on 29 December 2026, on one MessagePad, by its owner.

**What went wrong first.** Words came out as nonsense with impossible scores,
some were never finished, and the Newton froze with its busy sign showing. Of
21 words compared, none had the scores this computer gives for the same ink.
The same package was right in Einstein, and its code in QEMU.

**Why.** The code used the processor's 16-bit loads and stores (`ldrh`, `strh`,
`ldrsh`). The StrongARM has them, but it seems the Newton's memory, made for the
older ARM 610, takes only bytes and whole words;
[Acorn's RiscPC](https://mail-index.netbsd.org/port-arm32/2000/10/30/0003.html)
has the same limit. That is a conclusion, not something measured by itself: Apple's ROM uses none of
these instructions, and without them the fault was gone. Emulators do not show it.

**What was done.** On a Newton each 16-bit value is now two bytes (`TwoBytes`,
`small/SmallReader.h`), and `build.py` refuses a package with a 16-bit load or
store in it. **For any native code for these Newtons: avoid them**, and look at
what the compiler wrote, since it also makes them out of two single bytes.

**Since then**, three notes, 171 words, all logged:

- No freeze, and every word was finished. All 148 words the ink reader read had this computer's
  scores. (Two show 2.0 less in the log: the rule for odd endings, applied after reading.)
- A word it read typically took 0.15 s, nine in ten under 0.3 s; the longest, "recognition",
  0.6 s. (A scribble took 0.9 s.) With the letters of My Letters in use, typically 0.17 s.
- Of about 163 words whose meaning was clear, Rosetta's first guess was right for about
  139 (85%), the package's word for about 152 (93%), capitals not counted. About 13
  were mended and none was seen to be spoiled. In many of those still wrong, part of the ink was
  missing or Rosetta had split the word. Missing ink is probably this old Newton's screen: it was
  there before the package was.
- My Letters changed no word of the last note, the only one written with it. Played
  back on this computer over the words before, it would have mended two and spoiled none.

This is one person's writing, and notes without a text set beforehand: too little
for a general figure. The network had not practised on that hand, but some of the
rules (`rules.inc`, `inside.inc`) were set with that person's saved words.

## Still missing

- **It knows only the Newton's own kind of password line**, the one that shows dots.
  While the caret is in one, nothing is read or logged. A password written in an
  ordinary line of some other program is read like any word.
- It must stay on the internal store: pull out a card it runs from, and its
  code is gone with it.
- It cannot learn the writer's hand, or join a word Rosetta
  has split.
