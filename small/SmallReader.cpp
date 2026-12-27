#include "SmallReader.h"
extern "C"
{
void*	memcpy(void*, const void*, size_t);
void*	memset(void*, int, size_t);
int		memcmp(const void*, const void*, size_t);
int		strcmp(const char*, const char*);
}
#include "tables.inc"

typedef int32_t Whole;
const Whole	kOne			= 65536;
const long	kInputs			= 3;
const long	kPerHeight		= 20;
const long	kBeam			= 32;
const Whole	kLeastChance	= -10 * kOne;
const Whole	kUnlistedCost	= 4 * kOne;
const Whole	kSymbolCost		= kOne;
const Whole	kNever			= -(1 << 29);
const Whole	kLowest			= -(1 << 26);	// of one letter at one move

static inline long		Fours(long n)					{ return (n + 3) / 4; }
#if defined(FOR_EINSTEIN) && defined(__arm__)		// Einstein has not the StrongARM's UMULL and the like: made of multiplications of halves, the same to the last bit
static inline Whole		Times(Whole a, Whole b)
{
	const uint32_t al = (uint32_t) a & 0xffff, bl = (uint32_t) b & 0xffff;
	return (Whole) ((uint32_t) (a >> 16) * (uint32_t) b + al * (uint32_t) (b >> 16) + (al * bl >> 16));
}
static inline int64_t	Wide(Whole a, Whole b)
{
	const uint32_t al = (uint32_t) a & 0xffff, bl = (uint32_t) b & 0xffff;
	const int32_t ah = a >> 16, bh = b >> 16;
	return (int64_t) ((uint64_t) (int64_t) (ah * bh) << 32) + (int64_t) ((uint64_t) (int64_t) (ah * (int32_t) bl) << 16)
		 + (int64_t) ((uint64_t) (int64_t) ((int32_t) al * bh) << 16) + (int64_t) (uint64_t) (al * bl);
}
static int64_t			Wide(int64_t a, int64_t b)			// the low 64 bits
{
	const uint32_t p = (uint32_t) a, q = (uint32_t) b, pl = p & 0xffff, ph = p >> 16, ql = q & 0xffff, qh = q >> 16;
	const uint64_t low = ((uint64_t) (ph * qh) << 32) + ((uint64_t) (ph * ql) << 16) + ((uint64_t) (pl * qh) << 16) + pl * ql;
	return (int64_t) (low + ((uint64_t) (p * (uint32_t) (b >> 32) + q * (uint32_t) (a >> 32)) << 32));
}
// ... nor has it halfword and signed byte loads and stores with a register for the offset
static inline Whole		Load(const int16_t* p)			{ Whole v; __asm__("ldrsh %0, [%1]" : "=r"(v) : "r"(p), "m"(*p)); return v; }
static inline Whole		Load(const int8_t* p)			{ Whole v; __asm__("ldrsb %0, [%1]" : "=r"(v) : "r"(p), "m"(*p)); return v; }
static inline void		Store(int16_t* p, Whole v)		{ __asm__("strh %2, [%1]" : "=m"(*p) : "r"(p), "r"(v)); }
#else
static inline Whole		Load(const int16_t* p)			{ return *p; }
static inline Whole		Load(const int8_t* p)			{ return *p; }
static inline void		Store(int16_t* p, Whole v)		{ *p = (int16_t) v; }
static inline Whole		Times(Whole a, Whole b)			{ return (Whole) (((int64_t) a * b) >> 16); }
static inline int64_t	Wide(int64_t a, int64_t b)		{ return a * b; }
static inline int64_t	Wide(Whole a, Whole b)			{ return (int64_t) a * b; }
#endif
static inline Whole		Long(const uint8_t* p)
{
#if defined(__ARMEB__)
	if (((uintptr_t) p & 3) == 0)		// (big-endian as the file is)
		return *(const Whole*) p;
#endif
	return (Whole) ((uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]);
}

// a table's curve at x >= 0, straight between its points (under 0, which only a damaged network's sums that ran over can be: as far out)
static inline Whole
Curve(const Whole* table, Whole x)
{
	if ((uint32_t) x >= (uint32_t) (12 * kOne))
		x = 12 * kOne;
	const long i = x >> 12;
	return table[i] + (((table[i + 1] - table[i]) * (x & 4095)) >> 12);
}
static inline Whole		Sigmoid(Whole x)	{ return x >= 0 ? Curve(kSigmoid, x) : kOne - Curve(kSigmoid, -x); }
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
	return sum + kLog[i] + (((kLog[i + 1] - kLog[i]) * (x & 1023)) >> 10);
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

static size_t
WaySize(long inputs, long h)	{ return (size_t) (4 * h * (Fours(inputs) + Fours(h)) + 4 * 12 * h); }

bool
OpenWhole(WholeNetwork* net, const uint8_t* bytes, size_t size)
{
	if (size < 24 || memcmp(bytes, "NINK", 4) != 0 || Long(bytes + 4) != 3 || Long(bytes + 20) != kInputs)
		return false;
	net->fLetters = Long(bytes + 8);
	net->fHidden = Long(bytes + 12);
	net->fLayers = Long(bytes + 16);
	const long h = net->fHidden, letters = net->fLetters + 1;
	if (letters < 2 || letters > 128 || h < 1 || h > 128 || net->fLayers < 1 || net->fLayers > 8)
		return false;
	net->fAlphabet = (const char*) bytes + 24;
	net->fBytes = bytes + 24 + net->fLetters;
	size_t all = (size_t) (24 + net->fLetters + 2 * h * letters + 8 * letters);
	const uint8_t* p = net->fBytes;
	for (long i = 0; i < net->fLayers; i++)
		all += 2 * WaySize(i == 0 ? kInputs : 2 * h, h);
	if (size != all)
		return false;
	for (long i = 0; i < 2 * net->fLayers; i++)
	{
		const long inputs = i < 2 ? kInputs : 2 * h, codes = 4 * h * (Fours(inputs) + Fours(h));
		for (long k = 0; k < codes; k++)
			if (p[k] >= 81)
				return false;
		p += WaySize(inputs, h);
	}
	return true;
}

// the 81 sums four of -1, 0 and 1 can make of four values
static void
MakeSums(Whole* sums, const Whole* values, long n)
{
	long made = 1;
	sums[0] = 0;
	for (long k = 0; k < 4 && k < n; k++)
		sums[0] -= values[k];
	for (long k = 0; k < 4; k++)
	{
		const Whole v = k < n ? values[k] : 0;
		for (long j = 0; j < made; j++)
		{
			sums[made + j] = sums[j] + v;
			sums[2 * made + j] = sums[j] + 2 * v;
		}
		made *= 3;
	}
}

// How the sums change from the move before's: four values which have all changed by no more than `still` since they were last counted wait
// till one has. (Sixteen values at a time while there are: a gate is then fetched and put back once for the four.)
#ifndef STILL
#define STILL		2048		// 1/32: a fifth of the sums less, and as many words right (package/README.md); 0 is exact
#endif
#ifdef COUNT_FOURS
long gFours, gDone;
#define COUNTED(x)	x
#else
#define COUNTED(x)
#endif
static void
AddFours(Whole* to, const uint8_t* codes, const Whole* values, Whole* counted, long n, long gates, Whole still)
{
	Whole sums[4][81];
	const uint8_t* of[4];
	long held = 0;
	for (long i = 0; i < n; i += 4, codes += gates)
	{
		Whole more[4];
		const long m = n - i < 4 ? n - i : 4;
		bool moved = false;
		for (long k = 0; k < m; k++)
		{
			more[k] = values[i + k] - counted[i + k];
			moved = moved || more[k] > still || more[k] < -still;
		}
		COUNTED(gFours++);
		if (!moved)
			continue;
		COUNTED(gDone++);
		for (long k = 0; k < m; k++)
			counted[i + k] = values[i + k];
		MakeSums(sums[held], more, m);
		of[held++] = codes;
		if (held == 4)
		{
			const uint8_t* p = of[0];
			const uint8_t* q = of[1];
			const uint8_t* r = of[2];
			const uint8_t* s = of[3];
			for (long g = 0; g < gates; g++)
				to[g] += sums[0][p[g]] + sums[1][q[g]] + sums[2][r[g]] + sums[3][s[g]];
			held = 0;
		}
	}
	while (held-- > 0)
		for (long g = 0; g < gates; g++)
			to[g] += sums[held][of[held][g]];
}

static void
RunWay(const uint8_t* codes, const Whole* moves, const int16_t* in, long inputs, long h, long frames, bool backwards, int16_t* out, Whole* work)
{
	const long wide = 4 * h;
	const uint8_t* byHidden = codes + wide * Fours(inputs);
	const uint8_t* rows = byHidden + wide * Fours(h);
	Whole* gates = work;
	Whole* fromInputs = work + wide;
	Whole* fromStates = work + 2 * wide;
	Whole* cell = work + 3 * wide;
	Whole* state = cell + h;
	Whole* countedStates = state + h;
	Whole* counted = countedStates + h;	// 2 * h (the first layer's 3 inputs with a single cell run on into values, which it does not use)
	Whole* values = counted + 2 * h;	// 2 * h
	memset(fromInputs, 0, (size_t) (2 * wide + 7 * h) * sizeof(Whole));
	for (long t = 0; t < frames; t++)
	{
		const long at = backwards ? frames - 1 - t : t;
		if (in != NULL)
			for (long i = 0; i < inputs; i++)
				values[i] = Load(in + at * inputs + i) * 2;
		AddFours(fromInputs, codes, in != NULL ? values : moves + at * inputs, counted, inputs, wide, in != NULL ? STILL : 0);
		AddFours(fromStates, byHidden, state, countedStates, h, wide, STILL);
		for (long g = 0; g < wide; g++)
			gates[g] = Times(Long(rows + 4 * g), fromInputs[g]) + Times(Long(rows + 4 * (wide + g)), fromStates[g]) + Long(rows + 4 * (2 * wide + g));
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
LetterRow(const WholeNetwork* net, const uint8_t* last, const int16_t* hidden, Whole* row)
{
	const long wide = 2 * net->fHidden, letters = net->fLetters + 1;
	const int8_t* weights = (const int8_t*) last;
	const uint8_t* times = last + wide * letters;
	memset(row, 0, (size_t) letters * sizeof(Whole));
	for (long i = 0; i < wide; i++, weights += letters)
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
			sum += Curve(kExp, most - row[g]);
	most += Log(sum);
	for (long g = 0; g < letters; g++)
	{
		row[g] -= most;
		if (row[g] < kLowest)
			row[g] = kLowest;
	}
}


/*---- the ink ----*/

static uint32_t
Root(uint64_t x)
{
	uint64_t root = 0, bit = (uint64_t) 1 << 62;
	while (bit > x)
		bit >>= 2;
	for (; bit != 0; bit >>= 2)
		if (x >= root + bit)
		{
			x -= root + bit;
			root = (root >> 1) + bit;
		}
		else
			root >>= 1;
	return (uint32_t) root;
}

long
WholeMoves(const WholePoint* points, const long* counts, long strokes, Whole* moves, long most)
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
	#define X(i)	((Whole) (((int64_t) (p[i].fX - x0) * 65536) / height))
	#define Y(i)	((Whole) (((int64_t) (p[i].fY - top) * 65536) / height))
	long n = 0;
	Whole lastX = 0, lastY = 0;
	const WholePoint* p = points;
	for (long s = 0; s < strokes; p += counts[s], s++)
	{
		if (counts[s] == 0)
			continue;
		int64_t length = 0;
		#define Step(i)	Root((uint64_t) (Wide(X(i) - X(i - 1), X(i) - X(i - 1)) + Wide(Y(i) - Y(i - 1), Y(i) - Y(i - 1))))
		for (long i = 1; i < counts[s]; i++)
			length += Step(i);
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
		int64_t before = 0, after = counts[s] > 1 ? Step(1) : 0;
		for (long k = 0; k < steps; k++, n++)
		{
			const int64_t along = steps > 1 ? (k == steps - 1 ? length : Wide((int64_t) k, length) / (steps - 1)) : 0;
			while (at + 2 < counts[s] && after <= along)
			{
				at++;
				before = after;
				after += Step(at + 1);
			}
			Whole x = X(at), y = Y(at);
			if (after > before)
			{
				const int64_t part = along > after ? after - before : along - before;
				x += (Whole) (Wide(part, (int64_t) (X(at + 1) - x)) / (after - before));
				y += (Whole) (Wide(part, (int64_t) (Y(at + 1) - y)) / (after - before));
			}
			moves[n * kInputs] = n > 0 ? x - lastX : 0;
			moves[n * kInputs + 1] = n > 0 ? y - lastY : 0;
			moves[n * kInputs + 2] = k == 0 ? kOne : 0;
			lastX = x;
			lastY = y;
		}
	}
	return n;
}


/*---- the words: Apple's lists in the ROM ----*/

// An "Airus" list: 'a', its kind (the high four bits: bytes with each word), then a tree. A letter: itself; a byte (the high two bits: how the
// way to the next letter of the same place is written, 0 for none; 0x20 nothing follows; 0x10 a word ends); the rest of that way; the word's bytes;
// what follows it; the next letter of the same place.
static const struct { uint32_t fAt, fSize; uint8_t fKind; } kLists[kWordLists] =
	{ { 0x0069943c, 387360, 0x07 }, { 0x006f7d60, 68280, 0x07 }, { 0x0070ac74, 5541, 0x17 } };	// gEnum80sh_words, gEnum80spellcheck_ignore, gEnum81sh_common_freq_fwd
const uint32_t	kListsSum = 0x2b1de36e;

bool
OpenSmallWords(SmallWords* words, const uint8_t* rom)
{
	uint32_t sum = 0;
	for (long i = 0; i < kWordLists; i++)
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

long
NextPlaces(const SmallWords* words, const uint32_t* from, long count, char letter, uint32_t* to, int* common, bool asIs)
{
	long n = 0;
	*common = 0;
	for (long i = 0; i < (from != NULL ? count : (long) kWordLists); i++)
	{
		const uint32_t list = from != NULL ? from[i] >> 30 : (uint32_t) i;
		const uint8_t* const start = words->fLists[list];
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
					const int c = 1 + (bytes != 0 ? *extra : 0);
					if (c > *common) *common = c;
				}
				if ((flags & 0x20) == 0 && n < kMostPlaces)
					to[n++] = list << 30 | (uint32_t) (next - start);
			}
			if (way == 0)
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
struct Prefix	{ uint16_t fFirst; uint8_t fCount, fCommon; };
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
			Store((int16_t*) &p.fFirst, (Whole) all->fHeld);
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
	uint32_t fHash;
	int32_t	fNode;
	Whole	fBlank, fLetter;
	uint8_t	fFrom, fColumn;		// which of the beam, and its letter more; column 0 for none
	uint8_t	fLast, fKind;
};
const long	kHashSize	= 4096;
const long	kMostNew	= 2048;
struct Search
{
	const char*	fAlphabet;
	Beginning	fBeam[2 * kBeam];
	Beginning*	fNow;
	Next		fNew[kMostNew];
	int32_t		fCount;
	int16_t		fHash[kHashSize];

	bool	SameText(const Next& n, const Beginning& from, int column) const
	{
		const Beginning& other = fNow[n.fFrom];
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
		const uint32_t text = column != 0 ? b.fHash * 33 + (unsigned char) fAlphabet[column - 1] : b.fHash;
		// (in a word the text says which place it is: its number may be another since Tidy)
		const uint32_t hash = (text ^ (uint32_t) (kind * 31 + (kind == kInWord ? 0 : node))) * 2654435761u;
		for (uint32_t slot = (hash ^ hash >> 15) % kHashSize;; slot = (slot + 1) % kHashSize)
		{
			const Whole held = Load(fHash + slot);
			if (held < 0)
			{
				if (fCount == kMostNew)
					return NULL;
				Store(fHash + slot, fCount);
				Next& n = fNew[fCount++];
				n.fHash = text;
				n.fNode = (int32_t) node;
				n.fBlank = n.fLetter = kNever;
				n.fFrom = (uint8_t) from;
				n.fColumn = (uint8_t) column;
				n.fLast = b.fLast;
				n.fKind = (uint8_t) kind;
				return &n;
			}
			Next& n = fNew[held];
			if (n.fHash == text && n.fKind == kind && (kind == kInWord || n.fNode == node) && SameText(n, b, column))
				return &n;
		}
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
			Store((int16_t*) &to.fFirst, (Whole) places);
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
SmallRoom(const WholeNetwork* net, long moves)
{
	const size_t h = (size_t) net->fHidden;
	return (size_t) moves * 4 * h * sizeof(int16_t) + (19 * h + 128) * sizeof(Whole) + sizeof(Search) + sizeof(Prefixes) + 8;
}

static const int16_t*
HiddenRows(const WholeNetwork* net, const Whole* moves, long frames, int16_t* a, int16_t* b, Whole* work, const uint8_t** last)
{
	const long h = net->fHidden;
	const uint8_t* p = net->fBytes;
	const int16_t* in = NULL;
	for (long layer = 0; layer < net->fLayers; layer++)
	{
		const long inputs = layer == 0 ? kInputs : 2 * h;
		RunWay(p, moves, in, inputs, h, frames, false, a, work);
		RunWay(p + WaySize(inputs, h), moves, in, inputs, h, frames, true, a + h, work);
		p += 2 * WaySize(inputs, h);
		in = a;
		a = b;
		b = (int16_t*) in;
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
	Whole* work = (Whole*) (prefixes + 1);
	memset(prefixes->fStep, 0, sizeof(prefixes->fStep));
	memset(prefixes->fAll, 0, sizeof(Prefix));
	prefixes->fCount = 1;
	prefixes->fHeld = prefixes->fSteps = 0;
	Whole* row = work + 19 * h;
	int16_t* a = (int16_t*) (row + 128);
	const uint8_t* last;
	const int16_t* hidden = HiddenRows(net, moves, frames, a, a + frames * 2 * h, work, &last);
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
				same->fBlank = AddChances(same->fBlank, both + row[0]);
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
					next->fLast = (uint8_t) live[j];
					next->fLetter = AddChances(next->fLetter, chance + more[i]);
				}
			}
		}
		// the likeliest, in order; of two alike the first found
		int16_t order[kBeam];
		Whole chances[kBeam];
		held = 0;
		for (int i = 0; i < search->fCount; i++)
		{
			const Whole chance = AddChances(search->fNew[i].fBlank, search->fNew[i].fLetter);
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
			const Beginning& from = beam[n.fFrom];
			Beginning& b = after[i];
			memcpy(b.fText, from.fText, from.fLength);
			b.fLength = from.fLength;
			if (n.fColumn != 0)
				b.fText[b.fLength++] = net->fAlphabet[n.fColumn - 1];
			b.fText[b.fLength] = 0;
			b.fHash = n.fHash;
			b.fNode = n.fNode;
			b.fLast = n.fLast;
			b.fKind = n.fKind;
			b.fBlank = n.fBlank <= kNever / 2 ? kNever : n.fBlank - most;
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
