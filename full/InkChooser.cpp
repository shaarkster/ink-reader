/*
	File:		InkChooser.cpp

	Contains:	which of Rosetta's guesses and the full-size reader's to believe - InkChooser.h.
*/

#include "InkChooser.h"

#include <math.h>
#include <string.h>

const long	kMostGuesses	= 16;		// of each
const long	kLongestGuess	= 72;		// with its terminator

// Where Rosetta's best stands unweighed (Stands)
const double	kSureNumber		= 150;		// a number of this score or less, when the reader's best is under e^0
const double	kCertainOther	= 2;		// one of score 0, when it is under e to this
const size_t	kAgreedLength	= 5;		// a word this long that both have first

const double	kUnlike			= 40;		// what a distance of 1 from the ink costs a guess: 20 to 60 do as well
const long		kMostLike		= 3;		// words like the guesses that neither has
constexpr long		kNear[2]		= { 10, 5 };	// ... like how many of each one's guesses
const double	kOfASlip[2]		= { 200, 4 };	// ... and what is a slip further off, under its best
const double	kLeftAsInk		= 900;		// Rosetta's best at this score or more is no word

// What each fact is worth, in the order of Value's.  Being further under a reader's best must cost
// something at any length: a length's part of it (the last line) is less than the cost itself
static const double	kWorth[] =
{
	-5.1172, -2.0956,							// Rosetta has it; the reader has it
	0.4572, 1.3212, -0.6720,					// it is Rosetta's best, the reader's, both
	-1.7780, -1.0128,							// how far under its best Rosetta has it, and the reader
	-0.8566, 0.4157, 0.0670,					// Rosetta's best: its score; the reader's: its chance, and by its length
	0.4567, 0.6542,								// how far each one's best is before its next
	2.2779, -0.0481,							// how likely the word is; on the lists
	-0.2830, -0.3755, 0.0352,					// a number; letters and digits; anything else but a word
	-0.6597, -0.0924,							// a number Rosetta has, the reader has
	-2.1920, -1.5389, -2.0508,					// one character; two, as the reader's best, as Rosetta's
	0.7594, -0.4585,							// how likely the word is, as Rosetta's best, as the reader's
	1.3335, 0.7596								// how far under, by its length: Rosetta's, the reader's
};
const long	kFacts	= sizeof(kWorth) / sizeof(kWorth[0]);

struct Candidate
{
	const char*	fText;						// as the first that has it spells it
	char		fKey[kLongestGuess];		// what is the same in all its spellings
	bool		fHas[2];					// Rosetta, the reader
	double		fScore[2];
};

static inline bool	IsDigit(char c)		{ return c >= '0' && c <= '9'; }
static inline bool	IsDegree(char c)	{ return (unsigned char) c == 0xa1; }
static inline bool	IsLetter(char c)	{ return (c >= 'a' && c <= 'z') || ((unsigned char) c >= 128 && !IsDegree(c)); }		// (a small one, or with an accent)
static inline bool	IsMark(char c)		{ return c != 0 && strchr(".,?!;:\"()", c) != nullptr; }


// The letters, small, the digits and degree signs; of marks alone, those
static void
KeyOf(const char* text, char* key)
{
	long n = 0;
	for (const char* p = text; *p != 0; p++)
	{
		const char c = *p >= 'A' && *p <= 'Z' ? (char) (*p + 'a' - 'A') : *p;
		if (IsLetter(c) || IsDigit(c) || IsDegree(c))
			key[n++] = c;
	}
	key[n] = 0;
	if (n == 0)
		strcpy(key, text);
}


static bool
IsAll(const char* s, bool (*is)(char))
{
	while (*s != 0 && is(*s))
		s++;
	return *s == 0;
}


// "12/24/2026", "7:30", but for marks around it
static bool
IsDateOrTime(const char* s)
{
	long parts = 0;
	while (IsMark(*s))
		s++;
	for (;; s++)
	{
		long digits = 0;
		while (IsDigit(*s))
			s++, digits++;
		if (digits < 1 || digits > (parts == 0 ? 2 : 4))
			return false;
		parts++;
		if (parts == 3 || (*s != '/' && *s != ':') || !IsDigit(s[1]))
			break;
	}
	return parts > 1 && IsAll(s, IsMark);
}


// One of a reader's guesses put among the candidates, unless it has the word already; the scores are best first
static long
Add(Candidate* all, long count, const char* text, int whose, double score)
{
	if (text == nullptr || text[0] == 0 || strlen(text) >= (size_t) kLongestGuess)
		return count;
	Candidate& next = all[count];
	KeyOf(text, next.fKey);
	long i = 0;
	while (i < count && strcmp(all[i].fKey, next.fKey) != 0)
		i++;
	if (i == count)
	{
		next.fText = text;
		next.fHas[0] = next.fHas[1] = false;
		count++;
	}
	if (whose >= 0 && !all[i].fHas[whose])
	{
		all[i].fHas[whose] = true;
		all[i].fScore[whose] = score;
	}
	return count;
}


// Whether Rosetta's best stands, whatever the facts are worth: a date or a time; and beside the reader's
// best a mark alone, a number Rosetta is sure of and the reader is not of its own ("50" is not "so"),
// and a long word both have first
static bool
Stands(const Candidate& rosettas, const Candidate* ours)
{
	if (IsDateOrTime(rosettas.fText))
		return true;
	if (ours == nullptr)
		return false;
	bool letters = false, digits = false;
	for (const char* p = rosettas.fText; *p != 0; p++)
	{
		letters = letters || IsLetter(*p) || (*p >= 'A' && *p <= 'Z');
		digits = digits || IsDigit(*p);
	}
	if (letters)
		return ours == &rosettas && strlen(rosettas.fKey) >= kAgreedLength;
	const double score = rosettas.fScore[0], chance = ours->fScore[1];
	return !digits || (score <= kSureNumber && chance < 0) || (score <= 0 && chance < kCertainOther);
}


// The guess without the marks around it, small but for the capital that all are drawn with
static void
WordOf(const char* text, bool capital, char* word)
{
	while (IsMark(*text))
		text++;
	size_t n = strlen(text);
	while (n > 0 && IsMark(text[n - 1]))
		n--;
	for (size_t i = 0; i < n; i++)
		word[i] = text[i] >= 'A' && text[i] <= 'Z' ? (char) (text[i] + 'a' - 'A') : text[i];
	word[n] = 0;
	if (capital && word[0] >= 'a' && word[0] <= 'z')
		word[0] = (char) (word[0] + 'A' - 'a');
}


// All that is weighed
struct Choice
{
	Candidate	fAll[2 * kMostGuesses + 1 + kMostLike];
	double		fValues[2 * kMostGuesses + 1 + kMostLike];
	long		fCount;
	long		fBest[2];			// each one's best, or -1;
	double		fFirst[2];			// its score;
	double		fAhead[2];			// and how far before the next word's

	double		Value(long i, InkWordChance chance, void* context) const;
	long		AddLike(const InkGuess* const* lists, const long* counts, InkWordsLike like, void* context);
	long		MoreLikeTheInk(long best, const InkGuess* const* lists, const long* counts, InkWordChance chance,
							   InkWordDistance distance, InkWordsLike like, void* context);
};


double
Choice::Value(long i, InkWordChance chance, void* context) const
{
	const Candidate& c = fAll[i];
	const double length = (double) strlen(c.fKey), tenth = fmin(length, 10) / 10;
	const bool rosettasBest = i == fBest[0], oursBest = i == fBest[1];
	const double under = c.fHas[0] ? fmin((c.fScore[0] - fFirst[0]) / 100, 6) : 6;
	const double ourUnder = c.fHas[1] ? fmin(fFirst[1] - c.fScore[1], 12) : 12;
	const bool word = IsAll(c.fKey, IsLetter), number = IsAll(c.fKey, IsDigit);
	const bool mixed = !number && strpbrk(c.fKey, "0123456789") != nullptr;
	bool listed = false;
	const double likely = word ? (chance(context, c.fText, &listed) + 20) / 5 : 0;
	const double facts[] =
	{
		(double) c.fHas[0], (double) c.fHas[1],
		(double) rosettasBest, (double) oursBest, (double) (rosettasBest && oursBest),
		under, ourUnder / 2,
		rosettasBest ? fmin(fFirst[0], 900) / 300 : 0, oursBest ? fmax(fFirst[1], -15) / 5 : 0, oursBest ? fmax(fFirst[1] / length, -4) : 0,
		rosettasBest ? fmin(fAhead[0], 600) / 200 : 0, oursBest ? fmin(fAhead[1], 12) / 4 : 0,
		likely, (double) listed,
		(double) number, (double) mixed, (double) !(word || number || mixed),
		(double) (number && c.fHas[0]), (double) (number && c.fHas[1]),
		(double) (length == 1), (double) (length == 2 && oursBest), (double) (length == 2 && rosettasBest),
		rosettasBest ? likely : 0, oursBest ? likely : 0,
		under * tenth, ourUnder * tenth / 2
	};
	static_assert(sizeof(facts) == sizeof(kWorth), "a worth for each fact");
	double value = 0;
	for (long j = 0; j < kFacts; j++)
		value += kWorth[j] * facts[j];
	return value;
}


// Words like the guesses put after them ==> how many there are now
long
Choice::AddLike(const InkGuess* const* lists, const long* counts, InkWordsLike like, void* context)
{
	for (int whose = 0; whose < 2; whose++)
	{
		// (a ? or ! passes for a letter: "crocodile?" is as like "crocodiles")
		const char* text = lists[whose][0].fText;
		if (text[0] != 0 && strchr("?!", text[strlen(text) - 1]) != nullptr)
			return fCount;
	}
	InkGuess near[kNear[0] + kNear[1]], more[kMostLike];
	long n = 0;
	for (int whose = 0; whose < 2; whose++)
		for (long i = 0; i < counts[whose] && i < kNear[whose]; i++)
			if (whose == 1 || lists[0][i].fScore < kLeftAsInk)
				near[n++] = { lists[whose][i].fText, fabs(lists[whose][i].fScore - lists[whose][0].fScore) / kOfASlip[whose] };
	const long found = like(context, near, n, more, kMostLike);
	for (long i = 0; i < found; i++)
		fCount = Add(fAll, fCount, more[i].fText, 1, more[i].fScore);
	return fCount;
}


// The guess to take in place of the best for being more like the ink, or the best
long
Choice::MoreLikeTheInk(long best, const InkGuess* const* lists, const long* counts, InkWordChance chance,
					   InkWordDistance distance, InkWordsLike like, void* context)
{
	const char* start = fAll[best].fText;
	while (IsMark(*start))
		start++;
	const bool capital = *start >= 'A' && *start <= 'Z';
	char bests[kLongestGuess], word[kLongestGuess];
	WordOf(fAll[best].fText, capital, bests);
	const double far = distance(context, bests, INFINITY);
	if (!(far >= 0))
		return best;
	if (like != nullptr && fBest[0] >= 0 && fBest[1] >= 0 && fBest[0] != fBest[1])
		for (long i = fCount, count = AddLike(lists, counts, like, context); i < count; i++)
			fValues[i] = Value(i, chance, context);
	long chosen = best;
	double most = 0;
	for (long i = 0; i < fCount; i++)
	{
		const double under = fValues[best] - fValues[i];
		const double farthest = far - (under + most) / kUnlike;		// that it may be, to be taken
		if (farthest <= 0 || strpbrk(fAll[i].fKey, "0123456789") != nullptr)
			continue;							// (a "9" may be more like a "g" than the writer's own: "ho9ht")
		WordOf(fAll[i].fText, capital, word);
		if (strcmp(word, bests) == 0)
			continue;
		const double its = distance(context, word, farthest + 1e-6), gain = kUnlike * (far - its) - under;
		if (its >= 0 && gain > most)
		{
			most = gain;
			chosen = i;
		}
	}
	return chosen;
}


const char*
ChooseInkGuess(const InkGuess* rosettas, long rosettaCount, const InkGuess* ours, long ourCount, const char* other,
			   InkWordChance chance, void* context, InkWordDistance distance, InkWordsLike like, double* ahead)
{
	if (ahead != nullptr)
		*ahead = kSureAhead;
	Choice c = {};
	Candidate* const all = c.fAll;
	const InkGuess* const lists[2] = { rosettas, ours };
	const long counts[2] = { rosettaCount < kMostGuesses ? rosettaCount : kMostGuesses, ourCount < kMostGuesses ? ourCount : kMostGuesses };
	for (int whose = 0; whose < 2; whose++)
	{
		c.fBest[whose] = -1;
		for (long i = 0; i < counts[whose]; i++)
		{
			c.fCount = Add(all, c.fCount, lists[whose][i].fText, whose, lists[whose][i].fScore);
			for (long j = 0; c.fBest[whose] < 0 && j < c.fCount; j++)
				if (all[j].fHas[whose])
					c.fBest[whose] = j;
		}
	}
	c.fCount = Add(all, c.fCount, other, -1, 0);
	if (c.fCount == 0)
		return nullptr;
	const long best = c.fBest[0], oursBest = c.fBest[1];
	if (best >= 0 && Stands(all[best], oursBest >= 0 ? &all[oursBest] : nullptr))
		return all[best].fText;

	c.fFirst[0] = best >= 0 ? all[best].fScore[0] : kLeftAsInk;
	c.fFirst[1] = oursBest >= 0 ? all[oursBest].fScore[1] : 0;
	c.fAhead[0] = 600;
	c.fAhead[1] = 12;
	bool some[2] = { false, false };
	for (long i = 0; i < c.fCount; i++)
		for (int whose = 0; whose < 2; whose++)
			if (all[i].fHas[whose] && i != c.fBest[whose])
			{
				const double far = whose == 0 ? all[i].fScore[0] - c.fFirst[0] : c.fFirst[1] - all[i].fScore[1];
				c.fAhead[whose] = some[whose] ? fmin(c.fAhead[whose], far) : far;
				some[whose] = true;
			}

	long chosen = 0;
	for (long i = 0; i < c.fCount; i++)
	{
		c.fValues[i] = c.Value(i, chance, context);
		if (c.fValues[i] > c.fValues[chosen])
			chosen = i;
	}
	if (distance != nullptr && best >= 0 && c.fFirst[0] < kLeftAsInk && strpbrk(all[best].fText, "0123456789") == nullptr)
		chosen = c.MoreLikeTheInk(chosen, lists, counts, chance, distance, like, context);
	if (ahead != nullptr)
		for (long i = 0; i < c.fCount; i++)
			if (i != chosen)
				*ahead = fmin(*ahead, c.fValues[chosen] - c.fValues[i]);
	return all[chosen].fText;
}
