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

// How far the word's ink is from the text drawn in the writer's own letters; under 0
// when it cannot be drawn; any number over `most` will do for one that is (InkLettersDistance)
typedef double	(*InkWordDistance)(void* context, const char* text, double most);

// Words like the `near` ones, each given with how many slips off it is already, that fit the
// ink too (WordsLikeInk) ==> how many, the best first, scored as the reader's; their
// texts last until the choice is made
typedef long	(*InkWordsLike)(void* context, const InkGuess* near, long count, InkGuess* out, long room);

// The guesses, best first, 16 of each at most ==> the one to believe, as one of them spells
// it; nil when there is none.  `other`: a guess that neither may have, a
// repaired word say, or nil.  Some of Rosetta's best stand unweighed: dates, times,
// a mark alone, a number it is sure of when the reader is not, a long word both have first.
// With `distance`, another guess is taken in place of the best when it is that much more like
// the ink, and has no digit; not where Rosetta has a number, or leaves the word as ink.  With `like` too, the
// three best words like the guesses are such others, when the two readers' best differ.
// `ahead`: how sure the choice is - its value less the best other word's, capitals and
// marks apart; under 0 when the ink took it past a likelier one; kSureAhead when it stands
// unweighed or there is no other.
const double	kSureAhead	= 1000;

const char*		ChooseInkGuess(const InkGuess* rosettas, long rosettaCount, const InkGuess* ours, long ourCount,
							   const char* other, InkWordChance chance, void* context,
							   InkWordDistance distance = nullptr, InkWordsLike like = nullptr,
							   double* ahead = nullptr);

#endif	/* __INKCHOOSER_H */
