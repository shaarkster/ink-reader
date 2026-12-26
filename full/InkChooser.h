/*
	File:		InkChooser.h

	Contains:	which of Rosetta's guesses and the full-size reader's to believe.

				Each guess is given a value from 26 facts about it: how far
				either reader has it under its best, how sure they are, how
				common the word is, how long.  The best value wins.  What each
				fact is worth was learnt from the writing of other people
				(docs/in-depth.md, "The trained chooser"; network/CREDITS.txt).

	It needs nothing but the C and C++ libraries.
*/

#ifndef __INKCHOOSER_H
#define __INKCHOOSER_H

// A guess, in the Newton's characters (Mac Roman)
struct InkGuess
{
	const char*	fText;
	double		fScore;			// Rosetta's: the lower the better, 100 or so a step; the reader's: InkReaderWord's
};

// How likely the word is, after the one before if that is known (a natural
// logarithm), and whether it is on the word lists.  It is asked only of words of letters alone,
// as they are written, with their capitals and the marks around them.
typedef double	(*InkWordChance)(void* context, const char* text, bool* listed);

// The guesses, best first, 16 of each at most ==> the one to believe, as one of them spells
// it; nil when there is none.  `other`: a guess that neither may have, a
// repaired word say, or nil.  Some of Rosetta's best stand unweighed: dates, times,
// a mark alone, a number it is sure of when the reader is not, a long word both have first.
const char*		ChooseInkGuess(const InkGuess* rosettas, long rosettaCount, const InkGuess* ours, long ourCount,
							   const char* other, InkWordChance chance, void* context);

#endif	/* __INKCHOOSER_H */
