# Ink Reader user guide

*For version 1 of the package. It is experimental.*

Ink Reader helps a Newton read handwriting. The Newton's own reader, Rosetta, reads each word as always. A second one, the ink reader, reads it too, and the likelier answer is selected. This guide covers installing it, what to expect, and how to send in the words it got wrong.

**Contents:** [Before you start](#before-you-start) · [Install it](#install-it) · [Switch it on](#switch-it-on) · [Your own words](#your-own-words-experimental) · [How it works](#how-it-works) · [What to expect](#what-to-expect) · [What it cannot do](#what-it-cannot-do) · [Help improve it](#help-improve-it) · [Remove it](#remove-it) · [If something goes wrong](#if-something-goes-wrong)

## Before you start

**This is a hobby project, not a commercial product.** It is provided as is, without any warranty, and there is no promise of support. Reports are welcome, and are looked at as time allows. Back up your Newton before you install it.

| Where | Does it work? |
|---|---|
| The Einstein emulator, with the US ROM of Newton OS 2.1 (717006) | Yes |
| A real MessagePad 2100 with that same ROM | Yes, on the one it was tried on. **Use only a package built on or after 29 December 2026:** older ones garble words and can freeze the Newton |
| A real MessagePad 2000, or one upgraded to a 2100 | Not tried yet |
| Any other Newton, or another language's ROM | No. The package checks this first and changes nothing |
| newton-re (a rebuilt version of the Newton software) | No. It has an ink reader of its own built in: do not install this package there |

The package takes about 150 KB, and usually about 55 KB of memory while it reads a word. **Log handwriting** takes about 33 KB more while it is on.

## Install it

1. If an older Ink Reader (or "Rosetta + Ink", its earlier name) is installed, remove it first ([Remove it](#remove-it)).
2. Install the package on the **internal store**, not on a card. If a card is pulled out, the package goes with it.
   - **In Einstein:** click **Install Package** and choose the file. Use the file whose name ends in `-einstein.pkg`.
   - **On a real Newton:** install the file as you would any other package. Use the file whose name does **not** end in `-einstein.pkg`.

## Switch it on

Open **Extras** and tap **Ink Reader**. Its settings open.

<img src="guide/page.png" width="240" alt="The Ink Reader settings: the boxes Read with Rosetta and Ink, Log handwriting, Use my letters to help check words and Use my Word List, and the buttons Send words and My Letters">

The same page is in the Newton's own **Prefs**, in the list under **Ink Reader**.

<img src="guide/prefs.png" width="322" alt="The Preferences list, with Ink Reader in it">

| | |
|---|---|
| **Read with Rosetta and Ink** | Switches the ink reader on. It is off until you tick it, and then stays on, also after a restart. Each time, it first tests itself for a moment |
| **Log handwriting** | Keeps what you write, so that you can send in the misread words. **This may include private information, such as passwords.** **Switching the Newton off and on does not stop it**, nor does quitting Einstein: untick it when you are done. Only a reset does that by itself. Leave it off for everyday use |
| **Send words...** | Copies misread words into a note ([Help improve it](#help-improve-it)). Beside it is how many words are logged |
| **Use my letters to help check words** | Compares close guesses with your own letters ([Write your letters](#write-your-letters)). The **?** beside it explains it briefly. An experiment, and off until you tick it |
| **My Letters...** | The page to write them on. Beside it is how many of the 62 are written |
| **Use my Word List (experimental)** | Treats the words on your Personal Word List as real words ([Your own words](#your-own-words-experimental)). Off until you tick it |

## Write your letters

This is optional. When two guesses are close, such as "son" and "sun", the ink reader can draw both in your own letters and see which is more like what you wrote. It helps with a few words, not most: in one trial on 713 words by one person, 672 were read correctly instead of 660.

1. Tick **Use my letters to help check words**. If you have written none yet, the page opens by itself. Later, tap **My Letters...**.
2. Write each letter and number twice, once in each box, **the way you usually do**.

   <img src="guide/letters.png" width="321" alt="The page My Letters, with a, b, c and d written twice and e once">

3. **Next** and **Previous** turn the pages. You can stop at any time and go on later: each box is saved as you write it.

- To write one again, tap the small **X** in the corner of its box first. Otherwise the new strokes are added to the old.
- You need not write them all. A guess with a letter you have not written is not compared.
- **Forget...** deletes all of them.
- If none are written when you close the page, the box is unticked again.
- It works only while **Read with Rosetta and Ink** is ticked.

## Your own words (experimental)

Names and unusual words are not on the Newton's built-in lists, so the ink reader may change them into something else. You can put them on the Newton's own **Personal Word List**, and tick **Use my Word List (experimental)** to have them treated as real words.

To add a word:

1. Tap the **keyboard** button at the bottom of the screen.
2. Tap the **open book** at the bottom left of the keyboard. Your Personal Word List opens.
3. Tap **New word**, type the word, and tap **Add**.

It counts from the next word you write. In a trial on 707 words by one person, with the unusual ones on the list, 7 more were read correctly and none went wrong.

- **You add the words yourself.** With Printing, which the ink reader needs, the Newton adds none, even if **Add new words to Personal Word List** is ticked in the Prefs. Words it added earlier, with Cursive, are still on the list and count too.
- **Keep the list tidy.** A misspelt word on it can spoil a word that was right. Take wrong ones off.
- It is off until you tick it, and works only while **Read with Rosetta and Ink** is ticked.
- The tick is remembered, even if the package is deleted and installed again.

## How it works

- Rosetta looks at a word's **shapes**. The ink reader follows the **movements of the pen**, over the whole word at once. They make different mistakes, so one can often correct the other.
- The ink reader learned from many people's handwriting, in [free collections](../package/CREDITS.txt). Both also look at whether a guess is a real word, using the word lists in the Newton itself, and yours if you tick its box.
- When Rosetta is clearly right, the ink reader is not asked, which saves time.
- Everything happens on the Newton. **Nothing is sent anywhere.**

There is more in [About the ink reader](about.md).

## What to expect

- **Fewer mistakes, not none.** On 1,801 words by four people whose writing it had never seen, Rosetta alone read 61% correctly, and the two together 87%. Your own result may be better or worse.
- **A short wait.** On a real MessagePad 2100, a word it checks typically takes 0.15 seconds, and a long one up to about 0.6. In Einstein it depends on the computer.
- **Corrections work as before.** Tap a word twice to see the other guesses.
- **Now and then it changes a word that Rosetta had right.**

## What it cannot do

- It reads **English** only.
- It does not learn your handwriting as you write. It can only compare close guesses with [letters you wrote for it](#write-your-letters).
- Rosetta still decides where a word begins and ends. If it splits a word in two, the ink reader sees two pieces. Two words written close together may be read as one.
- Numbers, punctuation, capitals that look like their small letters (C and c), and unusual names are still often misread. For names, [your own words](#your-own-words-experimental) can help.
- Inside a sentence, a word written with a capital by the look of it may be put in small letters ("the Sun" becomes "the sun"). Paris and acronyms keep theirs; a name that is also a word (Mark, May) may lose it. Start a new note or end the sentence with a period, and the capital stays.
- **It recognizes only the Newton's own password lines**, which show dots. While the cursor is in one, nothing is read or logged. A password you write anywhere else is read like any other word, and is logged if logging is on.

## Help improve it

Misread words are the most useful thing you can send. You choose which ones, and nothing leaves the Newton until you send it yourself.

1. Tick **Log handwriting**, and write as usual. The newest 300 words are kept. **Switch it off before you write a password or anything private.**
2. Tap **Send words...**. The words are listed as they were read, the newest first. **Next** and **Previous** turn the pages. If the list hides writing you want to see, drag it away by the small mark at its top edge.
3. Beside each word that was misread, write what you meant. Leave the others empty.

   <img src="guide/send.png" width="250" alt="The slip Send misread words: the words as read, with doggy written beside the word it was misread as">

4. Leave **Copy the words beside them too** ticked if you can. The word before and the word after help to show what went wrong, for example when two words were read as one. Untick it if those words are private.
5. Tap **Copy to Notepad**.

   <img src="guide/copied.png" width="250" alt="The message: 1 misread word is now in the Notepad. The log is now empty">

**Copying empties the whole log**, also of the words you did not choose. Logging itself pauses while this list is open, and then carries on if it was on.

### Check the note before you send it

The words are now in the Notepad, in a note called "Ink Reader words".

<img src="guide/note.png" width="322" alt="The note: a few lines of explanation, then the first word with its guesses">

**It is up to you to remove passwords and personal information.** Each word begins at a line that starts with `w`, and goes on to the next such line. To take a word out, delete all of those lines. Please leave the rest as it is.

The note holds, for each word: how it was read, what you meant, when it was written, both readers' guesses and your pen strokes. It also says which kind of Newton it was, and its screen size. Your name is not in it.

When you are happy with it, send the note by email to **[clubitlightfoot@gmail.com](mailto:clubitlightfoot@gmail.com)**, from the Newton if it is set up for email, or from a computer once you have moved the note there. Like any email, it shows your own address to whoever receives it.

Notes are used to find and correct mistakes.

## Remove it

1. Open **Extras** and hold the pen on the **Ink Reader** icon until it is highlighted.
2. Tap the **envelope** button, then **Delete**, then **OK**.

Rosetta then reads alone, as before. The log is deleted with the package. Notes you made stay in the Notepad.

**Your letters stay on the Newton**, so that a newer version can use them. To delete them too, tap **My Letters...** and then **Forget...** before you remove the package.

## If something goes wrong

| What you see | What to do |
|---|---|
| "This Newton's Rosetta is not as expected, so nothing was changed." | This Newton has another ROM than the package was made for. Remove the package |
| "Ink Reader does not work correctly on this Newton, so it was not switched on." | Its self-test failed: before it switches on, it reads a built-in word and compares the answer with the right one. Restart the Newton and try once more. If it says so again, remove the package |
| "Ink Reader's test did not finish last time, so it was not switched on." | The Newton froze or was reset during the self-test. If it was only reset, tick **Read with Rosetta and Ink** again. If it froze, remove the package |
| "There is not enough memory to test Ink Reader, so it was not switched on." | Close other applications and tick the box again |
| "Switch on the reading first." | Tick **Read with Rosetta and Ink** before **Log handwriting** |
| "There is not enough memory for a log." | Close other applications and try again |
| "No words are logged yet." | Tick **Log handwriting** and write something first |
| "Not all the words could be copied." | Free some space, then try fewer words. The log is still there |
| The Newton says a package of the same name is already installed | Remove the old one first |
| Words turn into nonsense, or the Newton freezes with the busy sign showing | The package may be one from before 29 December 2026. Reset the Newton, remove the package, and install a newer one |
| Words are read worse than before | Untick **Read with Rosetta and Ink**. Rosetta then reads alone |
