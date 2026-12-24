// Which of Rosetta's guesses and the ink reader's goes first: for join.cpp.
// The choice (the weights of newton-re's WordChooser.cpp): 1024 is 1
enum { kOurs = 5, kLanguage = 154, kInk = 205, kNotOurs = 8 * 1024, kNotRosettas = 150, kInkScore = 900, kNoWord = -14131, kListed = -9 * 1024,
	kUnsure = -12 * 1024 };			// (a best guess of ours under it says nothing; at -8 four of 226 right words were lost)

/*---- choosing ----*/

static inline bool	IsLetter(char c)	{ return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static inline bool	IsMark(char c)		{ for (const char* p = ".,?!;:\"()"; *p != 0; p++) if (*p == c) return true; return false; }
static inline bool	IsWordChar(char c)	{ return IsLetter(c) || (c >= '0' && c <= '9') || (Byte) c >= 128; }
static inline char	Lower(char c)		{ return c >= 'A' && c <= 'Z' ? (char) (c + 32) : c; }
static long			Size(const char* s)	{ long n = 0; while (s[n] != 0) n++; return n; }
static bool			Equal(const char* a, const char* b) { while (*a != 0 && *a == *b) a++, b++; return *a == *b; }

static bool
SameWord(const char* a, const char* b)			// but for capitals and marks
{
	const char* wholeA = a; const char* wholeB = b;
	for (bool some = false;; a++, b++, some = true)
	{
		while (*a != 0 && !IsWordChar(*a)) a++;
		while (*b != 0 && !IsWordChar(*b)) b++;
		if (Lower(*a) != Lower(*b)) return false;
		if (*a == 0) return some || Equal(wholeA, wholeB);
	}
}

static inline Word
Entry(const SmallWords* w, long i)
{
	const Byte* p = w->fEntries + 4 * i;
	return (Word) p[0] << 24 | (Word) p[1] << 16 | (Word) p[2] << 8 | p[3];
}

static int32_t
Language(const SmallWords* w, const char* s)	// how common, a natural logarithm
{
	long n = Size(s);
	while (n > 0 && IsMark(*s)) s++, n--;
	while (n > 0 && IsMark(s[n - 1])) n--;
	Word entry = Entry(w, 0);
	for (long i = 0; i < n; i++)
	{
		Word at = entry & 0xfffff;
		if (at == 0) return kNoWord;
		while ((char) ((entry = Entry(w, (long) at)) >> 25) != Lower(s[i]))
			if ((entry >> 24 & 1) != 0) return kNoWord; else at++;
	}
	const Word bonus = entry >> 20 & 15;
	return n == 0 || bonus == 0 ? kNoWord : kListed + (w->fBonus[bonus] >> 6);
}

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

// Rosetta's word needs no asking: a listed one, likely, and no other word near it (a gap of 120 let "Re" for "the" through, with "Be" 132 after),
// or one with a degree sign, which ours cannot write ("°F"; "°f" may be "of")
enum { kSureScore = 100, kSureGap = 150, kDegree = 0xa1 };
static bool
Sure(const SmallWords* w, char** words, const UniChar* scores, long count)
{
	bool degree = false, small = false;
	for (const char* p = words[0]; *p != 0; p++) degree = degree || (Byte) *p == kDegree, small = small || (*p >= 'a' && *p <= 'z');
	if (degree && !small) return true;
	if (scores[0] > kSureScore) return false;
	if (Language(w, words[0]) == kNoWord) return false;
	for (long i = 1; i < count; i++)
		if (scores[i] < scores[0] + kSureGap && !SameWord(words[i], words[0])) return false;
	return true;
}

static const char*
Choose(const SmallWords* w, char** words, const UniChar* scores, long count, const WholeWord* ours, long ourCount)
{
	if (ourCount > 0 && ours[0].fScore >> 6 < kUnsure) ourCount = 0;
	const char* best = words[0]; int32_t least = 0;
	for (long i = 0; i < count; i++)
	{
		const int32_t v = Value(w, words[i], scores[i], ours, ourCount);
		if (i == 0 || v < least) least = v, best = words[i];
	}
	for (long i = 0; i < ourCount; i++)
	{
		bool said = false;
		for (long j = 0; j < count && !said; j++) said = SameWord(words[j], ours[i].fText);
		if (said) continue;
		const int32_t v = Value(w, ours[i].fText, scores[0] + kNotRosettas, ours, ourCount);
		if (v < least) least = v, best = ours[i].fText;
	}
	return best;
}

// What Rosetta leaves as ink, or takes for a number, is a word only if ours is sure of it. Drawings come as ink, too, and a word is found in
// anything: 36 drawings were read as two letters at most, 400 numbers as a word of two letters or more with a chance of e^3.93 at most.
enum { kInkLetters = 4, kInkChance = -4 * 65536, kNumberLetters = 2, kNumberChance = 17 * 16384, kInkWordScore = 500 };
static bool
IsWord(const char* s, long least)		// letters and marks alone, and letters enough
{
	long letters = 0;
	for (; *s != 0; s++)
		if (IsLetter(*s)) letters++;
		else if (!IsMark(*s) && *s != '\'') return false;
	return letters >= least;
}

static bool
IsWordAfterAll(const WholeWord* ours, long count, bool ink)
{
	return count > 0 && ours[0].fScore >= (ink ? kInkChance : kNumberChance) && IsWord(ours[0].fText, ink ? kInkLetters : kNumberLetters);
}
