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


const char*
ChooseInkGuess(const InkGuess* rosettas, long rosettaCount, const InkGuess* ours, long ourCount,
			   const char* other, InkWordChance chance, void* context)
{
	Candidate all[2 * kMostGuesses + 1];
	long count = 0, best[2] = { -1, -1 };		// each one's best
	const InkGuess* lists[2] = { rosettas, ours };
	const long counts[2] = { rosettaCount, ourCount };
	for (int whose = 0; whose < 2; whose++)
		for (long i = 0; i < counts[whose] && i < kMostGuesses; i++)
		{
			count = Add(all, count, lists[whose][i].fText, whose, lists[whose][i].fScore);
			for (long j = 0; best[whose] < 0 && j < count; j++)
				if (all[j].fHas[whose])
					best[whose] = j;
		}
	count = Add(all, count, other, -1, 0);
	if (count == 0)
		return nullptr;
	if (best[0] >= 0 && Stands(all[best[0]], best[1] >= 0 ? &all[best[1]] : nullptr))
		return all[best[0]].fText;

	// each one's best score, and how far before the next word's
	const double first[2] = { best[0] >= 0 ? all[best[0]].fScore[0] : 900, best[1] >= 0 ? all[best[1]].fScore[1] : 0 };
	double ahead[2] = { 600, 12 };
	bool some[2] = { false, false };
	for (long i = 0; i < count; i++)
		for (int whose = 0; whose < 2; whose++)
			if (all[i].fHas[whose] && i != best[whose])
			{
				const double far = whose == 0 ? all[i].fScore[0] - first[0] : first[1] - all[i].fScore[1];
				ahead[whose] = some[whose] ? fmin(ahead[whose], far) : far;
				some[whose] = true;
			}

	long chosen = 0;
	double most = 0;
	for (long i = 0; i < count; i++)
	{
		const Candidate& c = all[i];
		const double length = (double) strlen(c.fKey), tenth = fmin(length, 10) / 10;
		const bool rosettasBest = i == best[0], oursBest = i == best[1];
		const double under = c.fHas[0] ? fmin((c.fScore[0] - first[0]) / 100, 6) : 6;
		const double ourUnder = c.fHas[1] ? fmin(first[1] - c.fScore[1], 12) : 12;
		const bool word = IsAll(c.fKey, IsLetter), number = IsAll(c.fKey, IsDigit);
		const bool mixed = !number && strpbrk(c.fKey, "0123456789") != nullptr;
		bool listed = false;
		const double likely = word ? (chance(context, c.fText, &listed) + 20) / 5 : 0;
		const double facts[] =
		{
			(double) c.fHas[0], (double) c.fHas[1],
			(double) rosettasBest, (double) oursBest, (double) (rosettasBest && oursBest),
			under, ourUnder / 2,
			rosettasBest ? fmin(first[0], 900) / 300 : 0, oursBest ? fmax(first[1], -15) / 5 : 0, oursBest ? fmax(first[1] / length, -4) : 0,
			rosettasBest ? fmin(ahead[0], 600) / 200 : 0, oursBest ? fmin(ahead[1], 12) / 4 : 0,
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
		if (i == 0 || value > most)
		{
			most = value;
			chosen = i;
		}
	}
	return all[chosen].fText;
}
