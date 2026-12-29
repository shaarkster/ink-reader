# About the ink reader

A short introduction for everyone. No technical knowledge is needed.

## What it is

The ink reader turns handwriting into typed text. You write a word with a pen on the screen, and it works out which word you wrote.

It does all of this on the device itself. It needs no internet connection, and your handwriting is not sent anywhere. It is also small: about 1 MB, less than many single photos.

The ink reader was written by the owner of this project working with **Claude Code**, an AI programming assistant made by Anthropic. The owner set the goals, made the decisions, and wrote test pages by hand. Claude Code wrote the programs, ran the training and measured the results.

## Why it was written

The Apple Newton was a handheld computer of the 1990s that you wrote on with a pen. Its later models read printed handwriting with a recognizer known as **Rosetta**. It was impressive for its time, and it is still good.

This project brings the Newton's software to modern devices, such as e-ink tablets. Rosetta came along too, but it has limits:

- It finds joined-up letters difficult.
- It sometimes gives up on a word and leaves it as a drawing.
- It is hard to improve, because the tools Apple used to teach it are not available.

The aim was a reader that can be understood, improved and shared.

## The ideas behind it

- **Follow the pen, not the picture.** The ink reader looks at how the pen moved: where it started, where it turned and when it lifted. That says more than the finished shape alone.
- **Learn from examples.** Nobody wrote rules such as "an *a* is a circle with a tail". A small *neural network*, a program that learns by practising, was shown a great many handwritten words until it could read new ones.
- **Read the whole word at once.** It does not cut a word into separate letters first. This helps when letters touch or join.
- **Use a word list.** If a letter is unclear, real words are more likely than nonsense. A messy "hcllo" is probably "hello".
- **Make plenty of practice.** Practice words were built from handwriting that many people had shared for free use, then slanted, stretched and squeezed, because nobody writes a word the same way twice.
- **Get to know the writer.** A little practice on one person's own handwriting makes it better at reading that person.
- **Test honestly.** The ink reader is scored on pages it has never seen. Many ideas sounded good and did not help, so they were left out.

## Working together: Rosetta + Ink

Today the ink reader works best as Rosetta's partner. The pair is called **Rosetta + Ink**.

![You write a word. Rosetta and the ink reader each read it, and the chooser picks the best answer.](about-the-ink-reader.svg)

Both read every word, and a small "chooser" picks the better answer. The two make different mistakes, so one can often correct the other. The ink reader can also rescue words that Rosetta would have left as a drawing.

In one test, the project's owner wrote 226 words that the ink reader had never seen:

| Reader | Words right, of 226 |
|---|---|
| Rosetta alone | 152 |
| Ink reader alone | 207 |
| **Rosetta + Ink** | **212** |

This was **one person's handwriting**, and the ink reader had already practised on other pages by the same person. Before that practice it read 193 of the 226. How well it reads other people's writing still needs proper testing.

## The hope: replacing Rosetta

The long-term goal is for the ink reader to do the whole job by itself. It already reads most words well, but Rosetta still does things that the ink reader must learn:

- decide where one word ends and the next begins;
- tell writing from drawing;
- read numbers, punctuation and capital letters reliably;
- read many different people's handwriting well.

Until then, the two stay together.

## The big test: a real Newton

Another goal is to find out whether the ink reader can replace Rosetta on a real **Apple MessagePad 2100**, a Newton from 1997.

That is a challenge, because the MessagePad has far less speed and memory than a modern phone. So far:

- **Rosetta + Ink works in Einstein**, a program that imitates a Newton on a modern computer or tablet.
- **A much smaller ink reader has been tried out.** It takes about 150 KB, because it uses the word lists already in the Newton, and in tests it read about as well as the full one.

- **It works on a real MessagePad 2100.** It was first tried there on 29 December 2026. At first it garbled words and froze the Newton, because of a fault that no emulator shows. That was corrected the same day.

In three notes by its owner, about 163 words, Rosetta alone had about 85% right, and the two together about 93%. A word typically took 0.15 seconds, so it is fast enough. This was one person and one Newton, so it is a promising start, not proof.

So a Newton from 1997 has learned to read better. Whether the ink reader can one day replace Rosetta there is still open.

## Thanks

The ink reader learned from handwriting and sentences that others shared freely:

- **UJI Pen Characters (version 2)**: Prat, Castro, Llorens, Marzal and Vilar
- **PluColl**: Lambert Schomaker
- **Pen-Based Recognition of Handwritten Digits**: Alpaydin and Alimoglu
- **Tatoeba**: the sentences used to make practice words

And thanks to the people at Apple who made Rosetta. It is still a good partner.

---

*Written in December 2026; the figures are from that month. For the longer story, see [The ink reader in depth](in-depth.md).*
