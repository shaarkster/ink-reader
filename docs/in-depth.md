# The ink reader in depth

This is the longer story of the ink reader: how it works, where its ideas came from, what was tried, and how it has done on each device. For the short version, read [About the ink reader](about.md). For the programs, see the [README](../README.md).

It describes the ink reader as it was on 22 December 2026.

**Contents:** [In brief](#in-brief) · [How it began](#how-it-began) · [How it reads a word](#how-it-reads-a-word) · [How it learned](#how-it-learned) · [Rosetta + Ink](#rosetta--ink) · [Where the ideas came from](#where-the-ideas-came-from) · [What did not work](#what-did-not-work) · [How well it reads](#how-well-it-reads) · [Device by device](#device-by-device) · [Limits](#limits) · [Privacy](#privacy) · [What comes next](#what-comes-next) · [Credits and sources](#credits-and-sources)

## In brief

- The ink reader turns handwritten words into typed text, on the device, with no internet connection.
- It is a small neural network with a word list. The network takes about 1 MB.
- It works beside **Rosetta**, the Newton's own reader of printed handwriting. The pair is called **Rosetta + Ink**.
- In the 22 December test of 226 words, Rosetta alone read 152 correctly and the pair read 212. All of them were one person's handwriting.
- The pair also works on a real Newton from 1997, a MessagePad 2100, since 29 December 2026.
- The hope is that the ink reader can replace Rosetta one day, perhaps even there.
- It was written by the owner of this project working with **Claude Code**, Anthropic's AI programming assistant. The owner chose the goals, made the decisions, offered many of the ideas and wrote the test pages. Claude Code wrote the programs, ran the training and did the measuring.

## How it began

This project rebuilds the software of the Apple Newton so that it can run on modern devices. Rosetta was rebuilt with it. It reads careful printing well, but it struggles when letters join, and it leaves some words as ink.

In December 2026 the question was asked whether a small, new reader could do better.

| Date | What happened |
|---|---|
| 15 December | The first network is trained. With a word list it reads 130 of 154 test words. Rosetta reads 128. |
| 17 December | It runs inside the Newton software, first on a reMarkable tablet. Rosetta + Ink begins. |
| 20 December | Training starts again with free data, because the first set, BRUSH, did not allow commercial use. |
| 21 December | Real joined-up handwriting is added to the training. The free version now reads as well as the BRUSH one. |
| 22 December | Rosetta + Ink works as an add-on package in Einstein, with Apple's original Newton software. |
| 29 December | The package runs on a real MessagePad 2100. It freezes it at first; the cause is found and corrected the same day. |

## How it reads a word

![Four steps: your ink, pen movements as curves, the network's likely letters, and the word list.](ink-reader-steps.svg)

**1. It takes your ink.** Rosetta decides which pen strokes belong to one word. The ink reader receives those strokes in the order you made them.

**2. It turns them into curves.** The word is scaled to a standard height, so large and small writing look alike. Each movement of the pen, from one turn to the next, then becomes one smooth curve, some 13 a word. For every curve the reader notes where it starts and ends, how it bends, and whether a new stroke began. How fast you wrote makes no difference.

**3. The network suggests letters.** The network goes through the curves both forwards and backwards, so each part of the word is read with what comes before *and* after it. At every curve it says how likely each letter is, or that no letter has just been finished. It never cuts the word into separate letters, which is why joined writing is less of a problem.

**4. The word list settles it.** The reader follows the 32 most promising beginnings at once and compares them with a list of about 74,000 words. Common words get a small advantage. A word that is not on the list can still win if the ink is clear enough. The result is a short list of guesses, each with a measure of how sure the reader is.

### For the curious: the technical names

The network has three layers of a type called *bidirectional LSTM*, with 64 cells in each direction, and about 250,000 learned numbers. Each curve is given to it as nine numbers (a cubic Bézier curve). It is trained with a method called *CTC*, which lets it learn from whole words without being told where each letter begins. Step 4 is a *beam search*. The reader is written in plain C++ and needs no outside software.

## How it learned

A network learns by practice. It is shown a handwritten word, makes a guess, is told the right answer, and changes its numbers slightly. This is repeated hundreds of thousands of times.

**Practice words made from real letters.** Free collections of whole handwritten words are rare. So single letters written by 60 people were put together into words from everyday sentences.

**"Fuzzing".** Nobody writes a word the same way twice, so each practice word is changed at random. It may be slanted, stretched or bent, its letters may join, or it may get tighter towards the end, as if the writer were running out of room. This was the owner's idea, and it made the largest difference of all. With fuzzing, a network that had never seen the owner's writing read 571 of 659 words. Without it, the score was 388.

**Real joined-up writing.** Next came words from PluColl, a collection of real handwriting made in 1994. On 231 test words, a network that did not know the owner's writing went from 188 right to 207.

**Practice on one person.** Finally the network practised on four sessions of the owner's own writing. That raised the same score from 207 to 221. The version on the owner's tablets is this one.

## Rosetta + Ink

![You write a word. Rosetta and the ink reader each read it, and the chooser picks the best answer.](about-the-ink-reader.svg)

The two readers work very differently, so they make different mistakes. A small program, the **chooser**, collects the guesses of both and weighs up:

- how good each reader thinks its own guesses are;
- how common each word is;
- how well it follows the word before. "Gave us" is likelier than "gavel us".

The other guesses are kept, so you can still pick a different word if the choice is wrong.

**Words left as ink.** When Rosetta gives up, it leaves the word as a drawing. As an option, the ink reader can try these too. It only steps in for words of four letters or more when it is fairly sure, so that drawings stay drawings. The small reader also takes shorter words, such as "to", when it is very sure. In a test with a page of 36 doodles, none would have been turned into a word.

**What Rosetta still does.** It decides where words begin and end. The chooser also leaves numbers and lone punctuation marks to it.

### The trained chooser

About half of the words the pair still got wrong had been read right by one of the two, and then not chosen. So on 26 December a chooser was made that learns (`full/InkChooser.cpp`), for the full-size reader. It looks at 26 facts about each guess: how far either reader has it under its best, how sure they are, how common the word is, how long. What each fact is worth was learned from the writing of 39 people: 31 wrote real words, and the words of the other 8 were put together from their letters and joined writing.

| Test, none of it learned from | Words | Rosetta | The chooser before | The trained one |
|---|---|---|---|---|
| Real words by 30 people | 1,764 | 68% | 84% | **90%** |
| Put-together words, four other writers | 1,801 | 61% | 88% | **91%** |
| The owner's saved words | 713 | 73% | 92% | 93% |

- The real words are 30 short, common ones, so everyday writing should gain less. They were scored four times while the chooser was being made, though no choice was made by them.
- For the owner it is about level. The owner's words were looked at while it was made.
- The first one learned was tried on a tablet and read "surprises" as "Surprise". Taught mostly by short words, it no longer minded, in a long one, how far a guess was under a reader's best, and was worse at long words than the chooser before (244 of 303, not 260). Now being further under always costs something: 265.
- Some of Rosetta's best guesses stand without being weighed: dates and times, a mark alone, a number it is sure of when the reader is not sure of its own guess, and a word of five letters or more that both readers have first. The last three came from notes written on a tablet, where "10%" had become "to" and "Tablet" "Talk".
- newton-re uses it when none of the shared rules (`package/rules.inc`) settles a word, and leaves drawings alone. So it reads 89.1% of the real words there. The package still has the chooser from before.

## Where the ideas came from

Very little here is brand new. Most of it builds on work by other people, some of it decades old.

| Idea | Where it came from | What was done with it |
|---|---|---|
| Follow the pen's path with a two-way network trained on whole words | Research on LSTM (1997) and CTC (2006), and Google's handwriting work (Carbune and others, 2019) | This is the heart of the ink reader. Google's paper showed that a network of this size could be enough. |
| Use a word list, and learn the user's writing | Common in handwriting research, and in Apple's own print recognizer (Yaeger, Webb and Lyon, 1998) | The word list is in use. Learning one writer's hand works. |
| Let different readers vote | Handwriting research from the 2000s (Liwicki, Bunke and others) | Became Rosetta + Ink. |
| Learn from the writer while they write | Platt and Matic, 1996 | Built as an option. It changes only a small part of the network. |
| Weights of only -1, 0 and 1 | Research from 2016 to 2019 (Ott, Ardakani and others) | Made a much smaller version, meant for a real Newton. |
| Skip work when little has changed | Borrowed from "spiking" networks, which imitate nerve cells | Used in the Einstein package to save time. |
| Fuzzing, and writing that runs out of room | The project's owner | In use, and essential. |
| Suggest a better word instead of changing it | The project's owner, after a word was changed without them noticing | Built as an option. |

## What did not work

Ideas are tested on writing the network has not learned from, and the ones that do not help are dropped. These are some of them:

- **Another collection of handwriting (ISGL).** It made the reader worse. Its writing was mostly short, separate words and letters.
- **More of the owner's writing.** After four sessions, more of the same gave no clear gain.
- **Reading a word several times** at different slants and taking a vote. It gave at most 2 more words in 231, for 3 to 7 times the work.
- **Averaging several networks into one.** It was never better than the best one.
- **Telling the network how high each letter sits on the line.** It read slightly worse.
- **A random network where only the last step learns.** This was the wild card. It read 107 of 278 words, against 250 for the normal one.

One wild card did succeed: the network with weights of only -1, 0 and 1. It read as well as the full one on the owner's writing, at about a third of the size.

## How well it reads

These are the three newest tests on writing the ink reader had not learned from. Capitals and punctuation are not counted.

| Test | Words | Rosetta | Ink reader | Rosetta + Ink |
|---|---|---|---|---|
| New passage, reMarkable, 21 December | 189 | 154 | 175 | **179** |
| The same passage, Boox, 21 December | 190 | 155 | 174 | **179** |
| New text, Boox, 22 December | 226 | 152 | 207 | **212** |

The first two used the earlier BRUSH version. Compared on 278 words of that passage, the two versions came out level: 261 for the BRUSH version and 260 for the free one.

MyScript, the commercial reader built into the Boox, was also tried on the Boox passage. It read 181 words, against 179 for Rosetta + Ink. That is too close to call.

On 24 December it was also tried on writers it had never practised on, two who print and two who write joined-up, kept back until every choice was made:

| Test | Words | Rosetta | Rosetta + Ink before | Rosetta + Ink now |
|---|---|---|---|---|
| Four other writers | 1,801 | 61% | 83% | **87%** |

This is the small reader, in the package. The full-size one, built into newton-re (a rebuilt version of the Newton software), has practised the same numbers and uses the same rules since, and gets 90% of these words right together with Rosetta.

Decades such as 1980s gained most. Short ones such as '05 are still often misread.

**Please read these numbers with care:**

- The first three tests come from one person's handwriting.
- The ink reader had practised on other pages by that person. Rosetta had not. Without that practice, the ink reader read 193 of the 226 words, still more than Rosetta.
- A difference of a few words can be luck.

## Device by device

| Device | What was tried | How it worked out |
|---|---|---|
| **Linux laptop** | Development, training and most tests | Works well. A word takes under 1 millisecond. |
| **reMarkable Paper Pro Move** | Everyday writing, full test passages | Works well. A word took about 66 milliseconds, before the reader was made several times faster. |
| **Boox Note Mini C** | Everyday writing, passages, drawings, learning, words left as ink | Works well. A word usually took about 31 milliseconds, before the reader was made several times faster. |
| **Einstein on the laptop** | Rosetta + Ink as a package, with Apple's original software | Works. 210 of 226 words, against 160 for Rosetta alone. |
| **Einstein on the Boox** | The same package, with a real pen | Works, after a problem with palm rejection was fixed. The ink appears a little late. |
| **LilyGO T-Deck Pro** | The Newton software runs on it | The ink reader has not been tried there yet. |
| **Apple MessagePad 2100** | The package, in three notes of 171 words in all | Works, after a fault that froze it was corrected. About 152 of 163 words, against 139 for Rosetta alone. A word typically takes 0.15 seconds. |

### reMarkable Paper Pro Move

This small e-ink tablet was the first device to run the ink reader. The reading is done in the background, so the pen keeps drawing. The owner noticed that the tablet sometimes changed an earlier word without it being obvious. That led to suggestions that leave the word alone until you decide.

### Boox Note Mini C

This Android e-ink tablet has had the most varied testing. A page of doodles showed that drawings stay drawings. Learning while you write was also tried: over about 200 words it corrected some capitals but did not read more words overall, so it was left switched off. The ink reader's rescue of words left as ink worked here on "tomorrow".

### Einstein

[Einstein](https://github.com/pguyot/Einstein) is a program that imitates a Newton and runs Apple's original software. Here the smaller version of the ink reader is added as an ordinary Newton package of about 150 KB, and you can switch it on and off.

On the laptop, a script "wrote" 226 of the owner's words at normal speed. The package corrected about 50 of Rosetta's words and made none worse. When it checks a word, that typically takes 0.8 seconds. It skips the check when Rosetta is clearly right.

On the Boox, Einstein first took the owner's resting hand for a pen. That is corrected in the project's own copy of Einstein. The remaining problem is that the ink appears a little late, which has nothing to do with the ink reader.

### LilyGO T-Deck Pro

This pocket device has a small e-ink touchscreen and a keyboard. The Newton software runs on it. You write with a finger, so single-stroke letters may suit it better than whole words. Its processor is much weaker than a tablet's, and how long the ink reader would take has not been measured.

### Apple MessagePad 2100

This is the big test, on a real Newton from 1997. The smaller ink reader was made for it:

| | Full version | Small version |
|---|---|---|
| The network | 983 KB | 74 KB |
| Needs decimal arithmetic | yes | no, whole numbers only |

The small version uses the word lists in the Newton's own ROM, so its package is only about 150 KB. Both versions take each movement of the pen as one curve, some 13 a word, instead of some 130 small moves as before the end of December 2026. That is about a seventh of the work. The small one uses about 55 KB of memory while it reads a usual word, and gives it back afterwards; the most it can ask for is about 109 KB. The MessagePad's processor has no hardware for decimal numbers, so doing everything in whole numbers matters.

**The first try, on 29 December 2026, went badly.** Words turned into nonsense and the Newton froze. The program used instructions that move 16 bits at a time. The Newton's processor has them, but it seems its memory, designed for an older processor, cannot handle them. Emulators do not imitate that, so every test on the computer had passed. The program now moves only single bytes and whole words, and the tool that builds the package refuses anything else.

**Since then it works.** The owner wrote three notes on it, 171 words in all:

- It did not freeze again, and every word was finished.
- All 148 words the ink reader read got the same scores as on the computer.
- A word typically took 0.15 seconds, and the longest, "recognition", 0.6.

| About 163 words whose meaning was clear | Right |
|---|---|
| Rosetta alone | about 139 (85%) |
| Rosetta + Ink | about 152 (93%) |

"reioynitim" became "recognition", and "befwe" became "before". None was seen to be made worse. In many of the words still wrong, part of the ink was missing, probably because of the old screen, or Rosetta had split the word in two.

These figures are only a first impression. They come from one person. The network had not practised on that person's handwriting, but some of the rules beside it were set with their saved words. Wrong capitals are not counted. The words were judged afterwards by what was evidently meant.

The details are in [the package's own description](../package/README.md#on-a-real-messagepad-2100).

## Limits

- **Other people's writing** has only been tested with collected samples, not by people using it.
- **Numbers and punctuation** are mostly left to Rosetta.
- **Capitals** that look like their small letters, such as C and c, are easily confused, because every word is scaled to one height.
- **Unusual names and words** are harder, because they are not on the word list. In the package you can have the words on your Personal Word List count too: an experiment, off until you tick it ([user guide](user-guide.md#your-own-words-experimental)). In newton-re the ink reader does not do that yet.
- **It depends on Rosetta** to find the words. If Rosetta splits a word in two, the ink reader sees two pieces.
- **It reads English only.**

## Privacy

- Your handwriting is read on the device and is not sent anywhere.
- Passwords are never shown to the ink reader in newton-re. The package leaves writing alone while the cursor is in one of the Newton's own password lines, but cannot recognize other programs' password fields.
- If you switch on learning, it saves only the changed numbers, not your writing or your words. You can erase them with "Forget my handwriting".
- Handwriting is saved in a log only if you switch on the logging made for testing. The package can copy words you choose from it into a note; sending that note is up to you.

## What comes next

1. **Better double t's and numbers.** A new training run is trying words where one line crosses two t's, as in "little", and handwritten numbers from more people.
2. **Checking letter sizes after reading,** to tell C from c and o from 0. Apple's recognizer did this.
3. **Comparing new words with your own earlier ones.** This idea goes back to the early 1980s.
4. **Finding the words itself,** and telling writing from drawing. This is the biggest step towards replacing Rosetta.
5. **Testing with other people.** A small Newton app, the [Writing Collector](https://github.com/shaarkster/writing-collector), has been made, which people could use to give samples of their writing.
6. **More testing on real MessagePads:** other people, other Newtons, and longer use. The first try is [described above](#apple-messagepad-2100).
7. **Checking a word against your own letters.** You write the alphabet once, and the best guesses are drawn in your letters and compared with the ink. Tested, not built, and put aside until other people use the reader or close calls prove common: [The written alphabet](written-alphabet.md).
8. **Using Rosetta's doubts about each letter,** and marking doubtful words. What was tried, what to do next and other ideas that can be tested quickly: [Quick ideas](quick-ideas.md).

It is not yet known whether the ink reader can replace Rosetta completely. If it can, the Newton will have a reader that can still be improved. If it cannot, the two already make a good pair.

## Credits and sources

**Handwriting and text the ink reader learned from.** The samples were changed, as described under "Fuzzing".

- **UJI Pen Characters, version 2**: Prat, Castro, Llorens, Marzal and Vilar. [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). https://doi.org/10.24432/C58G7V
- **PluColl**: Lambert Schomaker. CC BY 4.0. https://zenodo.org/records/7894283
- **Pen-Based Recognition of Handwritten Digits**: Alpaydin and Alimoglu. CC BY 4.0. https://doi.org/10.24432/C5MG6K
- **Tatoeba**, English sentences: CC BY 2.0 FR. https://tatoeba.org
- **ISGL Online and Offline Character Recognition Dataset**, for the trained chooser: Adeyanju, Omidiora, Fenwa, Babalola and Durodola. CC BY 4.0. https://doi.org/10.17632/n7kmd7t7yx.1

The word list in newton-re comes from the Newton's own word lists. The package holds no copy: it reads them in the Newton's ROM.

**Papers that shaped it**

- Hochreiter and Schmidhuber, "Long Short-Term Memory", 1997
- Graves and others, "Connectionist Temporal Classification", 2006
- Carbune and others, "Fast Multi-language LSTM-based Online Handwriting Recognition", 2019. https://arxiv.org/abs/1902.10525
- Platt and Matic, "A Constructive RBF Network for Writer Adaptation", 1996
- Yaeger, Webb and Lyon, on Apple's print recognizer, AI Magazine, 1998
- Ott and others, "Recurrent Neural Networks With Limited Numerical Precision", 2016
- Ardakani and others, "Learning Recurrent Binary/Ternary Weights", 2019. https://arxiv.org/abs/1809.11086

Thanks as well to the people at Apple who made Rosetta, to everyone behind Einstein, and to the researchers who shared their work.
