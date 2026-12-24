// Which of Rosetta's guesses and the ink reader's goes first: for join.cpp.
// The choice (the weights of newton-re's WordChooser.cpp): 1024 is 1
enum { kOurs = 5, kLanguage = 154, kInk = 256, kNotOurs = 12 * 1024, kNotRosettas = 150, kNoWord = -14131, kListed = -9 * 1024,
	kUnsure = -12 * 1024, kUnsureLetter = -1536 };	// (a best guess of ours under kUnsure, and under kUnsureLetter for each letter, says nothing)

#include "rules.inc"

/*---- choosing ----*/

static int32_t
Language(const SmallWords* w, const char* s)	// how common, a natural logarithm
{
	long n = Size(s), count = 0;
	while (n > 0 && IsMark(*s)) s++, n--;
	while (n > 0 && IsMark(s[n - 1])) n--;
	if (IsDecade(s)) return kListed;
	uint32_t places[2][kMostPlaces]; int common = 0;
	for (long i = 0; i < n; i++)
	{
		count = NextPlaces(w, i > 0 ? places[i & 1] : nullptr, count, Lower(s[i]), places[~i & 1], &common);
		if (count == 0 && (common == 0 || i + 1 < n)) return kNoWord;
	}
	return common == 0 ? kNoWord : kListed + (WordBonus(common) >> 6);
}

static inline bool	Listed(const SmallWords* w, const char* s)	{ return Language(w, s) != kNoWord; }

static int32_t
Value(const SmallWords* w, const char* s, int32_t score, const WholeWord* ours, long count)		// the lower the better
{
	int32_t far = count > 0 ? kNotOurs : 0;
	for (long i = 0; i < count; i++)
	{
		const int32_t d = (ours[0].fScore - ours[i].fScore) >> 6;
		if (d < far && SameWord(s, ours[i].fText)) far = d;
	}
	return ((score * 10486) >> 10) - ((kLanguage * Language(w, s)) >> 10) + ((kInk * far) >> 10);
}

static const char*
Choose(const SmallWords* w, char** words, const UniChar* scores, long count, const WholeWord* ours, long ourCount)
{
	if (ourCount > 0 && ours[0].fScore >> 6 < kUnsure)
	{
		long letters = 0;
		for (const char* p = ours[0].fText; *p != 0; p++) letters += IsLetter(*p);
		if (ours[0].fScore >> 6 < kUnsureLetter * letters) ourCount = 0;
	}
	const char* best = words[0]; int32_t least = 0;
	for (long i = 0; i < count; i++)
	{
		const int32_t v = Value(w, words[i], scores[i], ours, ourCount);
		if (i == 0 || v < least) least = v, best = words[i];
	}
	if (ourCount > 0 && ours[0].fScore < 0 && Language(w, words[0]) > kListed) ourCount = 0;		// (a frequent word stays, if ours is unsure: "now" was made "wide")
	for (long i = 0; i < ourCount; i++)		// (also one that Rosetta has far down: "wonder" lost to "wondw" for that)
	{
		const int32_t v = Value(w, ours[i].fText, scores[0] + kNotRosettas, ours, ourCount);
		if (v < least) least = v, best = ours[i].fText;
	}
	return best;
}
