// The self-test: ink and words made up for it, and one number for all of the answer. join.cpp reads them on the Newton before it
// takes over from Rosetta; selftest.cpp reads them on the computer that builds the package (build.py), to know what must come out; and
// small/test_arm.cpp does both ways. After SmallReader.h. (The comparison with the writer's
// letters, letters.inc, is not tried: it would take some 300 bytes more.)
// "hotel", laid out by hand, nobody's writing: a stroke's points, then x, y of each, in pixels; 0 ends
static const uint8_t kTestInk[] = {
	7,  6,16,  6,24,  6,32,  6,40,  6,48,  6,56,  6,64,
	7,  6,50,  9,43,  13,40,  17,42,  19,47,  19,55,  19,64,
	11,  33,40,  28,42,  25,48,  25,56,  28,62,  33,64,  37,61,  39,55,  39,48,  37,42,  33,40,
	7,  51,22,  51,32,  51,42,  51,52,  52,60,  55,64,  59,62,
	3,  45,40,  52,40,  59,40,
	12,  66,52,  71,52,  77,51,  78,46,  74,41,  70,40,  66,44,  65,52,  67,60,  72,64,  77,62,  80,59,
	8,  88,16,  88,24,  88,32,  88,40,  88,48,  88,56,  89,62,  92,64,
	0 };

// "held", "hold" and "hotel", as the ROM has its lists (WordLists.h writes them so); this stands for each of the three
static const uint8_t kTestList[] = { 'a', 7,  'h', 0x00,  'e', 0x44, 'l', 0x00, 'd', 0x30,  'o', 0x00,
	'l', 0x42, 'd', 0x30,  't', 0x00, 'e', 0x00, 'l', 0x30 };

enum { kTestPoints = 55, kTestStrokes = 7, kTestGuesses = 5 };

// `points` has room for kTestPoints, `counts` for kTestStrokes ==> how many strokes
static long
TestInk(WholePoint* points, long* counts)
{
	long strokes = 0;
	for (const uint8_t* p = kTestInk; *p != 0; )
	{
		const long size = *p++;
		counts[strokes++] = size;
		for (long i = 0; i < size; i++, p += 2)
			*points++ = { p[0] * 8, p[1] * 8 };
	}
	return strokes;
}

static inline void		TestWords(SmallWords* words)	{ for (long i = 0; i < kRomLists; i++) words->fLists[i] = kTestList; words->fLists[kUserList] = nullptr; }

// how many guesses, and every one's text and score
static uint32_t
TestSum(const WholeWord* guesses, long n)
{
	uint32_t sum = (uint32_t) n;
	for (long i = 0; i < n; i++)
	{
		const char* s = guesses[i].fText;
		do sum = sum * 33 + (uint8_t) *s; while (*s++ != 0);
		sum = sum * 33 + (uint32_t) guesses[i].fScore;
	}
	return sum;
}
