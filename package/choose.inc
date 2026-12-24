// Which of Rosetta's guesses and the ink reader's goes first: for join.cpp.
// The choice (the weights of newton-re's WordChooser.cpp): 1024 is 1
enum { kOurs = 5, kLanguage = 154, kInk = 256, kNotOurs = 12 * 1024, kNotRosettas = 150, kInkScore = 900, kNoWord = -14131, kListed = -9 * 1024,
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

static bool
OnlyMarks(const char* s)	{ while (IsMark(*s)) s++; return *s == 0; }

static bool
IsDecade(const char* s)							// "60s", "'50s", "1980s": 1700 to 2099 of four digits
{
	if (*s == '\'') s++;
	long n = 0;
	while (s[n] >= '0' && s[n] <= '9') n++;
	if ((n != 2 && n != 4) || s[n - 1] != '0' || s[0] == '0' || s[n] != 's') return false;
	return (n == 2 || (s[0] == '1' && s[1] >= '7') || (s[0] == '2' && s[1] == '0')) && OnlyMarks(s + n + 1);
}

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

// t and h joined are easily an M to Rosetta, however sure: "Me" was "the" 60 times of 60, and so with "Mis", "Mat", "Mey", "Mink" ==> whether `s` is
// `rosettas` with th or Th for its M, but for marks
static bool
IsTh(const char* s, const char* rosettas)
{
	return rosettas[0] == 'M' && IsLetter(rosettas[1]) && Lower(s[0]) == 't' && s[1] == 'h' && SameWord(s + 2, rosettas + 1);
}

static bool
MaybeTh(const SmallWords* w, const char* rosettas)
{
	const long n = Size(rosettas);
	if (rosettas[0] != 'M' || n < 2 || n > 12) return false;
	char th[16] = "th";
	for (long i = 1; i <= n; i++) th[i + 1] = rosettas[i];
	return Language(w, th) != kNoWord;
}

// Rosetta's word needs no asking: a listed one, its score the best there is (up to 100, 14 of 1,900 words went wrong for it), and no other word near it (a gap of 120 let "Re" for "the" through, with "Be" 132 after),
// or one with a degree sign, which ours cannot write ("°F"; "°f" may be "of")
enum { kSureScore = 0, kSureGap = 150, kDegree = 0xa1 };
static bool
Sure(const SmallWords* w, char** words, const UniChar* scores, long count)
{
	if (MaybeTh(w, words[0])) return false;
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

// Numbers Rosetta misreads, or that would lose to a word: a decade ("60s", "'50s", "1980s") read with letters like its digits ("SOs"), and degrees
// with such letters or with the bar of a 5 as a hyphen ("s-5\xa1F?") ==> the number, in `room` (of kNumberRoom); nullptr for none
// Or one read with digits alone: "19705" for "1970s", "loo!" for "100!", if Rosetta has the right one near.
enum { kNumberGap = 60, kYearsGap = 100, kNumberRoom = 16 };
static char
Digit(char c)			// 0: like none
{
	if (c >= '0' && c <= '9') return c;
	for (const char* p = "S5s5O0o0I1l1Z2z2G6B8"; *p != 0; p += 2) if (*p == c) return p[1];
	return 0;
}

static bool
Decade(const char* s, char* room)
{
	long n = 0, digits = 0;
	if (*s == '\'') room[n++] = *s++;
	for (; Digit(*s) != 0 && *s != 's' && *s != 'o' && *s != 'l' && *s != 'z' && digits < 5; digits++) room[n++] = Digit(*s++);
	if ((digits != 2 && digits != 4) || room[n - 1] != '0' || room[n - 2] == '0') return false;
	if (digits == 4 && (room[n - 4] != '1' || room[n - 3] < '7') && (room[n - 4] != '2' || room[n - 3] != '0')) return false;		// ("1450s" is "1950s", if ours says so)
	if (*s == '\'') room[n++] = *s++;
	if (*s != 's' || !OnlyMarks(s + 1) || Size(s) >= kNumberRoom - n) return false;
	while ((room[n++] = *s++) != 0) {}
	return true;
}

static bool
Temperature(const char* s, char* room)
{
	long n = 0; bool digit = false;
	for (; *s != 0 && (Byte) *s != kDegree; s++)
	{
		if (Digit(*s) == 0 || n == 3) return false;
		digit = digit || Digit(*s) == *s; room[n++] = Digit(*s);
		if (s[1] == '-' && room[n - 1] == '5' && (*s != '5' || (n == 1 && s[2] == '5' && (Byte) s[3] == kDegree))) s++;
	}
	if (!digit || *s == 0 || (s[1] != 'C' && s[1] != 'F') || !OnlyMarks(s + 2) || Size(s) >= kNumberRoom - n) return false;
	while ((room[n++] = *s++) != 0) {}
	return true;
}

static bool
IsYears(const char* number, const char* s)		// "19705" and "1970s", 1700 to 2099
{
	const bool century = (number[0] == '1' && number[1] >= '7' && number[1] <= '9') || (number[0] == '2' && number[1] == '0');
	if (!century || number[2] < '0' || number[2] > '9' || number[3] != '0' || number[4] != '5' || !OnlyMarks(number + 5)) return false;
	for (long i = 0; i < 4; i++) if (s[i] != number[i]) return false;
	return s[4] == 's' && OnlyMarks(s + 5);
}

static bool
IsHundred(const char* letters, const char* s)	// "loo!" and "100!": an l or I, then o's, and as many digits
{
	if ((letters[0] != 'l' && letters[0] != 'I') || Lower(letters[1]) != 'o' || Lower(letters[2]) != 'o' || *s != '1') return false;
	for (letters++, s++; Lower(*letters) == 'o'; letters++, s++) if (*s != '0') return false;
	return OnlyMarks(letters) && OnlyMarks(s);
}

static const char*
Number(const SmallWords* w, char** words, const UniChar* scores, long count, char* room)
{
	if (Temperature(words[0], room)) return room;
	for (long i = 1; i < count; i++)
		if ((scores[i] <= scores[0] + kYearsGap && IsYears(words[0], words[i])) || (scores[i] <= scores[0] + kNumberGap && IsHundred(words[0], words[i]))) return words[i];
	bool digits = true;		// ("405" with "40s" near: the ink says which)
	for (const char* p = words[0]; *p != 0; p++) digits = digits && ((*p >= '0' && *p <= '9') || IsMark(*p));
	for (long i = 0; i < count && !digits; i++)
		if (scores[i] <= scores[0] + kNumberGap && Decade(words[i], room)) return i == 0 || Language(w, words[0]) == kNoWord ? room : nullptr;
	return nullptr;
}

// Rosetta's "Me" is "the" if ours has that near its best ("to", say): then it goes first
enum { kThGap = 65536 };
static void
MIsTh(const char* rosettas, WholeWord* ours, long count)
{
	for (long i = 0; i < count && ours[i].fScore >= ours[0].fScore - kThGap; i++)
		if (IsTh(ours[i].fText, rosettas))
		{
			WholeWord th = ours[i]; th.fScore = ours[0].fScore;
			for (; i > 0; i--) ours[i] = ours[i - 1];
			ours[0] = th;
			return;
		}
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

// Rosetta's lone digit is "I", much the commoner word, if ours is as good as sure
enum { kSureI = 43 * 6554 };
static bool
IsIAfterAll(const char* rosettas, const WholeWord* ours, long count)
{
	return count > 0 && ours[0].fScore >= kSureI && Equal(ours[0].fText, "I") && rosettas[0] >= '0' && rosettas[0] <= '9' && rosettas[1] == 0;
}

// Ours is a decade and Rosetta's a number that begins with the same digits, "19705" or "305"
static bool
IsDecadeAfterAll(const char* rosettas, const WholeWord* ours, long count)
{
	if (count < 1 || !IsDecade(ours[0].fText)) return false;
	const char* s = ours[0].fText;
	for (; *s != 's'; s++, rosettas++) if (Digit(*rosettas) != Digit(*s)) return false;
	return true;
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
