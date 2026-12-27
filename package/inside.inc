// Capitals inside a sentence: "The Sun" and "I Climb", where the writer's small letter has the capital's form. For join.cpp, and newton-re's
// WordChooser.cpp and HostInkReader.cpp, after rules.inc. A word list is anything ListedSmall(list, word) can be asked of: listed with a small first letter?

static inline bool
EndsSentence(const char* s)		// quotes and brackets after the mark do not matter
{
	long n = Size(s);
	while (n > 0 && (s[n - 1] == '"' || s[n - 1] == ')' || s[n - 1] == '\'')) n--;
	return n == 0 || s[n - 1] == '.' || s[n - 1] == '?' || s[n - 1] == '!';
}

struct Heights { int32_t fFirst, fRest; };	// of the first stroke, and from its foot up to the top of the others; fRest 0: there are none

template<class Point> static Heights		// (`unit`: a point's in 1; whole numbers come of it)
MeasureHeights(const Point* p, const long* counts, long strokes, int32_t unit = 1)
{
	int32_t top = INT32_MAX, foot = INT32_MIN, above = INT32_MAX;
	for (long s = 0; s < strokes; s++)
		for (long i = 0; i < counts[s]; i++, p++)
		{
			int32_t& least = s == 0 ? top : above;
			const int32_t y = (int32_t) (p->fY * unit);
			if (y < least) least = y;
			if (s == 0 && y > foot) foot = y;
		}
	return { foot - top, strokes < 2 || above >= foot ? 0 : foot - above };
}

// How tall the word's first letter is, in 64ths of a capital; 0: not known, or its capital has a form of its own
static inline int32_t
FirstHeight(const char* s, Heights h)
{
	const auto in = [](const char* set, char c) { while (*set != 0 && *set != c) set++; return *set != 0; };
	if (h.fRest == 0 || !in("cosuvwz", Lower(*s))) return 0;
	bool tall = false;
	while (*++s != 0) tall = tall || in("bdfhklti", *s);
	return h.fFirst * (tall ? 64 : 38) / h.fRest;		// (a word without tall letters is some 0.6 of a capital high)
}

// Of 1,080 words of one writer's 44 had such a capital: 23 mended, 2 spoiled, both after a period that was not read. (The limits are from 713 of them)
enum { kSmallHeight = 40, kCapitalHeight = 54,			// under: small, over: a capital; between them the ink reader says
	kCapitalMargin = 4 * 65536 };						// a capital there is rare, one in some 50 (e^4): so much likelier must its ink be

// The word chosen inside a sentence, with a small first letter in `room` if it was not written as a capital, and is no name; else as it is
// ours(i): the ink reader's guesses, the likeliest first. `scored`: the same with their chances, if a capital needs the margin; without, the first decides
template<class List, class Ours> static const char*
SmallInside(const List* w, const char* chosen, Ours ours, long count, Heights h, char* room, const WholeWord* scored = nullptr)
{
	const int32_t height = FirstHeight(chosen, h);
	if (*chosen < 'A' || *chosen > 'Z' || height > kCapitalHeight) return chosen;
	long n = 0; bool capitals = false;
	for (; chosen[n] != 0; n++)
	{
		if (n > 70 || (scored == nullptr && n > 0 && chosen[n] >= 'A' && chosen[n] <= 'Z')) return chosen;		// (an acronym)
		room[n] = Lower(chosen[n]);			// ("OF", too; an acronym is not listed, or not so in ours)
		capitals = capitals || (n > 0 && room[n] != chosen[n]);
	}
	room[n] = 0;
	bool small = height > 0 && height < kSmallHeight && !capitals;
	int32_t capital = INT32_MIN;
	for (long i = 0; i < count && !small; i++)
	{
		if (!SameWord(ours(i), chosen)) continue;
		if (*ours(i) == *room) { small = capital == INT32_MIN || scored[i].fScore + kCapitalMargin >= capital; break; }
		if (scored == nullptr) break;
		if (scored[i].fScore > capital) capital = scored[i].fScore;
	}
	return small && IsLetter(room[1]) && ListedSmall(w, room) ? room : chosen;		// ("climb" and "mark" are listed so, "paris" is not)
}
