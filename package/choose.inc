// Which of Rosetta's guesses and the ink reader's goes first: for join.cpp, after letters.inc.
// The choice (the weights of newton-re's WordChooser.cpp): 1024 is 1
enum { kOurs = 5, kLanguage = 154, kInk = 256, kNotOurs = 12 * 1024, kNotRosettas = 150, kNoWord = -14131, kListed = -9 * 1024,
	kUnsure = -18 * 1024, kUnsureLetter = -2304,	// (a best guess of ours under kUnsure, and under kUnsureLetter for each letter, says nothing)
	kUnlike = 12 };	// (what a distance of 1 from the ink costs a guess: 10 to 40 do as well)

#include "rules.inc"

/*---- choosing ----*/

#ifdef USER_WORDS
static int32_t Built(const SmallWords* w, const char* s, bool small);
static int32_t
Language(const SmallWords* w, const char* s, bool small = false)	// how common; a word on the user's list alone: as -10
{
	SmallWords rom = *w;
	rom.fLists[kUserList] = nullptr;
	const int32_t v = Built(&rom, s, small);
	return v == kNoWord && w->fLists[kUserList] != nullptr && Built(w, s, small) != kNoWord ? kListed - 1024 : v;
}
static int32_t
Built(const SmallWords* w, const char* s, bool small)
#else
static int32_t
Language(const SmallWords* w, const char* s, bool small = false)
#endif
// how common, a natural logarithm; `small`: only as a word that begins small
{
	long n = Size(s), count = 0;
	while (n > 0 && IsMark(*s)) s++, n--;
	while (n > 0 && IsMark(s[n - 1])) n--;
	if (IsDecade(s)) return kListed;
	uint32_t places[2][kMostPlaces]; int common = 0;
	for (long i = 0; i < n; i++)
	{
		count = NextPlaces(w, i > 0 ? places[i & 1] : nullptr, count, Lower(s[i]), places[~i & 1], &common, small && i == 0);
		if (count == 0 && (common == 0 || i + 1 < n)) return kNoWord;
	}
	return common == 0 ? kNoWord : kListed + (WordBonus(common) >> 6);
}

static inline bool	Listed(const SmallWords* w, const char* s)	{ return Language(w, s) != kNoWord; }
static inline bool	ListedSmall(const SmallWords* w, const char* s)	{ return Language(w, s, true) != kNoWord; }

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

// The text without the marks around it, small but for the first letter, which is a capital or not as they all are
static bool
Bare(const char* s, bool capital, char* to)
{
	long n = Size(s);
	while (n > 0 && IsMark(*s)) s++, n--;
	while (n > 0 && IsMark(s[n - 1])) n--;
	if (n < 1 || n > 39) return false;
	for (long i = 0; i < n; i++) to[i] = Lower(s[i]);
	to[n] = 0;
	if (capital && *to >= 'a' && *to <= 'z') *to = (char) (*to - 32);
	return true;
}

// far(text, most) ==> how far the ink is from the text drawn in the writer's letters (letters.inc), under 0: not known
template<class Far> static const char*
Choose(const SmallWords* w, char** words, const UniChar* scores, long count, const WholeWord* ours, long ourCount, Far far)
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
	const long added = ourCount > 0 && ours[0].fScore < 0 && Language(w, words[0]) > kListed ? 0 : ourCount;		// (a frequent word stays, if ours is unsure: "now" was made "wide")
	for (long i = 0; i < added; i++)		// (also one that Rosetta has far down: "wonder" lost to "wondw" for that)
	{
		const int32_t v = Value(w, ours[i].fText, scores[0] + kNotRosettas, ours, ourCount);
		if (v < least) least = v, best = ours[i].fText;
	}
	// another that is little worse, and more like the ink
	const char* first = best; char bare[40], other[40];
	while (IsMark(*first)) first++;
	const bool capital = *first >= 'A' && *first <= 'Z';
	const int32_t its = Bare(best, capital, bare) ? far(bare, kTooFar) : -1;
	if (its < 0) return best;
	int32_t most = 0;
	for (long i = 0; i < count + added; i++)
	{
		const char* s = i < count ? words[i] : ours[i - count].fText;
		const int32_t under = Value(w, s, i < count ? scores[i] : scores[0] + kNotRosettas, ours, ourCount) - least, farthest = its - (under + most) / kUnlike;
		bool digits = false;
		for (const char* p = s; *p != 0; p++) digits = digits || (*p >= '0' && *p <= '9');		// (a "9" may be more like a "g" than the writer's own)
		if (farthest <= 0 || digits || !Bare(s, capital, other) || Equal(other, bare) || !Listed(w, s) || (Size(other) == 2 && Language(w, s) == kListed)) continue;		// ("ot" is listed: it went before "of")
		const int32_t d = far(other, farthest);
		if (d >= 0 && d < farthest) most = kUnlike * (its - d) - under, best = s;
	}
	return best;
}
