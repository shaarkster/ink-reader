#include "SmallReader.h"
extern "C"
{
void*	memcpy(void*, const void*, size_t);
void*	memset(void*, int, size_t);
int		memcmp(const void*, const void*, size_t);
int		strcmp(const char*, const char*);
}
#include "tables.inc"
#include "curves.inc"

const long	kInputs			= kCurveNumbers;
const long	kPerHeight		= 20;			// WholeMoves' steps
const long	kBeam			= 32;
const Whole	kLeastChance	= -10 * kOne;
const Whole	kUnlistedCost	= 4 * kOne;
const Whole	kSymbolCost		= kOne;
const Whole	kNever			= -(1 << 29);
const Whole	kLowest			= -(1 << 26);	// of one letter at one move

static inline long		Fours(long n)					{ return (n + 3) / 4; }
// (n + 4) / 5, for n to 1019: a division would need SMULL. By itself: clang 18 -O2, for ARM, took Fives(2 * h) for Fives(h) in OpenWhole's loop
__attribute__((noinline)) static long	Fives(long n)			{ return (n + 4) * 205 >> 10; }
#if defined(FOR_EINSTEIN) && defined(__arm__)		// Einstein has not signed byte loads with a register for the offset
static inline Whole		Load(const int8_t* p)			{ Whole v; __asm__("ldrsb %0, [%1]" : "=r"(v) : "r"(p), "m"(*p)); return v; }
#else
static inline Whole		Load(const int8_t* p)			{ return *p; }
#endif
static inline Whole		Load(const Short* p)			{ return *p; }
static inline void		Store(Short* p, Whole v)		{ *p = (int16_t) v; }
static inline Whole		Long(const uint8_t* p)
{
#if defined(__ARMEB__)
	if (((uintptr_t) p & 3) == 0)		// (big-endian as the file is)
		return *(const Whole*) p;
#endif
	return (Whole) ((uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]);
}

// the layers' numbers, which lie on their own boundaries (OpenWhole); the letters' own, after them, need not
#if defined(__ARMEB__)
static inline Whole		Long4(const uint8_t* p)			{ return *(const Whole*) p; }
#else
static inline Whole		Long4(const uint8_t* p)			{ return Long(p); }
#endif
static inline Whole		Load(const uint16_t* p)			{ return *(const UShort*) p; }
#if defined(__ARMEB__)
static inline Whole		Short2(const uint8_t* p)		{ return Load((const uint16_t*) p); }
#else
static inline Whole		Short2(const uint8_t* p)		{ return p[0] << 8 | p[1]; }
#endif

// a table's curve at x >= 0, straight between its points (under 0, which only a damaged network's sums that ran over can be: as far out)
template<class T> static inline Whole
Curve(const T* table, Whole x)
{
	if ((uint32_t) x >= (uint32_t) (12 * kOne))
		x = 12 * kOne;
	const long i = x >> 12;
	const Whole at = Load(table + i);
	return at + (((Load(table + i + 1) - at) * (x & 4095)) >> 12);
}
static inline Whole		Sigmoid(Whole x)	{ return x >= 0 ? kOne / 2 + Curve(kSigmoidOverHalf, x) : kOne / 2 - Curve(kSigmoidOverHalf, -x); }
static inline Whole		Tanh(Whole x)		{ x = x > 8 * kOne ? 8 * kOne : x < -8 * kOne ? -8 * kOne : x; return 2 * Sigmoid(2 * x) - kOne; }

static Whole
Log(Whole x)		// x >= 1
{
	Whole sum = 0;
	while (x >= 2 * kOne)
	{
		x = (x + 1) >> 1;
		sum += 45426;		// log 2
	}
	x -= kOne;
	const long i = x >> 10;
	const Whole at = Load(kLog + i);
	return sum + at + (((Load(kLog + i + 1) - at) * (x & 1023)) >> 10);
}

static Whole
AddChances(Whole a, Whole b)
{
	if (a < b)
	{
		const Whole c = a;
		a = b;
		b = c;
	}
	return b <= kNever / 2 || a - b >= 12 * kOne ? a : a + Curve(kLogOnePlusExp, a - b);
}


/*---- the network ----*/

const long	kSums	= 4 * 243;		// the room for the sums

static size_t
WaySize(long inputs, long h)	{ return (size_t) (4 * h * ((inputs == kInputs ? inputs : Fives(inputs)) + Fives(h)) + 4 * 8 * h); }		// (the first layer's are bytes)

bool
OpenWhole(WholeNetwork* net, const uint8_t* bytes, size_t size)
{
#if defined(__ARMEB__)
	if (((uintptr_t) bytes & 3) != 0)
		return false;
#endif
	if (size < 24 || memcmp(bytes, "NINK", 4) != 0 || Long(bytes + 4) != 6 || Long(bytes + 20) != kInputs)
		return false;
	net->fLetters = Long(bytes + 8);
	net->fHidden = Long(bytes + 12);
	net->fLayers = Long(bytes + 16);
	const long h = net->fHidden, letters = net->fLetters + 1;
	if (letters < 2 || letters > 128 || h < 1 || h > 128 || net->fLayers < 1 || net->fLayers > 8)
		return false;
	net->fAlphabet = (const char*) bytes + 24;
	net->fBytes = bytes + 24 + 4 * Fours(net->fLetters);		// (so that its numbers lie on their own boundaries)
	size_t all = (size_t) (24 + 4 * Fours(net->fLetters) + 2 * h * letters + 8 * letters);
	const uint8_t* p = net->fBytes;
	for (long i = 0; i < net->fLayers; i++)
		all += 2 * WaySize(i == 0 ? kInputs : 2 * h, h);
	if (size != all)
		return false;
	for (long i = 0; i < 2 * net->fLayers; i++)
	{
		const long inputs = i < 2 ? kInputs : 2 * h, plain = i < 2 ? 4 * h * kInputs : 0, codes = plain + 4 * h * ((i < 2 ? 0 : Fives(inputs)) + Fives(h));
		for (long k = plain; k < codes; k++)
			if (p[k] >= 243)
				return false;
		p += WaySize(inputs, h);
	}
	return true;
}

// the 243 sums five of -1, 0 and 1 can make of five values
static void
MakeSums(Whole* sums, const Whole* values, long n)
{
	long made = 1;
	sums[0] = 0;
	for (long k = 0; k < 5 && k < n; k++)
		sums[0] -= values[k];
	for (long k = 0; k < 5; k++)
	{
		const Whole v = k < n ? values[k] : 0;
		const Whole* const end = sums + made;
		Whole* to = sums + made;
#ifdef __arm__
		if (made > 1)			// three at a time, a third fewer instructions than the compiler's
		{
			Whole* more = to + made;
			for (const Whole* from = sums; from < end;)
				__asm__("ldmia %0!, {r4, r5, r6}\n add r4, r4, %3\n add r5, r5, %3\n add r6, r6, %3\n stmia %1!, {r4, r5, r6}\n"
						"add r4, r4, %3\n add r5, r5, %3\n add r6, r6, %3\n stmia %2!, {r4, r5, r6}" : "+r"(from), "+r"(to), "+r"(more) : "r"(v) : "r4", "r5", "r6", "memory");
			made *= 3;
			continue;
		}
#endif
		for (const Whole* from = sums; from < end; to++)
		{
			Whole w = *from++ + v;
			to[0] = w;
			to[made] = w + v;
			if (made == 1) break;		// (else a multiple of 3)
			w = *from++ + v;
			*++to = w;
			to[made] = w + v;
			w = *from++ + v;
			*++to = w;
			to[made] = w + v;
		}
		made *= 3;
	}
}

// to[g] += what the four tables have for each gate's codes
__attribute__((noinline)) static void
AddTables(Whole* to, const uint8_t* const* of, const Whole* sums, long gates, size_t apart)
{
	const uint8_t *p = of[0] + apart, *q = of[1] + apart, *r = of[2] + apart, *s = of[3] + apart;
	const Whole *second = sums + 243, *third = second + 243, *fourth = third + 243;
#ifdef __arm__
	__asm__("" : "+r"(second), "+r"(third), "+r"(fourth));		// (each in a register of its own: else the compiler adds to the first every time)
#endif
	for (Whole* const end = to + gates; to < end; to++)
		*to += sums[*p++] + second[*q++] + third[*r++] + fourth[*s++];
}

// How the sums change from the move before's: five values that have not changed take no time. Twenty values at a
// time while there are: a gate is then fetched and put back once for the four. `others`, if any, are the same values' sums
// for the other way's gates, whose codes are `apart` further on: the tables serve both.
static void
AddFives(Whole* to, const uint8_t* codes, const Whole* values, Whole* counted, long n, long gates, Whole* room, Whole* others = NULL, size_t apart = 0)
{
	Whole (*sums)[243] = (Whole (*)[243]) room;
	const uint8_t* of[4];
	long held = 0;
	for (long i = 0; i < n; i += 5, codes += gates)
	{
		Whole more[5];
		const long m = n - i < 5 ? n - i : 5;
		bool moved = false;
		for (long k = 0; k < m; k++)
		{
			more[k] = values[i + k] - counted[i + k];
			moved = moved || more[k] != 0;
		}
		if (!moved)
			continue;
		for (long k = 0; k < m; k++)
			counted[i + k] = values[i + k];
		MakeSums(sums[held], more, m);
		of[held++] = codes;
		if (held == 4)
		{
			AddTables(to, of, room, gates, 0);
			if (others != NULL)
				AddTables(others, of, room, gates, apart);
			held = 0;
		}
	}
	while (held-- > 0)
		for (long g = 0; g < gates; g++)
		{
			to[g] += sums[held][of[held][g]];
			if (others != NULL)
				others[g] += sums[held][of[held][apart + g]];
		}
}

// `kept`, if there is room: the way forwards leaves there what the inputs give the way back, for each move
static void
RunWay(const uint8_t* codes, const Whole* moves, const Short* in, long inputs, long h, long frames, bool backwards, Short* out, Whole* work, Whole* kept)
{
	const long wide = 4 * h;
	const uint8_t* byHidden = codes + wide * (in == NULL ? inputs : Fives(inputs));
	const uint8_t* rows = byHidden + wide * Fives(h);
	Whole* gates = work;
	Whole* fromInputs = work + wide;
	Whole* fromStates = work + 2 * wide;
	Whole* cell = work + 3 * wide;
	Whole* state = cell + h;
	Whole* countedStates = state + h;
	Whole* counted = countedStates + h;	// 2 * h
	Whole* values = counted + 2 * h;	// 2 * h
	Whole* sums = values + 2 * h;		// kSums
	memset(fromInputs, 0, (size_t) (2 * wide + 7 * h) * sizeof(Whole));
	for (long t = 0; t < frames; t++)
	{
		const long at = backwards ? frames - 1 - t : t;
		if (in != NULL && kept != NULL && backwards)
			fromInputs = kept + at * wide;
		else if (in != NULL)
		{
			for (long i = 0; i < inputs; i++)
				values[i] = Load(in + at * inputs + i) * 2;
			Whole* const others = kept != NULL ? kept + at * wide : NULL;
			if (others != NULL && t > 0)
				memcpy(others, others - wide, (size_t) wide * sizeof(Whole));
			else if (others != NULL)
				memset(others, 0, (size_t) wide * sizeof(Whole));
			AddFives(fromInputs, codes, values, counted, inputs, wide, sums, others, WaySize(inputs, h));
		}
		else			// (12 bits after the point: 9 * 127 of 64 heights at most fit)
		{
			memset(fromInputs, 0, (size_t) wide * sizeof(Whole));
			const int8_t* weights = (const int8_t*) codes;
			for (long i = 0; i < inputs; i++, weights += wide)
			{
				const Whole m = moves[at * inputs + i], v = m > 64 * kOne ? 4 * kOne : m < -64 * kOne ? -4 * kOne : (m + 8) >> 4;
				if (v != 0)
					for (long g = 0; g < wide; g++)
						fromInputs[g] += Load(weights + g) * v;
			}
		}
		AddFives(fromStates, byHidden, state, countedStates, h, wide, sums);
		for (long g = 0; g < wide; g++)
			gates[g] = Times(Short2(rows + 2 * g), fromInputs[g]) + Times(Short2(rows + 2 * (wide + g)), fromStates[g]) + Long4(rows + 4 * (wide + g));
		for (long i = 0; i < h; i++)
		{
			cell[i] = Times(Sigmoid(gates[h + i]), cell[i]) + Times(Sigmoid(gates[i]), Tanh(gates[2 * h + i]));
			state[i] = Times(Sigmoid(gates[3 * h + i]), Tanh(cell[i]));
		}
		for (long i = 0; i < h; i++)
		{
			const Whole v = state[i] >> 1;
			Store(out + at * 2 * h + i, v > 32767 ? 32767 : v < -32768 ? -32768 : v);
		}
	}
}

// the letters' chances at one move
static void
LetterRow(const WholeNetwork* net, const uint8_t* last, const Short* hidden, Whole* row)
{
	const long wide = 2 * net->fHidden, letters = net->fLetters + 1;
	const int8_t* weights = (const int8_t*) last;
	const uint8_t* times = last + wide * letters;
	memset(row, 0, (size_t) letters * sizeof(Whole));
	long i = 0;
	for (; i + 4 <= wide; i += 4, weights += 4 * letters)		// (four at a time: a sum is fetched and put back once for them)
	{
		const Whole v0 = Load(hidden + i) * 2, v1 = Load(hidden + i + 1) * 2, v2 = Load(hidden + i + 2) * 2, v3 = Load(hidden + i + 3) * 2;
		const int8_t *p = weights, *q = p + letters, *r = q + letters, *s = r + letters;
		for (long g = 0; g < letters; g++)
			row[g] += Load(p++) * v0 + Load(q++) * v1 + Load(r++) * v2 + Load(s++) * v3;
	}
	for (; i < wide; i++, weights += letters)
	{
		const Whole v = Load(hidden + i) * 2;
		for (long g = 0; g < letters; g++)
			row[g] += Load(weights + g) * v;		// (at most 127 * 65536 * 256 columns: it fits, a state being at most 1)
	}
	Whole most = kNever;
	for (long g = 0; g < letters; g++)
	{
		row[g] = (Whole) (Wide(row[g], Long(times + 4 * g)) >> 24) + Long(times + 4 * (letters + g));
		if (row[g] > most)
			most = row[g];
	}
	Whole sum = 0;
	for (long g = 0; g < letters; g++)
		if (most - row[g] < 12 * kOne)
		{
			const Whole x = most - row[g];
			sum += (uint32_t) x < 4096 ? kOne + (((Load(kExp + 1) - kOne) * x) >> 12) : Curve(kExp, x);		// (under 0: Curve's matter)
		}
	most += Log(sum);
	for (long g = 0; g < letters; g++)
	{
		row[g] -= most;
		if (row[g] < kLowest)
			row[g] = kLowest;
	}
}


/*---- the ink ----*/

// (for letters.inc, which compares along the points; the linker leaves it out of a package without)
long
WholeMoves(WholePoint* points, const long* counts, long strokes, Whole* moves, long most)
{
	long total = 0;
	for (long s = 0; s < strokes; s++)
		total += counts[s];
	if (total == 0)
		return 0;
	Whole left = points[0].fX, right = left, top = points[0].fY, bottom = top;
	for (long i = 0; i < total; i++)
	{
		if (points[i].fX < left)	left = points[i].fX;
		if (points[i].fX > right)	right = points[i].fX;
		if (points[i].fY < top)		top = points[i].fY;
		if (points[i].fY > bottom)	bottom = points[i].fY;
	}
	if ((int64_t) right - left > 1 << 30 || (int64_t) bottom - top > 1 << 30)
		return 0;
	const Whole height = bottom > top ? bottom - top : right > left ? right - left : 1;
	if ((right - left) / height >= 4000)
		return 0;
	const Whole x0 = points[0].fX;
	// 65536 * d / height, by one multiplication where all fits: `inverse` is short by under 1, so what it gives by 1 at most
	const Whole inverse = height > 2 ? (Whole) (((int64_t) 1 << 32) / height) : 0;
	const auto over = [&](Whole d) -> Whole {
		const Whole size = d < 0 ? -d : d;
		if (inverse == 0 || size >= 32768) return (Whole) (((int64_t) d * 65536) / height);
		Whole q = (Whole) (Wide(size << 16, inverse) >> 32);
		if ((size << 16) - q * height >= height) q++;
		return d < 0 ? -q : q; };
	for (long i = 0; i < total; i++)		// (once: each is asked for four times)
		points[i] = { over(points[i].fX - x0), over(points[i].fY - top) };
	#define X(i)	p[i].fX
	#define Y(i)	p[i].fY
	long n = 0;
	Whole lastX = 0, lastY = 0;
	const WholePoint* p = points;
	for (long s = 0; s < strokes; p += counts[s], s++)
	{
		if (counts[s] == 0)
			continue;
		int64_t length = 0;
		// a and b: the ends of the line from point `at`
		Whole ax = 0, ay = 0, bx = X(0), by = Y(0);
		const auto next = [&](long i) -> int64_t {
			ax = bx; ay = by; bx = X(i); by = Y(i);
			return Root((uint64_t) (Wide(bx - ax, bx - ax) + Wide(by - ay, by - ay))); };
		for (long i = 1; i < counts[s]; i++)
			length += next(i);
		if (Wide(length, (int64_t) kPerHeight) > (int64_t) most << 16)
			return 0;
		long steps = 1;
		if (length > 0)
		{
			steps = (long) ((Wide(length, (int64_t) kPerHeight) + 65535) >> 16);
			if (steps < 2)
				steps = 2;
		}
		if (n + steps > most)
			return 0;
		if (moves == NULL)
		{
			n += steps;
			continue;
		}
		long at = 0;
		ax = bx = X(0); ay = by = Y(0);
		int64_t before = 0, after = counts[s] > 1 ? next(1) : 0;
		// along: k * length / (steps - 1), its whole part and what is left over
		const int64_t whole = steps > 1 ? length / (steps - 1) : 0;
		const long rest = steps > 1 ? (long) (length - whole * (steps - 1)) : 0;
		int64_t along = 0; long spare = 0;
		for (long k = 0; k < steps; k++, n++)
		{
			if (k > 0)
			{
				along += whole; spare += rest;
				if (spare >= steps - 1) spare -= steps - 1, along++;
			}
			while (at + 2 < counts[s] && after <= along)
			{
				at++;
				before = after;
				after += next(at + 1);
			}
			Whole x = ax, y = ay;
			if (after > before)
			{
				const int64_t part = along > after ? after - before : along - before;
				x += (Whole) (Wide(part, (int64_t) (bx - x)) / (after - before));
				y += (Whole) (Wide(part, (int64_t) (by - y)) / (after - before));
			}
			moves[n * 3] = n > 0 ? x - lastX : 0;
			moves[n * 3 + 1] = n > 0 ? y - lastY : 0;
			moves[n * 3 + 2] = k == 0 ? kOne : 0;
			lastX = x;
			lastY = y;
		}
	}
	return n;
}
#undef X
#undef Y


/*---- the words: Apple's lists in the ROM ----*/

// An "Airus" list: 'a', its kind (the high four bits: bytes with each word), then a tree. A letter: itself; a byte (the high two bits: how the
// way to the next letter of the same place is written, 0 for none; 0x20 nothing follows; 0x10 a word ends); the rest of that way; the word's bytes;
// what follows it; the next letter of the same place.
static const struct { uint32_t fAt, fSize; uint8_t fKind; } kLists[kRomLists] =
	{ { 0x0069943c, 387360, 0x07 }, { 0x006f7d60, 68280, 0x07 }, { 0x0070ac74, 5541, 0x17 } };	// gEnum80sh_words, gEnum80spellcheck_ignore, gEnum81sh_common_freq_fwd
const uint32_t	kListsSum = 0x2b1de36e;

bool
OpenSmallWords(SmallWords* words, const uint8_t* rom)
{
	uint32_t sum = 0;
	words->fLists[kUserList] = nullptr;
	for (long i = 0; i < kRomLists; i++)
	{
		const uint8_t* p = rom + kLists[i].fAt;
		if ((uint32_t) Long(p) != kLists[i].fSize || p[4] != 'a' || p[5] != kLists[i].fKind)
			return false;
		words->fLists[i] = p + 4;
		for (const uint8_t* q = p + 4; q < p + 4 + kLists[i].fSize; q++)
			sum = (sum << 5 | sum >> 27) + *q;
	}
	return sum == kListsSum;		// (to the byte: the walks look no further)
}

// Every node NextPlaces could come to is looked at: each link leads forward, so a walk ends; no more nodes than a tree of this size has, so
// shared ones cannot make the check long; and a stack of 64 is deeper than any word
bool
CheckUserList(const uint8_t* list, size_t size)
{
	const long kDeepest = 64;
	if (size < 4 || size > kMostUserList || list[0] != 'a' || list[1] >> 4 != 1)
		return false;
	uint32_t waiting[kDeepest];
	long n = 0, left = (long) size / 2;
	for (waiting[n++] = 2; n > 0;)
	{
		const size_t at = waiting[--n];
		if (at + 2 > size || --left < 0)
			return false;
		const uint32_t flags = list[at + 1], way = flags >> 6;
		const size_t offsets = way == 2 ? 1 : way == 3 ? 3 : 0;
		const size_t next = at + 2 + offsets + ((flags & 0x10) != 0);		// (one attribute byte a word)
		if (next > size || n + 2 > kDeepest)
			return false;
		if (way != 0)
		{
			size_t on = flags & 15;
			for (size_t i = 0; i < offsets; i++)
				on = on << 8 | list[at + 2 + i];
			if (on >= size)
				return false;
			waiting[n++] = (uint32_t) (next + on);
		}
		if ((flags & 0x20) == 0)
			waiting[n++] = (uint32_t) next;
	}
	return true;
}

long
NextPlaces(const SmallWords* words, const uint32_t* from, long count, char letter, uint32_t* to, int* common, bool asIs)
{
	long n = 0;
	*common = 0;
	for (long i = 0; i < (from != NULL ? count : (long) kWordLists); i++)
	{
		const uint32_t list = from != NULL ? from[i] >> 30 : (uint32_t) i;
		const uint8_t* const start = words->fLists[list];
		if (start == nullptr)
			continue;
		const uint8_t* p = start + (from != NULL ? from[i] & 0x3fffffff : 2);
		const long bytes = start[1] >> 4;
		for (;;)
		{
			const uint32_t is = p[0], flags = p[1], way = flags >> 6;
			const uint8_t* next = p + 2 + (way == 2 ? 1 : way == 3 ? 3 : 0);
			const uint8_t* const extra = next;
			if ((flags & 0x10) != 0)
				next += bytes;
			if ((is >= 'A' && is <= 'Z' && !asIs ? is + 32 : is) == (uint32_t) (uint8_t) letter)
			{
				if ((flags & 0x10) != 0)
				{
					const int c = 1 + (bytes != 0 && list != kUserList ? *extra : 0);
					if (c > *common) *common = c;
				}
				if ((flags & 0x20) == 0 && n < kMostPlaces)
					to[n++] = list << 30 | (uint32_t) (next - start);
			}
			if (way == 0 || is >= (uint32_t) (uint8_t) letter)		// (the lists are in the order of their bytes, capitals first)
				break;
			uint32_t on = flags & 15;
			for (const uint8_t* q = p + 2; q < extra; q++)
				on = on << 8 | *q;
			p = next + on;
		}
	}
	return n;
}

// The beginnings of words met while one is read, looked up once while they are in the running: 0 is the empty one
const long	kMostPrefixes = 512, kMostHeld = 2048, kSteps = 2048;
struct alignas(4) Prefix
{
	UShort fFirst; uint8_t fCount, fCommon;
	Prefix() = default;
	Prefix(const Prefix& p)				{ memcpy((void*) this, &p, 4); }	// (as one word: else the two bytes are moved as a halfword)
	Prefix& operator=(const Prefix& p)	{ memcpy((void*) this, &p, 4); return *this; }
};
struct Prefixes
{
	Prefix		fAll[kMostPrefixes];
	uint32_t	fPlaces[kMostHeld], fStep[kSteps];		// fStep: from << 18 | letter << 11 | to, + 1 << 31
	long		fCount, fHeld, fSteps;
};

static long
Child(const SmallWords* words, Prefixes* all, long node, char letter)		// 0 for none
{
	const uint32_t key = 0x80000000 | (uint32_t) node << 18 | (uint32_t) (letter & 127) << 11;
	long slot = (long) (((uint32_t) node * 37 + (uint32_t) letter * 101) & (kSteps - 1));
	for (long tries = 0; all->fStep[slot] != 0; slot = (slot + 1) & (kSteps - 1))
	{
		if ((all->fStep[slot] & ~2047u) == key)
			return (long) (all->fStep[slot] & 2047);
		if (++tries == kSteps - 1)
			return 0;
	}
	long to = 0;
	const Prefix& from = all->fAll[node];
	if ((node == 0 || from.fCount != 0) && all->fCount < kMostPrefixes && all->fHeld + kMostPlaces <= kMostHeld)
	{
		int common;
		const long n = NextPlaces(words, node == 0 ? NULL : all->fPlaces + from.fFirst, from.fCount, letter, all->fPlaces + all->fHeld, &common, false);
		if (n > 0 || common != 0)
		{
			to = all->fCount++;
			Prefix& p = all->fAll[to];
			Store((Short*) &p.fFirst, (Whole) all->fHeld);
			p.fCount = (uint8_t) n; p.fCommon = (uint8_t) common;
			all->fHeld += n;
		}
	}
	all->fStep[slot] = key | (uint32_t) to;
	all->fSteps++;
	return to;
}


/*---- the search: InkReader.cpp's, a beginning kept as the one it came from and a letter ----*/

enum { kInWord, kMarks, kFree };

struct Beginning		// one of the beam
{
	char	fText[72];
	uint32_t fHash;		// of its text
	int32_t	fNode;
	Whole	fBlank, fLetter;
	uint8_t	fLength, fLast, fKind;
};
// "20" and "1970" before an s: of 207 decades 116 were read with a 5 for it, or without it, while an s cost what a letter does in no word. How much likelier
// a decade is than the number: "305" and "30s" are both met, "19705" hardly.
const Whole kDecade = kOne / 2, kYears = 3 * kOne;
static Whole
DecadeBonus(const Beginning& b, char letter)		// 0: none
{
	const char* s = b.fText; const long n = b.fLength;
	if (letter != 's' || b.fKind != kFree || b.fNode != 0 || (n != 2 && n != 4) || s[n - 1] != '0') return 0;
	for (long i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return 0;
	if (n == 2) return s[0] != '0' ? kDecade : 0;
	return (s[0] == '1' && s[1] >= '7') || (s[0] == '2' && s[1] == '0') ? kYears : 0;
}
struct Next				// what may be the next ones
{
	Whole	fLetter;
	Short	fNode;				// (under kMostPrefixes)
	uint8_t	fFrom, fColumn;		// which of the beam, and 64 times the kind; its letter more, column 0 for none: then it has fBlank[From()] too
	int		From() const		{ return fFrom & 63; }
	int		Kind() const		{ return fFrom >> 6; }
};
static_assert(kBeam <= 64 && sizeof(Next) == 8, "");
const long	kHashSize	= 1024;
const long	kMostNew	= 2048;
struct Search
{
	const char*	fAlphabet;
	Beginning	fBeam[2 * kBeam];
	Beginning*	fNow;
	Next		fNew[kMostNew];
	Whole		fBlank[kBeam];
	int32_t		fCount;
	Short		fHash[kHashSize], fMore[kMostNew];		// the last new one of each hash, and the one before each

	Whole		Blank(const Next& n) const	{ return n.fColumn == 0 ? fBlank[n.From()] : kNever; }
	Whole		Chance(const Next& n) const	{ return n.fColumn == 0 ? AddChances(fBlank[n.From()], n.fLetter) : n.fLetter; }
	uint32_t	Hash(const Beginning& b, int column) const	{ return column != 0 ? b.fHash * 33 + (unsigned char) fAlphabet[column - 1] : b.fHash; }

	bool	SameText(const Next& n, const Beginning& from, int column) const
	{
		const Beginning& other = fNow[n.From()];
		const int length = from.fLength + (column != 0);
		if (other.fLength + (n.fColumn != 0) != length)
			return false;
		if (&other == &from)
			return n.fColumn == column || (n.fColumn != 0 && column != 0 && fAlphabet[n.fColumn - 1] == fAlphabet[column - 1]);
		for (int i = 0; i < length; i++)
			if ((i < other.fLength ? other.fText[i] : fAlphabet[n.fColumn - 1]) != (i < from.fLength ? from.fText[i] : fAlphabet[column - 1]))
				return false;
		return true;
	}

	Next*	Find(int from, int column, int kind, long node)
	{
		const Beginning& b = fNow[from];
		if (b.fLength + (column != 0) >= 72)
			return NULL;
		const uint32_t text = Hash(b, column);
		// (in a word the text says which place it is: its number may be another since Tidy)
		const uint32_t hash = (text ^ (uint32_t) (kind * 31 + (kind == kInWord ? 0 : node))) * 2654435761u;
		Short* const last = fHash + (hash ^ hash >> 15) % kHashSize;
		for (Whole i = Load(last); i >= 0; i = Load(fMore + i))
		{
			Next& n = fNew[i];
			if (n.Kind() == kind && (kind == kInWord || Load(&n.fNode) == node) && Hash(fNow[n.From()], n.fColumn) == text && SameText(n, b, column))
				return &n;
		}
		if (fCount == kMostNew)
			return NULL;
		Store(fMore + fCount, Load(last));
		Store(last, fCount);
		Next& n = fNew[fCount++];
		Store(&n.fNode, (Whole) node);
		n.fLetter = kNever;
		n.fFrom = (uint8_t) (from | kind << 6);
		n.fColumn = (uint8_t) column;
		return &n;
	}
};

#ifndef TIDY_AT
#define TIDY_AT		2		// when half full (the test: at each move)
#endif
// Before any of its room can run out: only the beginnings still in the running are kept (their places lie in the same order as they do)
static void
Tidy(Prefixes* all, Beginning* beam, long held)
{
	if (all->fCount <= kMostPrefixes / TIDY_AT && all->fHeld <= kMostHeld / TIDY_AT && all->fSteps <= kSteps / TIDY_AT)
		return;
	uint32_t* const now = all->fStep;			// (free from here on: 0, or a beginning's new number)
	memset(now, 0, sizeof(all->fStep));
	for (long k = 0; k < held; k++)
		if (beam[k].fKind == kInWord)
			now[beam[k].fNode] = 1;
	long count = 1, places = 0;
	for (long i = 1; i < all->fCount; i++)
		if (now[i] != 0)
		{
			const Prefix p = all->fAll[i];
			for (long j = 0; j < p.fCount; j++)
				all->fPlaces[places + j] = all->fPlaces[p.fFirst + j];
			Prefix& to = all->fAll[count];
			Store((Short*) &to.fFirst, (Whole) places);
			to.fCount = p.fCount;
			to.fCommon = p.fCommon;
			places += p.fCount;
			now[i] = (uint32_t) count++;
		}
	for (long k = 0; k < held; k++)
		if (beam[k].fKind == kInWord && beam[k].fNode != 0)
			beam[k].fNode = (int32_t) now[beam[k].fNode];
	memset(now, 0, sizeof(all->fStep));
	all->fCount = count;
	all->fHeld = places;
	all->fSteps = 0;
}

size_t
SmallRoom(const WholeNetwork* net, long curves)
{
	const size_t h = (size_t) net->fHidden;
	const size_t states = (size_t) curves * 2 * h * sizeof(Short), search = sizeof(Search) + sizeof(Prefixes), network = (19 * h + kSums) * sizeof(Whole) + states;
	return (search > network ? search : network) + 128 * sizeof(Whole) + states + 8;		// (the search begins when the network is done)
}

// ==> the last layer's states, in `a`
static const Short*
HiddenRows(const WholeNetwork* net, const Whole* moves, long frames, Short* a, Short* b, Whole* work, Whole* kept, const uint8_t** last)
{
	if (net->fLayers % 2 == 0)
	{
		Short* c = a;
		a = b;
		b = c;
	}
	const long h = net->fHidden;
	const uint8_t* p = net->fBytes;
	const Short* in = NULL;
	for (long layer = 0; layer < net->fLayers; layer++)
	{
		const long inputs = layer == 0 ? kInputs : 2 * h;
		RunWay(p, moves, in, inputs, h, frames, false, a, work, kept);
		RunWay(p + WaySize(inputs, h), moves, in, inputs, h, frames, true, a + h, work, kept);
		p += 2 * WaySize(inputs, h);
		in = a;
		a = b;
		b = (Short*) in;
	}
	*last = p;
	return in;
}

long
ReadSmall(const WholeNetwork* net, const SmallWords* words, const Whole* moves, long frames, void* memory, WholeWord* out, long room)
{
	const long h = net->fHidden, columns = net->fLetters + 1;
	// (first what wants the pointers' own alignment)
	Search* search = (Search*) memory;
	Prefixes* prefixes = (Prefixes*) (search + 1);
	// the network's room and the search's are the same one; the last layer's states and the letters' row lie after it
	const size_t states = (size_t) frames * 2 * h * sizeof(Short);
	Short* hidden = (Short*) ((uint8_t*) memory + SmallRoom(net, frames) - 8 - states);
	Whole* row = (Whole*) hidden - 128;
	Whole* work = (Whole*) memory;
	const uint8_t* last;
	// (the search's room is the larger: for most words, what lies over is enough to keep one way's sums in)
	Whole* const kept = work + 19 * h + kSums + (states + 3) / sizeof(Whole);
	HiddenRows(net, moves, frames, hidden, (Short*) (work + 19 * h + kSums), work, (uint8_t*) row - (uint8_t*) kept >= (ptrdiff_t) (frames * 4 * h * (long) sizeof(Whole)) ? kept : NULL, &last);
	memset(prefixes->fStep, 0, sizeof(prefixes->fStep));
	memset(prefixes->fAll, 0, sizeof(Prefix));
	prefixes->fCount = 1;
	prefixes->fHeld = prefixes->fSteps = 0;
	search->fAlphabet = net->fAlphabet;
	Beginning* beam = search->fNow = search->fBeam;
	memset(beam, 0, sizeof(Beginning));
	beam[0].fLetter = kNever;
	long held = 1, found = 0;
	Whole base = 0;
	for (long t = 0; t < frames; t++)
	{
		LetterRow(net, last, hidden + t * 2 * h, row);
		int live[128], lives = 0;
		for (int i = 1; i < columns; i++)
			if (row[i] > kLeastChance)
				live[lives++] = i;
		Tidy(prefixes, beam, held);
		search->fCount = 0;
		memset(search->fHash, 0xff, sizeof(search->fHash));
		for (int k = 0; k < held; k++)
		{
			const Beginning& b = beam[k];
			const Whole both = AddChances(b.fBlank, b.fLetter);
			Next* same = search->Find(k, 0, b.fKind, b.fNode);
			if (same != NULL)
			{
				same->fFrom = (uint8_t) (k | b.fKind << 6);		// (the same text, if another came to it by a letter)
				same->fColumn = 0;
				search->fBlank[k] = both + row[0];
				if (b.fLast != 0)
					same->fLetter = AddChances(same->fLetter, b.fLetter + row[b.fLast]);
			}
			const bool atStart = b.fKind == kInWord && b.fNode == 0;
			const int bonus = b.fKind == kInWord && !atStart ? (int) prefixes->fAll[b.fNode].fCommon : 0;	// 0: no word ends here
			for (int j = 0; j < lives; j++)
			{
				const char letter = net->fAlphabet[live[j] - 1];
				const bool isBig = letter >= 'A' && letter <= 'Z', isLetter = isBig || (letter >= 'a' && letter <= 'z');
				const Whole chance = (live[j] == b.fLast ? b.fBlank : both) + row[live[j]];
				int kinds[3];
				long to[3];
				Whole more[3];
				int n = 0;
				if (b.fKind == kInWord && (!isBig || atStart))
				{
					const long child = Child(words, prefixes, b.fNode, isBig ? (char) (letter + 'a' - 'A') : letter);
					if (child != 0)
						kinds[n] = kInWord, to[n] = child, more[n++] = 0;
				}
				if ((bonus != 0 || (b.fKind == kMarks && b.fNode < 2) || b.fKind == kFree)
				 && (letter == '.' || letter == ',' || letter == '?' || letter == '!' || letter == ';' || letter == ':' || letter == '"' || letter == '\''))
					kinds[n] = kMarks, to[n] = b.fKind == kMarks ? b.fNode + 1 : 1, more[n++] = bonus != 0 ? WordBonus(bonus) : 0;
				if ((atStart || b.fKind == kFree) && letter != ' ')
				{
					const bool has = isLetter || (b.fKind == kFree && b.fNode == 1);
					kinds[n] = kFree, to[n] = has, more[n] = DecadeBonus(b, letter);
					if (more[n] == 0) more[n] = -(has ? kUnlistedCost : kSymbolCost);
					n++;
				}
				for (int i = 0; i < n; i++)
				{
					Next* next = search->Find(k, live[j], kinds[i], to[i]);
					if (next == NULL)
						continue;
					next->fLetter = AddChances(next->fLetter, chance + more[i]);
				}
			}
		}
		// the likeliest, in order; of two alike the first found
		Short order[kBeam];
		Whole chances[kBeam];
		held = 0;
		for (int i = 0; i < search->fCount; i++)
		{
			const Whole chance = search->Chance(search->fNew[i]);
			if (held == kBeam && chance <= chances[kBeam - 1])
				continue;
			long at = held < kBeam ? held++ : kBeam - 1;
			for (; at > 0 && chances[at - 1] < chance; at--)
			{
				Store(order + at, Load(order + at - 1));
				chances[at] = chances[at - 1];
			}
			Store(order + at, i);
			chances[at] = chance;
		}
		if (held == 0)
			return 0;
		const Whole most = chances[0];
		base = base < -(1 << 30) ? base : base + most;
		Beginning* after = beam == search->fBeam ? search->fBeam + kBeam : search->fBeam;
		for (long i = 0; i < held; i++)
		{
			const Next& n = search->fNew[Load(order + i)];
			const Beginning& from = beam[n.From()];
			Beginning& b = after[i];
			memcpy(b.fText, from.fText, from.fLength);
			b.fLength = from.fLength;
			if (n.fColumn != 0)
				b.fText[b.fLength++] = net->fAlphabet[n.fColumn - 1];
			b.fText[b.fLength] = 0;
			b.fHash = search->Hash(from, n.fColumn);
			b.fNode = Load(&n.fNode);
			b.fLast = n.fColumn != 0 ? n.fColumn : from.fLast;
			b.fKind = (uint8_t) n.Kind();
			b.fBlank = search->Blank(n) <= kNever / 2 ? kNever : search->Blank(n) - most;
			b.fLetter = n.fLetter <= kNever / 2 ? kNever : n.fLetter - most;
		}
		beam = search->fNow = after;
	}
	for (long k = 0; k < held; k++)
	{
		const Beginning& b = beam[k];
		const int bonus = b.fKind == kInWord && b.fNode != 0 ? (int) prefixes->fAll[b.fNode].fCommon : 0;
		if (b.fLength == 0 || (b.fKind == kInWord && bonus == 0))
			continue;
		const Whole score = base + AddChances(b.fBlank, b.fLetter) + (bonus != 0 ? WordBonus(bonus) : 0);
		long at = 0;
		while (at < found && strcmp(out[at].fText, b.fText) != 0)
			at++;
		if (at < found)
			out[at].fScore = AddChances(out[at].fScore, score);
		else if (found < room || score > out[found - 1].fScore)
		{
			at = found < room ? found++ : found - 1;
			memcpy(out[at].fText, b.fText, sizeof(b.fText));
			out[at].fScore = score;
		}
		else
			continue;
		for (; at > 0 && out[at - 1].fScore < out[at].fScore; at--)
		{
			const WholeWord w = out[at];
			out[at] = out[at - 1];
			out[at - 1] = w;
		}
	}
	return found;
}
