/*
	File:		InkLetters.h

	Contains:	a writer's own letters, and how like a word's ink they are.

				The writer writes a-z, A-Z and 0-9 once, each twice.  A guess at a
				word is then drawn in those letters, side by side, and laid over the
				ink as well as it can be by stretching both; what is left is how far
				the ink is from the guess.  By itself that reads much worse than the
				network: it is for ChooseInkGuess, when guesses are close
				("son" or "sun").

				Letters made apart are little like joined writing, so this may do such
				a writer harm: it should be the writer's to turn off.

	It needs nothing but the C and C++ libraries.
*/

#ifndef __INKLETTERS_H
#define __INKLETTERS_H

#include "InkReader.h"

#include <math.h>

const long	kInkLetterPlaces	= 62;		// 0-9, A-Z, a-z
const long	kInkLetterCopies	= 2;
const long	kInkLetterStrokes	= 12;		// a letter has no more than these
const long	kInkLetterPoints	= 1500;

struct InkLetters;
struct InkShape;

InkLetters*	NewInkLetters(void);			// none yet; nil without memory
void		FreeInkLetters(InkLetters* letters);

long		InkLetterPlace(char c);			// under 0 for another character

// One letter or digit as the writer wrote it, in place of what was there; its size and
// place do not matter, as one written in a box says nothing of them.  No strokes: that
// one is forgotten.  ==> whether it was taken: not another character, a dot, or far too much ink
bool		SetInkLetter(InkLetters* letters, char letter, long copy, const InkReaderPoint* points, const long* counts, long strokes);
bool		HasInkLetter(const InkLetters* letters, char letter, long copy);

// The letter as it is kept, to be shown: in x-heights, right from its left end and down from the
// top of an "x"; there is room for kInkLetterPoints and kInkLetterStrokes.  ==> its strokes, 0 when it is not written
long		GetInkLetter(const InkLetters* letters, char letter, long copy, InkReaderPoint* points, long* counts);

// In a file only its owner may read.  ==> whether it was written whole; the letters, nil
// when it cannot be read or is damaged
bool		SaveInkLetters(const InkLetters* letters, const char* path);
InkLetters*	LoadInkLetters(const char* path);

// A word's ink made ready to be compared; nil when there is none, or more than a word has
InkShape*	NewInkShape(const InkReaderPoint* points, const long* counts, long strokes);
void		FreeInkShape(InkShape* shape);

// How far the ink is from the text drawn in the letters, the nearer of the two copies: 0 the same,
// some 0.2 for the right word.  Under 0 when it cannot be drawn: one of its characters was
// never written (all marks are such), or it is far too long.  Once it is sure to be over
// `most` it is worked out no further: INFINITY.
double		InkLettersDistance(const InkLetters* letters, const InkShape* shape, const char* text, double most = INFINITY);

#endif	/* __INKLETTERS_H */
