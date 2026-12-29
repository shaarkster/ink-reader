# The written alphabet: an idea put aside

The writer writes the alphabet once, and the reader uses those letters to check what it read. It was the owner's idea. It was tested on
26 December 2026, with good results for other people and small ones for the owner. **Since then the drawing has been built** for the full-size reader (`full/InkLetters.h`), with better settings and results: [Quick ideas](quick-ideas.md#a-second-look-with-the-writers-own-letters) has those and what comes next. This page has the first tests.

**Contents:** [Where it stands](#where-it-stands) · [The idea](#the-idea) · [Results](#results) · [What is not known](#what-is-not-known) · [How the check works, exactly](#how-the-check-works-exactly) · [Building it](#building-it) · [Where the tests are](#where-the-tests-are)

## Where it stands

Put aside, not dropped. For the owner the gain was about 5 words in 713, which may be luck, and it would take 1,000 to 2,000 more words of
everyday writing to know. For other people it looks worth much more, but there is nobody to try it with yet.

Take it up again when either is so:

- misread words are often close calls, "son" for "sun", with the right word among the guesses;
- other people use the reader, and it reads some of them badly.

Then begin at step 1 of [Building it](#building-it).

## The idea

The writer writes a-z, A-Z and 0-9, twice. Those letters can be used in three ways:

| | What it does | Verdict |
|---|---|---|
| **Draw it and compare** | The best few guesses are drawn in the writer's own letters. The one most like the ink gains by it. | The one to build first: simple, and the network is not touched |
| **Letter memory** | What the network makes of each letter is compared with what it made of the writer's own letters, before the word is chosen. | Best for people read badly; almost nothing for the owner. Later |
| **Learning** | The network's last layer practises on words put together from the letters. | Dropped: it helps others less than the memory does with the full-size reader, and did nothing or harm for the owner |

Drawing and comparing is one more clue for the chooser, not a way of learning a hand. It can only pick among the guesses there are.
It is separate from the learning that `LearnInkWord` does (`full/InkReader.h`), and the two have not been tried together.

## Results

Words read right with Rosetta and the trained chooser. In brackets, the range the true gain probably lies in.

| | Full-size: owner (713 words) | Full-size: 30 others (1,764) | Small: owner (713) | Small: 30 others (1,764) |
|---|---|---|---|---|
| As it was | 92.3% | 89.7% | 91.2% | 86.2% |
| Memory | -0.1 (-1.2 to +0.3) | +2.9 (+1.6 to +4.3) | -0.4 (-0.8 to 0.0) | +2.8 (+1.0 to +4.8) |
| **Draw and compare** | +0.7 (-0.6 to +1.4) | +2.1 (+1.1 to +3.3) | +1.4 (+0.5 to +4.1) | +2.4 (+1.3 to +3.6) |
| Someone else's letters drawn | +0.8 | +1.4 | +0.6 | +1.9 |
| **Both** | 93.8%, +1.5 (-0.2 to +2.8) | **94.9%, +5.2 (+2.8 to +7.7)** | 91.9%, +0.7 (0.0 to +3.0) | **91.9%, +5.7 (+3.5 to +8.0)** |
| Mended and spoilt by both | 18 and 7 | 103 and 12 | 12 and 7 | 112 and 12 |

The readers alone, without Rosetta:

| | Full-size: owner (1,143 words) | Full-size: others (1,831) | Small: owner (1,143) | Small: others (1,831) |
|---|---|---|---|---|
| As it was | 89.3% | 79.0% | 86.4% | 74.7% |
| Draw and compare | +1.3 | +4.4 | +2.3 | +6.7 |
| Both | 91.2%, +1.8 | 89.9%, +10.9 | 89.3%, +3.0 | 86.0%, +11.4 |

- Neither network had practised on the owner's hand or on these other people's.
- The people read worst gain most. With the full-size reader and the memory: +14.7 points for those under 70%, +2.8 for those over 85%.
- Without the reader's own score, comparing is much worse than reading (79% for the owner). It is a check, not a reader.

**Time.** On the Boox Note Mini C both checks add 1.2 ms to a word, 5.5 at most, beside 31 for reading it. Nearly all of it is drawing (0.26) and comparing (0.90).
On a MessagePad 2100 it was estimated at 0.1 to 0.16 seconds, drawing not counted. The package's own version of the check has since run on one: with it, reading and
checking a word together typically took 0.17 seconds.

## What is not known

- **Whether it holds for new people and ordinary pages.** The other people's words are 30 short ones, written again and again, perhaps at the same sitting as their letters. They have been used many times now: choose nothing more by them.
- **Joined-up writing.** The letters are drawn apart, so it may do harm there.
- **The chooser as it is now.** The scores are from a prototype with the chooser's weights of 26 December. When the weights or its rules change, score it again. The small reader has no weights of its own yet.
- **How much it helps on a real MessagePad.** It works there, but only one note has been written with it, and it changed no word of that ([results](../package/README.md#on-a-real-messagepad-2100)).

To find out about new people: three to five of them, one writing joined-up, each writing the alphabet twice and, on another day, a page copied from a known text.

## How the check works, exactly

1. Take the chooser's six best guesses, each with its value (`ChooseInkGuess`, the sum over its facts). Where one of Rosetta's guesses stands without being weighed, such as a date, stop here.
2. Draw each guess twice in the writer's letters, as it is spelt, 0.16 of an x-height between letters, not fuzzed. Letters written in empty boxes do not show their
   size or place on the line, so each is scaled and moved to where that letter usually stands: the middle top and foot of it in UJIpenchars2 (62 x 2 numbers; CC BY 4.0, already credited). A character with no sample is left out.
3. Turn the ink and the drawings into steps of 1/20 of the word's height, as for the network. A step is four numbers: its height in the word (0 to 2), its direction (two), and 1 if the pen was lifted for it.
4. Match the ink with each drawing by elastic matching: the cost of a pair is the distance between their four numbers, a diagonal move counts it twice, and the sum is divided by both lengths together. Keep the smaller of the two drawings' distances.
5. Choose the guess with the greatest **value - 20 x distance**. A guess that could not be drawn gets the largest distance among the six. The 20 was close to best for the owner and the others alike.

The letter memory, for later: 600 fuzzed practice words are made of the letters and read. At each letter's step the network's last hidden row (128 numbers, scaled to length 1) is kept, the newest 20 for each letter. In a new word,
at each step where "no letter" is under 0.95, the 4 nearest rows vote, weighted by e^(cosine / 0.05). Their vote takes 0.6 x (cosine of the nearest - 0.5) / 0.5 of the letters' share, between 0 and 0.6, before the beam search. It needs about 100 KB.

## Building it

Each step has something that must be true before the next is begun.

1. **Python first.** The tests picked one of the two samples of each letter at random. Make that fixed: the first drawing all first samples, the second all second ones. Try letters missing or badly written. *Go on if* the results stay within about 3 words of 713 and 9 of 1,764.
2. **Here, for the full-size reader.** A new `full/InkLetters` that loads and saves letters, and gives the distance from ink to a text; and in `full/InkChooser.cpp` a way to get the six best guesses with their values.
   *Go on if* without letters every saved word is chosen as before, damaged letter files are refused, and a very long word is skipped rather than slow.
3. **In newton-re.** The chooser there does not see the ink, so the reader must keep the last word's and answer how far each guess is. The letters go in a file only their owner can read; they are never logged or sent. The owner's alphabet is already written and can be used. *Go on if* no score falls and the other people's rises clearly.
4. **A trial in everyday writing,** switched on by a checkbox, with learning off. Log each word whose choice the check changed. *Keep it if* 15 of the first 20 that mattered were mended; by luck alone that happens 1 time in 50.
5. **Only then a page to write the letters on,** "My letters": a box for each character, twice, that can be cleared and written again, and a way to forget them all.

The small reader comes after that. It needs whole numbers only (the comparing has been tried so, the drawing has not), and the package still has the older chooser, whose values the 20 does not fit.

## Where the tests are

Not in this repository, because they use people's handwriting. The owner has them in the folder of trials, under `alphabet-test/` (its README says how to run each script; `together.py` and `togetherscore.py` give the
tables above, `speed/` the times), with a longer research note under `ideas/`. The other people's writing is from the ISGL collection.
