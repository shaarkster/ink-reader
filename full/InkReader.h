/*
	File:		InkReader.h

	Contains:	the full-size reader of handwritten words.

				A small network (three bidirectional LSTM layers) reads a
				word's strokes as a run of curves, one for each movement of the
				pen, and gives at each how likely each letter is to have just been written.
				The word is then the likeliest spelling, nearly always one of a
				list of words, found by a beam search that follows the
				letters and the list together.  It never cuts the ink into
				letters, which is what makes it good at joined writing where
				Rosetta is weak (docs/in-depth.md).

				The network is a file made by tools/full_model.py (network/model.bin is one).  Nothing
				here waits, draws or touches the object heap: reading may
				run on a thread of its own, one word at a time.

	It needs nothing but the C and C++ libraries.
*/

#ifndef __INKREADER_H
#define __INKREADER_H

struct InkReaderPoint
{
	float	fX, fY;		// y grows downwards; any unit, the same both ways
};

const long	kInkReaderMaxLength	= 72;		// a word with its terminator

struct InkReaderWord
{
	char	fText[kInkReaderMaxLength];
	double	fScore;							// the natural logarithm of its chance
};

struct InkReaderModel;
struct InkReaderWords;

InkReaderModel*	LoadInkReaderModel(const char* path);		// nil when it cannot be read, or is damaged
void			FreeInkReaderModel(InkReaderModel* model);

// The words it may read: "word<TAB>bonus" lines, in small letters, the bonus
// (a natural logarithm) for a common word, "word" alone for one of none; then
// "<TAB>count", how many there were, by which a list cut short is known.  nil
// when it cannot be read, or any line is something else
InkReaderWords*	LoadInkReaderWords(const char* path);
void			FreeInkReaderWords(InkReaderWords* words);

// How likely each letter is at each curve: `frames` rows of `columns`
// natural logarithms, "no letter" first, to be freed; nil without memory or ink
float*			InkLetterChances(const InkReaderModel* model, const InkReaderPoint* points, const long* counts,
								 long strokes, long* frames, long* columns);

// The word's strokes (`counts` of points each) read ==> how many readings,
// the likeliest first.  Without words, letter by letter.
long			ReadInk(const InkReaderModel* model, const InkReaderWords* words, const InkReaderPoint* points,
						const long* counts, long strokes, InkReaderWord* out, long room);
// The same from InkLetterChances, for who wants those as well
long			ReadInkChances(const InkReaderModel* model, const InkReaderWords* words, const float* chances,
							   long frames, long columns, InkReaderWord* out, long room);

// Listed words like other guesses of the same ink, for when none of those may be right
// ("work", read as "wak" and "cook").  Each guess has how far off it is already, in slips: a
// letter more, less or another, half of one for a letter written much alike.
struct InkReaderHint
{
	const char*	fText;
	float		fFar;
};
// ==> how many words within two slips of a hint, in small letters and none of them a
// hint, the best first; their scores are as ReadInk's, less a slip's e^-1 each
long			WordsLikeInk(const InkReaderModel* model, const InkReaderWords* words, const float* chances,
							 long frames, long columns, const InkReaderHint* hints, long count, InkReaderWord* out, long room);

// Learning a writer's hand.
// Only the network's last layer moves, a few small steps for each word, from
// the ink of a word and what it says.  None of these may run while the model
// is being read with.

// ==> whether it was learnt: not when a character has no place in the
// network's alphabet, or the ink is too short, or too long, to say the word
bool			LearnInkWord(InkReaderModel* model, const InkReaderPoint* points, const long* counts, long strokes, const char* text);
long			InkWordsLearnt(const InkReaderModel* model);		// how many, since it was as it came
void			ForgetInkWords(InkReaderModel* model);				// as it came again
// What was learnt, in a file only its owner may read; it fits only the network
// that learnt it.  ==> whether it was written whole; whether it was read (when not,
// the model is as it was)
bool			SaveInkWords(const InkReaderModel* model, const char* path);
bool			LoadInkWords(InkReaderModel* model, const char* path);

#endif	/* __INKREADER_H */
