# Quick ideas: tried, and next

A working page, begun 26 December 2026, so that any session can go on from here. The reader seems to be on a plateau, and the aim is ideas that can be tested in an hour or so
and then kept or thrown out. The best so far is [a second look with the writer's own letters](#a-second-look-with-the-writers-own-letters): it is built, and nothing else here is.

## Where the mistakes are

Rosetta, the full-size reader (the general network) and the trained chooser together, on saved words:

| | Right | Wrong | Of those: a reader had it first, not chosen | among the guesses, lower | in no guess |
|---|---|---|---|---|---|
| The owner, 713 words | 661 | 52 | 24 | 12 | 16 |
| 30 other people, 1,764 words | 1,583 | 181 | 12 | 78 | 91 |

- Many words that are in no guess were half seen by both readers. For "lettuce" Rosetta had "lettace", for "vegetables" "ueytables", for "fence" "fnce"; the ink reader had other wrong words. The chooser can only pick a finished guess.
- **Small gains can no longer be seen.** With 52 mistakes left, 4 or 5 words more look the same as luck. The owner's words and the other people's 30 different words have both been used many times. New writing, kept aside for final checks, would help as much as a new idea.

## Tried on 26 December

| Idea | The owner (713) | Others (1,764) | Verdict |
|---|---|---|---|
| **Mark doubtful words:** the chooser's best guess is hardly ahead of its second | the least sure 10% hold 32 of 52 mistakes | 10% hold 102 of 181 | **Keep.** It reads no more words, but shows where to look |
| **Two halves make a whole:** every listed word scored by the ink reader's letters and by its likeness to Rosetta's spellings | At weights up to 1: 662 to 665 (from 661); 6 to 8 mended, 2 to 7 spoilt | 1,589 to 1,595 (from 1,583); 18 to 26 mended, 10 to 15 spoilt | Undecided. Trusted more, it spoils easy words ("the" to "Me") |
| **The word's shape:** count the pen's ups and downs, crossings of the middle, sideways turns, curving and strokes, and compare with what each guess's letters should give | 660 (from 661); 2 mended, 3 spoilt | 1,600 (from 1,583); 19 mended, 2 spoilt | **Promising for others**, nothing for the owner. [More](#the-words-shape) |
| **Page memory:** a word already written on the page is likelier | 1 mended, 1 spoilt | not a fair test: the same words again and again | Out |
| **Tidy the strokes:** late dots and bars put back where they belong before reading | the reader alone: 0 mended, 8 spoilt | 4 mended, 11 spoilt | Out: the network has learned late strokes |
| **Rosetta's letter scores:** every listed word scored through Rosetta's own pieces and letters | 666 at best (from 662), under that when trusted much; weight picked on the other writings: 660 to 664 | not run | Out: [see below](#tried-rosettas-letter-scores) |
| **A second look with the writer's own letters:** the guesses drawn in them and compared with the ink, now with the likeliest listed words among the guesses | 674 (from 662), the weight picked on the other writings; 13 mended, 1 spoilt | 1,628 (from 1,576); 74 mended, 22 spoilt | **Keep: the best yet.** [More](#a-second-look-with-the-writers-own-letters) |
| **The writer's own alphabet**, as first tried | small gain | large gain | Put aside: [The written alphabet](written-alphabet.md) |

Tried earlier and not worth repeating: reading a word several times and voting, averaging networks, more of the owner's writing, telling the network letter sizes ([In depth](in-depth.md#what-did-not-work)).

### The word's shape

An old idea, from before networks could read letters. What each letter adds to each count was learned from 6,000 made-up words in UJI's letters, 53 numbers a count, so it needs hardly any room or time. The writer's own usual difference
is taken off first, from their words as already read (all of them here; a real program would only have the earlier ones). A guess loses 0.1 for each squared step it is out.

- Weights from 0.03 to 0.8 were tried on these same words, and the others' are only 30 different ones, so the gain is probably less than it looks. At 0.2 it was +13 for others and -6 for the owner; from 0.4 it harms the owner clearly.
- *Next test:* other writers' words not used here (the put-together `aside` set), at 0.1 only. *Keep it if* it mends at least three for each it spoils there. Half an hour at most.

## A second look with the writer's own letters

**The idea** (the owner's). "son" or "sun"? When a letter of the chosen word scores low, look again at that letter and those beside it, and compare them with the letters the writer once wrote for us.

**Is the worst-scoring letter the wrong one?** Mostly. In 46 misread words it was a wrong one in 36 to 38, by three different scores; by luck it would be 22. But right words have weak letters too: a limit that catches half of the misread words also marks about one right word in ten.

**The second look** (the owner's 713 words; settings picked on the other writings, so nothing is scored by its own settings):

| | Right (from 662) | Mended | Spoilt |
|---|---|---|---|
| Only the likeliest listed words added, no second look | 665 | 4 | 1 |
| The doubtful letter and its neighbours, against the owner's letters | 668 | 9 | 3 |
| The network reads that stretch again by itself | 667 | 8 | 3 |
| **The whole word drawn in the owner's letters** | **674** | **13** | **1** |

- Whole words do better than the doubtful stretch alone. Looking only at words with a weak letter gave no more either (675 at best, against 677 for all words), so the weak letter can save time but does not add accuracy.
- Any weight from 20 to 60 gives 673 to 677 for the owner. At 50 the owner's own letters give 677 and another person's 661, so it is the hand that counts.
- Others, run once at weight 50, taken from the owner's words: 1,576 to 1,628; 16 of the 30 writers better, 2 worse. With another person's letters 1,594.
- It does more than the [first trial](written-alphabet.md) (+5 for the owner) with the likeliest listed words added, a heavier weight (50, not 20), more guesses drawn, and both samples of each letter used in a fixed way. Which of these did most was not tested.

**Take care.** The owner's gain is mostly in the oldest writing: at weight 50, 9 of `learn`'s 226 words, 5 of `boox`'s 318, 1 of `note4`'s 63 and none of `note5`'s 106. Both groups' words have been used many times. New writing must confirm it.

**Rosetta's letter scores are not needed.** They helped to pick the listed words in the table above. Without them, the weight picked on the other writings: 677 with the likeliest listed words (16 mended, 1 spoilt), and 672 with only the guesses the two readers have (11 and 1).

**Built (part 1):** `full/InkLetters.cpp`, and a last, optional argument of `ChooseInkGuess`. Only the readers' own guesses, whole words, weight 40, chosen for the owner's words and then used for the others:

| | Before | With the letters | Mended | Spoilt |
|---|---|---|---|---|
| Full-size reader, the owner (713) | 662 | 672 | 11 | 1 |
| Full-size reader, others (1,764) | 1,576 | 1,617 | 57 | 16 |
| Small reader with the trained chooser, the owner; Python only | 656 | 667 | 12 | 1 |
| Small reader with the trained chooser, others; Python only | 1,512 | 1,559 | 58 | 11 |

The C++ chooses as the Python does in all but 1 of the 2,477 words. It takes 0.2 to 0.4 ms for a middling word on the laptop, under 3 for 95 in 100 and 9 at most. The owner's alphabet is a file of 73 KB. Points of a letter may be thinned at 1/256 of an x-height, not at 1/64: that lost a word.

*Next:*

1. **newton-re:** built: the checkbox, My Letters and the letters' file. Through its own `ChooseWord` the owner's words go from 667 to 674 (9 mended, 2 spoilt); it shows the chooser fewer guesses, and mends words of its own. The time on the Boox is still to be measured.
2. **A trial on new writing** with the owner's alphabet: a first note on the Boox (2026-12-26), 115 readings, 104 of them whole words. Right but for capitals and marks: 94 without the letters, 95 with ("mis" for "is"), none spoilt. Still wrong: "sun" read as "son" twice, "fall" as "fell" though both readers had "fall" first, "go" as "9°", "work" as "cook" and "works" as "Looks" (neither reader had them among its guesses: part 2's case). Rosetta's and the reader's choice took 1 ms in the middle, 12 at most for 95 in 100, 53 at most. One note is too little to judge by. A second note with 4 and 5 below built in: 85 of 89 whole words right on the Boox. Replayed on a computer: 82 without the letters, 82 with, 84 with the extra words too ("vegetables", "eat"), none spoilt. Wrong: "ve" as "re", "livery" as "very", "garden" as "baron", "So," as "50s". The choice took 1 ms in the middle on the Boox but 67 for 95 in 100 and 80 at most: long words reach the 60 ms limit, some eight times slower than the computer. Since then the comparing goes diagonally, several steps at a time (2.2 times as fast, the same answers), and hopeless repairs are left sooner; a third note on the Boox took 33 ms for 95 in 100 words, one word 81, and 67 of 69 were right. It also had "hoght" as "hO9ht" and "Aflower" as "Af1ower": drawn, a digit can be more like the ink than the writer's own letter, so the letters may no longer pick a guess with a digit (owner still 680, ISGL 1602 to 1607).
3. **The package, for real Newtons and Einstein:** the same checkbox and page. Its reader uses whole numbers only, the letters would be in the Newton's own storage, and its chooser is the older one: it needs the trained one, or a weight of its own. Code, letters and help as small as they can be made. **Built, 2026-12-27:** the drawing and comparing in whole numbers (`package/letters.inc`) and the choosing; the owner's 660 of 713 became 672, 30 others' 1,449 of 1,764 became 1,520, with the package's older chooser and the weight 12. It has run in Einstein, not yet on a real Newton.
4. **Part 2, the likeliest listed words** as more guesses: tried on copies in C++ (2026-12-26), works, **now built in** (`WordsLikeInk` in `full/InkReader.cpp`, the last argument of `ChooseInkGuess`). When the two readers' first words differ, the listed words within two slips of any guess are scored by the reader's own letter chances; the best three may win only by the writer's letters, at their usual weight, and none are offered beside a "?" or "!" (its ink passes for a letter). The owner's 713 words: 674 to 680 (+6 -0) as built; the ISGL writers: 1587 to 1602 of 1764 (+18 -3). The new note: no change; "work" and "works" need more weight, which spoils other words. As built the lookup takes about 1.4 ms on a computer, for a doubtful word; not timed on the Boox.
5. **A digit and a degree sign alone** ("9°") gives way to a common word the reader is sure of and Rosetta has near ("go"): mended the one in the note, changed none of the saved words, which may have no such case. Built in too (`IsWordForDegree`, `package/rules.inc`); in the package too since 27 December.
6. **Not worth it: a word both readers have first always standing** ("fall", chosen as "fell"): from four letters on, +1 -1 for the owner and +0 -6 for ISGL.

## Tried: Rosetta's letter scores

**The idea.** Rosetta cuts the ink into pieces that may be letters, in several ways, and a small network gives each piece a chance for every character. Only finished words come out. With the letters' scores the two readers could vote letter by letter.

**What was done** (26 December, the owner's 713 words, about half an hour). For each listed word the cheapest way through Rosetta's pieces that spells it, taken off the word's value in the chooser. The start was 662, with the chooser as it is now.

| | Right | Mended | Spoilt |
|---|---|---|---|
| Only the likeliest listed words added to the guesses, no letter scores | 665 | 5 | 2 |
| With the letter scores, the best of 60 settings | 666 | 9 | 5 |
| With them, the weight picked on the other writings | 660 to 664 | 5 to 7 | 3 to 9 |
| "Two halves", from the same start | 667 | 6 | 1 |

It had to give 8 more, with three mended for each spoilt. It gives 4 at best, no more than "two halves", so by the rule set beforehand it is out, and the other people's words were not run.

**Why.** The scores are good: with how common a word is they pick the right one oftener than Rosetta does (576 against 516 of 687, though from guesses the ink reader helped to find). But they mostly say what the chooser knows already.
Of 34 wrong words with the right one on offer they favour the right one in 18 and the wrong one in 11, and seldom by enough. Trusted more, they spoil words that were right.

**Not tried:** the letters below Rosetta's ten best for each piece, which `CharModifyProbs` throws away, and teaching the chooser its weights again with this as one more fact. Neither looks likely to change the verdict.

**Worth keeping:** Rosetta can read saved strokes outside the OS. newton-re's `rosettacalls` read all 713 in under four seconds; Einstein took about 15 minutes for 1,800. With `--net` it writes every piece with its chances, so newton-re needed no change.
Its first reading is the saved one for 94% of the words the Boox wrote and three in four of the older `learn` set. The rest differ because Rosetta adapts to the hand from word to word, and the saved words leave some out.

## Other quick ideas, in this order

1. **Mark doubtful words in newton-re.** It has a dotted underline for "Suggest for the word before". Use it when the best guess is hardly ahead of the second. *Test:* a page of everyday writing; keep it if about half of the marked words are really wrong and the marks do not annoy. About one word in ten would be marked.
2. **Spend more only on doubtful words.** Six in ten mistakes are in the least sure tenth, so a slow check there costs little: a larger network, or the drawing check of the written alphabet. *Test:* run any second reader on those words only; throw it out if it mends fewer than three for each it spoils.
3. **Learn how Rosetta misspells.** "Two halves" used a hand-made list of letters that look alike, and called every other slip equal. Rosetta's readings of the 1,783 study words, by other people than those scored, can give the real cost of each slip. *Test:* minutes, with the saved scores. The letter scores were no better, so expect little.
4. **A reader that looks at the picture,** not the pen's path: it should make other mistakes. *Test first:* how many of the 52 and 181 any ready-made picture reader gets right. If few, do not build one. Days, if built.
5. **Consistency training** ([CR-CTC](https://arxiv.org/abs/2410.05101)): the network sees two altered copies of each word and learns to answer both alike. No cost when reading. Not quick: it is a full training, twice for a fair test.

6. **A small judge for each pair that is often confused** ([IBM, 1990](https://patents.google.com/patent/US5005205)): a and u, r and v. It is asked only when the two best guesses differ in just that letter. *Test first:* count how many mistakes are of this kind; under a third, drop it.
7. **Writing as two swings** ([Singer and Tishby, 1993](https://papers.neurips.cc/paper_files/paper/1993/file/795c7a7a5ec6b460ec00c5841019b9e9-Paper.pdf)): joined writing as an up-and-down and a sideways oscillation, with a few changes of size and timing. A tiny second reader that should make other mistakes. Days, and a long shot.
8. **Teach the network to be less abrupt** ([label priors, 2024](https://arxiv.org/abs/2406.02560)): it now names a letter at one or two steps and says "no letter" elsewhere. Spread out, its letters could be lined up with Rosetta's pieces. The paper shows better timing, not better reading. A training, so only if Rosetta's letter scores prove useful.

## A new page of writing

It would be a clean test for all of these. About 300 words to copy, with names, numbers and punctuation; "Log handwriting" on; nothing corrected; two or three pages on different days.
Keep it for final checks, and do not choose settings by it. The text to copy has still to be written.

## Where things are

Outside this repository, as they hold people's handwriting: the owner's folder of trials.

| | |
|---|---|
| `quick-ideas/` | today's scripts: `halves.py` (scores all listed words; about 20 minutes for everything, five at a time) and `look.py owner` or `isgl` (the figures above, in seconds); `humps.py` and `humpslook.py`, the word's shape (under a minute) |
| `quick-ideas/letters/` | Rosetta's letter scores: the scripts, and a README on running them |
| `quick-ideas/weak/` | the second look: the scripts, their results, and a README |
| `chooser3/` | the trained chooser in Python (`chooser.py`), its weights, and `endtoend.py`, which scores newton-re's own code |
| `rosetta-free1-20261226/` | Rosetta's and the reader's saved readings: `large-*.pickle` (the owner's and put-together words), `isgl-free1.pickle` (30 other people); `isgl.sh` wrote words into Einstein |
| `rosetta-study-20261226/` | Rosetta's readings of the study words |
| `alphabet-test/` | the written alphabet's scripts and results |
| `ideas/` | longer notes, among them what earlier rounds looked up |

The figures are from the chooser's weights of 26 December, before the rules by which some of Rosetta's guesses stand unweighed. Take the baseline again before comparing anything with it.
