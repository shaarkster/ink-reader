// Which of Rosetta's guesses and the ink reader's goes first: for join.cpp.
// The choice (the weights of newton-re's WordChooser.cpp): 1024 is 1
enum { kOurs = 5, kLanguage = 154, kInk = 205, kNotOurs = 8 * 1024, kNotRosettas = 150, kInkScore = 900, kNoWord = -14131, kListed = -9 * 1024,
	kUnsure = -12 * 1024, kUnsureLetter = -1536 };	// (a best guess of ours under kUnsure, and under kUnsureLetter for each letter, says nothing)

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

static int32_t
Language(const SmallWords* w, const char* s)	// how common, a natural logarithm
{
	long n = Size(s), count = 0;
	while (n > 0 && IsMark(*s)) s++, n--;
	while (n > 0 && IsMark(s[n - 1])) n--;
	uint32_t places[2][kMostPlaces]; int common = 0;
	for (long i = 0; i < n; i++)
	{
		count = NextPlaces(w, i > 0 ? places[i & 1] : nullptr, count, Lower(s[i]), places[~i & 1], &common);
		if (count == 0 && (common == 0 || i + 1 < n)) return kNoWord;
	}
	return common == 0 ? kNoWord : kListed + (WordBonus(common) >> 6);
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

// Whether a word ends in marks nobody writes together (;" or ,?): what is left of a hurried last letter is easily read so. Fine are any one, dots,
// ! and ? in any order, and a quotation mark or bracket after . , ? ! or before any.
static bool
OddEnding(const char* s)
{
	const auto closes = [](char c) { return c == '"' || c == '\'' || c == ')'; };
	const auto asks = [](char c) { return c == '?' || c == '!'; };
	for (long i = Size(s) - 1; i > 0; i--)
	{
		const char a = s[i - 1], b = s[i];
		if (!(IsMark(a) || closes(a)) || !(IsMark(b) || closes(b))) return false;
		if (!closes(a) && !(a == '.' && b == '.') && !(asks(a) && asks(b)) && !(closes(b) && (asks(a) || a == '.' || a == ','))) return true;
	}
	return false;
}

// our guesses with odd endings made less likely, and put in order again
enum { kOddEnding = 2 * 65536 };
static void
Settle(WholeWord* ours, long count)
{
	for (long i = 0; i < count; i++)
		if (OddEnding(ours[i].fText)) ours[i].fScore -= kOddEnding;
	for (long i = 1; i < count; i++)
		for (long j = i; j > 0 && ours[j].fScore > ours[j - 1].fScore; j--) { const WholeWord w = ours[j]; ours[j] = ours[j - 1]; ours[j - 1] = w; }
}

// A degree sign has C or F after it: a degree and K, say, ==> Rosetta's guess that differs in that letter alone, if it is near; nullptr for none
enum { kDegreeGap = 150 };
static const char*
Degrees(char** words, const UniChar* scores, long count)
{
	const char* first = words[0]; long at = 0;
	while (first[at] != 0 && (Byte) first[at] != kDegree) at++;
	if (first[at] == 0 || !IsLetter(first[++at]) || first[at] == 'C' || first[at] == 'F') return nullptr;
	for (long i = 1; i < count; i++)
	{
		const char* s = words[i]; long j = 0;
		while (first[j] != 0 && (j == at ? s[j] == 'C' || s[j] == 'F' : s[j] == first[j])) j++;
		if (first[j] == 0 && s[j] == 0 && scores[i] <= scores[0] + kDegreeGap) return s;
	}
	return nullptr;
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
