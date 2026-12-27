// The writer's own letters, and how like a word's ink they are: full/InkLetters.cpp in whole numbers, for join.cpp.
// A guess is drawn in the letters, side by side, and laid over the ink as well as it can be by stretching both; what is left is its distance.
//
// The letters, one after the other: which (0-9, A-Z, a-z: 0 to 61, times 2, and 1 more for the second copy), how many strokes, how many points in each, and
// the points: right from its left end, in 32nds of an x-height, and down from kAbove over the top of an "x", in 64ths. A byte each: some 9 KB for all, twice.
enum { kLetterPlaces = 62, kLetterStrokes = 12, kLetterPoints = 250, kLetterRoom = 2 + kLetterStrokes + 2 * kLetterPoints, kAbove = 80,
	kLetterGap = 10, kLetterApart = 8, kMostDrawn = 24, kMostDrawnPoints = 1000 };

// Where the top and the foot of each letter usually are, in 64ths of an x-height from kAbove: the middle of 54 writers' (UJIpenchars2; network/CREDITS.txt)
static const uint8_t kEnds[kLetterPlaces][2] = {
	{48,146}, {43,148}, {50,146}, {47,149}, {34,148}, {48,145}, {39,145}, {38,144}, {44,150}, {43,155},
	{31,152}, {38,154}, {47,144}, {43,151}, {43,148}, {41,151}, {42,146}, {38,147}, {46,152}, {41,155}, {49,153}, {49,154}, {46,154},
	{48,148}, {53,148}, {42,150}, {54,158}, {42,151}, {48,151}, {47,146}, {46,145}, {52,149}, {47,155}, {41,154}, {41,161}, {42,152},
	{67,148}, {13,154}, {76,150}, {18,151}, {79,154}, {18,213}, {81,219}, {11,153}, {35,149}, {35,220}, {28,155}, {21,160}, {84,154},
	{85,152}, {82,148}, {84,202}, {88,208}, {84,151}, {79,155}, {21,147}, {80,150}, {81,151}, {87,155}, {79,155}, {80,206}, {75,152} };

static int32_t
LetterPlace(char c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : c >= 'a' && c <= 'z' ? c - 'a' + 36 : -1;
}

static int32_t
Root32(uint32_t x)
{
	uint32_t root = 0;
	for (uint32_t bit = 1u << 30; bit != 0; bit >>= 2)
		if (x >= root + bit) x -= root + bit, root = (root >> 1) + bit;
		else root >>= 1;
	return (int32_t) root;
}

// One letter as it was written, its size and place no matter ==> its bytes in `out` (kLetterRoom), 0: a dot, or far too much ink
static long
MakeLetter(int32_t place, int32_t copy, const WholePoint* p, const long* counts, long strokes, uint8_t* out)
{
	if (strokes < 1 || strokes > kLetterStrokes) return 0;
	long total = 0;
	for (long s = 0; s < strokes; s++) { if (counts[s] < 1 || counts[s] > 9999) return 0; total += counts[s]; }
	int32_t left = p[0].fX, right = left, top = p[0].fY, foot = top;
	for (long i = 0; i < total; i++)
	{
		if (p[i].fX < left) left = p[i].fX;
		if (p[i].fX > right) right = p[i].fX;
		if (p[i].fY < top) top = p[i].fY;
		if (p[i].fY > foot) foot = p[i].fY;
	}
	if (left < -(1 << 20) || right > 1 << 20 || top < -(1 << 20) || foot > 1 << 20) return 0;
	const int32_t wide = right - left, high = foot - top, usual = kEnds[place][1] - kEnds[place][0], size = high * 10 > wide * 3 ? high : wide;	// ("-" is measured by its width)
	if (size < 1) return 0;
	out[0] = (uint8_t) (place * 2 + copy); out[1] = (uint8_t) strokes;
	uint8_t* q = out + 2 + strokes; long all = 0;
	for (long s = 0; s < strokes; p += counts[s++])
	{
		long kept = 0; int32_t x = 0, y = 0;
		for (long i = 0; i < counts[s]; i++)
		{
			const int32_t a = ((p[i].fX - left) * usual / size + 1) >> 1, b = kEnds[place][1] - ((foot - p[i].fY) * usual + size / 2) / size;
			const int32_t dx = (a - x) * 2, dy = b - y;
			if (kept > 0 && (dx | dy) == 0) continue;
			if (kept > 0 && i < counts[s] - 1 && dx * dx + dy * dy < kLetterApart * kLetterApart) continue;
			if (a > 255 || b < 0 || b > 255 || ++all > kLetterPoints || ++kept > 255) return 0;
			*q++ = (uint8_t) (x = a); *q++ = (uint8_t) (y = b);
		}
		out[2 + s] = (uint8_t) kept;
	}
	return q - out;
}

struct Letters { const uint8_t* fBytes; long fSize; };		// (none: no size)

static long
LetterSize(const uint8_t* p, long room)		// 0: damaged
{
	if (room < 3 || p[0] >= 2 * kLetterPlaces || p[1] < 1 || p[1] > kLetterStrokes || room < 2 + p[1]) return 0;
	long points = 0;
	for (long s = 0; s < p[1]; s++) { if (p[2 + s] == 0) return 0; points += p[2 + s]; }
	const long size = 2 + p[1] + 2 * points;
	return points > kLetterPoints || size > room ? 0 : size;
}

// As they are written on the page (letters.ns.in), and kept: the same bytes, but the points are where they are in the letter's box, which is
// kBoxSide wide and high and begins at kBoxEdge: what goes over its edge is kept, too.
enum { kBoxSide = 160, kBoxEdge = 48, kBoxApart = 4 };

// One more stroke for `letter`, which has kLetterRoom and may have none yet; at(i): a point, in the box's measure ==> its size now; 0: not taken,
// and `letter` is spoilt
template<class At> static long
AddStroke(uint8_t* letter, long count, At at)
{
	const long strokes = letter[1], size = strokes == 0 ? 2 : LetterSize(letter, kLetterRoom);
	if (size == 0 || strokes >= kLetterStrokes || count < 1) return 0;
	for (long i = size; i > 2 + strokes; i--) letter[i] = letter[i - 1];
	long kept = 0, all = (size - 2 - strokes) / 2; int32_t x = 0, y = 0;
	uint8_t* q = letter + size + 1;
	for (long i = 0; i < count; i++)
	{
		WholePoint p = at(i);
		p.fX = p.fX < 0 ? 0 : p.fX > 255 ? 255 : p.fX; p.fY = p.fY < 0 ? 0 : p.fY > 255 ? 255 : p.fY;
		const int32_t dx = p.fX - x, dy = p.fY - y;
		if (kept > 0 && dx * dx + dy * dy < (i < count - 1 ? kBoxApart * kBoxApart : 1)) continue;
		if (++all > kLetterPoints) return 0;		// (250: a count is a byte)
		*q++ = (uint8_t) (x = p.fX); *q++ = (uint8_t) (y = p.fY); kept++;
	}
	letter[2 + strokes] = (uint8_t) kept; letter[1]++;
	return q - letter;
}

// All that are kept, made ready to compare, in `out`: no longer than they were; `points`: room for kLetterPoints ==> their size. A damaged one ends them
static long
MakeLetters(const uint8_t* p, long size, uint8_t* out, WholePoint* points)
{
	uint8_t* to = out;
	for (long n; (n = LetterSize(p, size)) > 0; p += n, size -= n)
	{
		long counts[kLetterStrokes];
		for (long s = 0; s < p[1]; s++) counts[s] = p[2 + s];
		const uint8_t* q = p + 2 + p[1];
		for (long i = 0; q < p + n; i++, q += 2) points[i] = { q[0], q[1] };
		to += MakeLetter(p[0] >> 1, p[0] & 1, points, counts, p[1], to);
	}
	return to - out;
}

static const uint8_t*
FindLetter(const Letters* l, int32_t place, int32_t copy)		// or the other copy; the letters are whole
{
	const uint8_t* other = nullptr;
	for (long at = 0; at < l->fSize; at += LetterSize(l->fBytes + at, l->fSize - at))
	{
		const uint8_t* p = l->fBytes + at;
		if (p[0] == place * 2 + copy) return p;
		if (p[0] >> 1 == place) other = p;
	}
	return other;
}

// Each step: its height in the word (0 to 128), which way the pen goes (64 is 1), and whether it was lifted before
typedef uint32_t Step;		// (a byte each, the height the highest; the lowest bit for the lifted pen)

static void
MakeSteps(const int32_t* moves, long n, Step* to)
{
	int32_t y = 0, top = 0, foot = 0;
	for (long i = 0; i < n; i++) { y += moves[3 * i + 1]; if (y < top) top = y; if (y > foot) foot = y; }
	const int32_t high = foot > top ? foot - top : 1;
	y = 0;
	for (long i = 0; i < n; i++, moves += 3, to++)
	{
		int32_t dx = moves[0], dy = moves[1];
		y += dy;
		while (dx > 16383 || dx < -16383 || dy > 16383 || dy < -16383) dx >>= 1, dy >>= 1;
		const int32_t length = Root32((uint32_t) (dx * dx + dy * dy)) + 1;
		*to = (uint32_t) (((y - top) * 128 + high / 2) / high) << 24 | ((uint32_t) (dx * 64 / length) & 255) << 16 | ((uint32_t) (dy * 64 / length) & 255) << 8 | (moves[2] != 0);
	}
}

enum { kRoots = 3400, kTooFar = 1 << 28 };				// (128^2 + 64^2 + ... are 53,248 at most, by sixteens)

__attribute__((always_inline)) static inline int32_t
Apart(int32_t height, int32_t right, int32_t down, Step a, Step b, const uint16_t* roots)		// (the first three are a's)
{
	const int32_t h = (int32_t) (b >> 24) - height, x = ((int32_t) (b << 8) >> 24) - right, y = ((int32_t) (b << 16) >> 24) - down;
	uint32_t d = (uint32_t) (h * h + x * x + y * y);
	if (((a ^ b) & 1) != 0) d += 4096;
	const uint16_t* const p = roots + (d >> 4);
#if defined(FOR_EINSTEIN) && defined(__arm__)
	int32_t v; __asm__("ldrh %0, [%1]" : "=r"(v) : "r"(p), "m"(*p)); return v;		// (Einstein has it not with a register for the offset)
#else
	return *p;
#endif
}
#define OF(a)	(int32_t) ((a) >> 24), (int32_t) ((a) << 8) >> 24, (int32_t) ((a) << 16) >> 24, a

// The cheapest way through both together, a step of each at a time, which counts twice, or of one alone, shared out over the steps
// of both: 1024 is 1; kTooFar if it is over `most`. Room in `row` for n + 2. Only the ways that may still end under it are
// gone on with: in each row the places from `first` to `last`, and those they lead to. (By itself: within Better it had too few registers)
__attribute__((noinline)) static int32_t
Between(const Step* a, long m, const Step* b, long n, int32_t* row, const uint16_t* roots, int32_t most)
{
	const int32_t steps = (int32_t) (m + n);
	int32_t over = kTooFar;
	if (most < kTooFar / steps) over = most * steps + steps - 1;
	else			// (no way is known yet: one straight through both is no cheaper than the cheapest)
	{
		over = 2 * Apart(OF(*a), *b, roots);
		for (long i = 0, j = 0;;)
		{
			const bool down = i + 1 < m && (j + 1 == n || (i + 1) * n <= (j + 1) * m), right = j + 1 < n && (i + 1 == m || (j + 1) * m <= (i + 1) * n);
			if (!down && !right) break;
			i += down; j += right;
			over += (down && right ? 2 : 1) * Apart(OF(a[i]), b[j], roots);
		}
	}
	int32_t *first = row, *last = row, *const end = row + n;
	const int32_t least = roots[0];
	row[0] = 0;
	over -= least * (int32_t) m;		// (what the rows to come cost at the least)
	for (const Step* const all = a + m; a < all; a++)
	{
		over += least;
		const Step at = *a;
		const int32_t height = (int32_t) (at >> 24), right = (int32_t) (at << 8) >> 24, down = (int32_t) (at << 16) >> 24;
		int32_t* to = first > row ? first : row + 1;
		const Step* q = b + (to - row - 1);
		int32_t *const from = to, corner = to[-1], left = kTooFar;
		to[-1] = kTooFar;
		for (; to <= last; to++)
		{
			const int32_t cost = Apart(height, right, down, at, *q++, roots), both = corner + 2 * cost;
			corner = *to;
			if (corner < left) left = corner;
			left += cost;
			if (both < left) left = both;
			*to = left;
		}
		for (; to <= end && (to == last + 1 || left <= over); to++)		// (nothing comes from the row before but the corner)
		{
			const int32_t cost = Apart(height, right, down, at, *q++, roots), both = corner + 2 * cost;
			corner = kTooFar;
			left += cost;
			if (both < left) left = both;
			*to = left;
		}
		while (--to >= from && *to > over) {}
		if (to < from) return kTooFar;
		last = to;
		for (first = from; *first > over; first++) {}
	}
	return last == end ? *end / steps : kTooFar;
}
#undef OF

// A word's ink made ready, and room for what is drawn beside it
struct Comparing
{
	const Letters*	fLetters;
	long			fSteps, fMost;			// the ink's; how many a drawing may have
	Step*			fInk;
	Step*			fDrawn;					// all in one block:
	int32_t*		fMoves;
	int32_t*		fRow;
	WholePoint*		fPoints;
	uint16_t*		fRoots;
};

static size_t
ComparingRoom(long steps, long most)
{
	return (size_t) (steps + most) * sizeof(Step) + (size_t) most * 12 + (size_t) (most + 2) * 4 + kMostDrawnPoints * sizeof(WholePoint) + kRoots * 2;
}

// `moves`: WholeMoves' of the ink
static void
BeginComparing(Comparing* c, const Letters* letters, const int32_t* moves, long steps, long most, void* room)
{
	c->fLetters = letters; c->fSteps = steps; c->fMost = most;
	c->fMoves = (int32_t*) room; c->fRow = c->fMoves + 3 * most; c->fPoints = (WholePoint*) (c->fRow + most + 2);
	c->fInk = (Step*) (c->fPoints + kMostDrawnPoints); c->fDrawn = c->fInk + steps; c->fRoots = (uint16_t*) (c->fDrawn + most);
	MakeSteps(moves, steps, c->fInk);
	uint32_t root = 0;
	for (uint32_t i = 0; i < kRoots; i++) { while (root * root < (i * 16 + 8) * 256) root++; c->fRoots[i] = (uint16_t) root; }		// (16 times the root)
}

// ==> how far the ink is from the text, 1024 is 1, by the nearer copy of the letters; under 0: it cannot be drawn; kTooFar: over `most`
static int32_t
FarFrom(Comparing* c, const char* text, int32_t most)
{
	int32_t least = -1;
	for (int32_t copy = 0; copy < 2; copy++)
	{
		long counts[kMostDrawn * 3], strokes = 0, points = 0, length = 0; int32_t x = 0;
		for (const char* s = text; *s != 0; s++, length++)
		{
			const int32_t place = LetterPlace(*s);
			const uint8_t* p = place >= 0 && length < kMostDrawn ? FindLetter(c->fLetters, place, copy) : nullptr;
			if (p == nullptr || strokes + p[1] > kMostDrawn * 3) return -1;
			const uint8_t* q = p + 2 + p[1]; int32_t wide = 0;
			for (long i = 0; i < p[1]; i++)
			{
				if (points + p[2 + i] > kMostDrawnPoints) return -1;
				counts[strokes++] = p[2 + i];
				for (long k = p[2 + i]; k > 0; k--, q += 2) { c->fPoints[points++] = { x + q[0] * 2, q[1] }; if (q[0] > wide) wide = q[0]; }
			}
			x += wide * 2 + kLetterGap;
		}
		const long n = length > 0 ? WholeMoves(c->fPoints, counts, strokes, c->fMoves, c->fMost) : 0;
		if (n < 1) return -1;
		MakeSteps(c->fMoves, n, c->fDrawn);
		const int32_t far = Between(c->fInk, c->fSteps, c->fDrawn, n, c->fRow, c->fRoots, least >= 0 && least < most ? least : most);
		if (least < 0 || far < least) least = far;
	}
	return least;
}
