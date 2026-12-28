// The ink as curves, for both readers (SmallReader.cpp, ../full/InkReader.cpp), which must make the very same of it: in whole numbers, 65536 is 1.
// Needs SmallReader.h and memset.
#if defined(__ARMEB__)
#define MINSIZE	__attribute__((minsize))		// (in a package)
#else
#define MINSIZE
#endif

typedef int32_t Whole;
const Whole	kOne			= 65536;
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
#else
static inline Whole		Times(Whole a, Whole b)			{ return (Whole) (((int64_t) a * b) >> 16); }
static inline int64_t	Wide(int64_t a, int64_t b)		{ return a * b; }
static inline int64_t	Wide(Whole a, Whole b)			{ return (int64_t) a * b; }
#endif

uint32_t
Root32(uint32_t x)
{
	uint32_t root = 0, bit = 1u << 30;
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
	return root;
}

static uint32_t
Root(uint64_t x)
{
	if (x >> 32 == 0)			// (as good as always)
		return Root32((uint32_t) x);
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

// The ink as curves, one for each movement of the pen. Lengths are in units, 2^15 to 2^16 to the ink's
// height, a shift away from the ink's own: only the finished rows are divided by the height, by one multiplication each.
const long	kArm = 4, kSamples = 24;		// a corner is looked for over 4 even points, 1/50 of the height apart; a curve is laid by 24

static Whole
PartOf(uint64_t a, uint64_t b)		// a / b for a < b: 65536 is 1
{
	while (b >> 31 != 0)	{ a >>= 1; b >>= 1; }
	uint32_t n = (uint32_t) a, q = 0;
	const uint32_t d = (uint32_t) b;
	for (int i = 0; i < 16; i++)
	{
		n <<= 1; q <<= 1;
		if (n >= d)	{ n -= d; q++; }
	}
	return (Whole) q;
}

static Whole
Ratio(int64_t a, int64_t d)			// 2^20 * a / d, d > 0
{
	int left = 20;
	while (d >> 31 != 0)	{ d >>= 1; left--; }
	for (; left > 0; left--)
		if (a < (int64_t) 1 << 61 && a > -((int64_t) 1 << 61))
			a <<= 1;
		else
			d >>= 1;
	return (Whole) ((a >> -left) / (d > 0 ? d : 1));
}

// One curve from the first of n even points to the last, nearest to 24 places between: least squares, each place on the curve mended by a Newton
// step four times. ==> its two handles, from the first point
MINSIZE static void
Fit(const WholePoint* p, long n, WholePoint* c1, WholePoint* c2)
{
	Whole t[kSamples], x[kSamples], y[kSamples], f[kSamples], g[kSamples], rx[kSamples], ry[kSamples];
	const Whole apart = (Whole) (((n - 1) << 16) / (kSamples - 1));
	for (long k = 0; k < kSamples; k++)
	{
		const long i = k == kSamples - 1 ? n - 1 : apart * k >> 16;
		x[k] = p[i].fX - p[0].fX;
		y[k] = p[i].fY - p[0].fY;
		if (i < n - 1)
		{
			x[k] += Times(p[i + 1].fX - p[i].fX, apart * k & 65535);
			y[k] += Times(p[i + 1].fY - p[i].fY, apart * k & 65535);
		}
		t[k] = k * 2849 + k * 9 / 23;			// k / 23
	}
	const Whole bx = x[kSamples - 1], by = y[kSamples - 1];
	for (int again = 0;; again++)
	{
		int64_t a = 0, b = 0, c = 0, fx = 0, fy = 0, gx = 0, gy = 0;
		for (long k = 1; k < kSamples - 1; k++)			// (the ends weigh nothing)
		{
			const Whole u = kOne - t[k], tu = Times(t[k], u), z = Times(Times(t[k], t[k]), t[k]);
			f[k] = 3 * Times(tu, u); g[k] = 3 * Times(tu, t[k]);
			rx[k] = x[k] - Times(z, bx); ry[k] = y[k] - Times(z, by);
			a += Wide(f[k], f[k]); b += Wide(f[k], g[k]); c += Wide(g[k], g[k]);
			fx += Wide(f[k], rx[k]); fy += Wide(f[k], ry[k]); gx += Wide(g[k], rx[k]); gy += Wide(g[k], ry[k]);
		}
		// (24 bits after the point, and 4 more than a length; each handle drawn a ten-thousandth towards its place on a straight line)
		const Whole A = (Whole) (a >> 8) + 1678, B = (Whole) (b >> 8), C = (Whole) (c >> 8) + 1678;
		const int64_t d = Wide(A, C) - Wide(B, B);
		if (d <= 0)
		{
			c1->fX = bx / 3; c1->fY = by / 3; c2->fX = bx - bx / 3; c2->fY = by - by / 3;
			return;
		}
		#define Handles(at, f, g, b)															\
		{																						\
			const int64_t p = (f >> 12) + (Wide(b, (Whole) 2290649) >> 32), q = (g >> 12) + (Wide(b, (Whole) 4581298) >> 32);	\
			c1->at = Ratio(Wide((int64_t) C, p) - Wide((int64_t) B, q), d);						\
			c2->at = Ratio(Wide((int64_t) A, q) - Wide((int64_t) B, p), d);						\
		}
		Handles(fX, fx, gx, bx)
		Handles(fY, fy, gy, by)
		#undef Handles
		if (again == 4)
			return;
		const Whole v0x = 3 * c1->fX, v0y = 3 * c1->fY, v1x = 3 * (c2->fX - c1->fX), v1y = 3 * (c2->fY - c1->fY), v2x = 3 * (bx - c2->fX), v2y = 3 * (by - c2->fY);
		Whole last = 0;
		for (long k = 1; k < kSamples - 1; k++)
		{
			const Whole s = t[k], u = kOne - s, uu = Times(u, u), tt = Times(s, s), tu = 2 * Times(s, u);
			const Whole mx = Times(f[k], c1->fX) + Times(g[k], c2->fX) - rx[k], my = Times(f[k], c1->fY) + Times(g[k], c2->fY) - ry[k];
			const Whole dx = Times(uu, v0x) + Times(tu, v1x) + Times(tt, v2x), dy = Times(uu, v0y) + Times(tu, v1y) + Times(tt, v2y);
			const Whole ex = 2 * (Times(u, v1x - v0x) + Times(s, v2x - v1x)), ey = 2 * (Times(u, v1y - v0y) + Times(s, v2y - v1y));
			const int64_t most = Wide(dx, dx) + Wide(dy, dy) + Wide(mx, ex) + Wide(my, ey), step = Wide(mx, dx) + Wide(my, dy);
			Whole now = s;
			if (most > 4)
				now = step >= most ? 0 : step <= -most ? kOne : step >= 0 ? s - PartOf((uint64_t) step, (uint64_t) most) : s + PartOf((uint64_t) -step, (uint64_t) most);
			if (now > kOne)	now = kOne;
			if (now < last)	now = last;
			t[k] = last = now;
		}
	}
}

size_t
CurveRoom(long points)	{ return (size_t) points * (sizeof(WholePoint) + sizeof(Whole)); }

// ==> how many curves, kCurveNumbers numbers each: from the last curve's end to the start, on to its end, its handles, each from its own end; 65536 is the
// ink's height; then whether a stroke begins. 0: none, or no room. `even` is room for CurveRoom(points)
MINSIZE long
WholeCurves(const WholePoint* points, const long* counts, long strokes, Whole* rows, long most, void* memory, long room)
{
	long total = 0, made = 0;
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
	Whole unit = bottom > top ? bottom - top : right > left ? right - left : 1;
	if ((right - left) / unit >= 250)
		return 0;
	int up = 0;
	while (unit >> 16 != 0)		{ unit >>= 1; up--; }
	while (unit >> 15 == 0)		{ unit <<= 1; up++; }
	#define Units(v)	(up >= 0 ? (v) << up : (v) >> -up)
	const Whole over = (Whole) (((int64_t) 1 << 45) / unit), swing = unit / 20;
	#define Share(v)	((Whole) (Wide((Whole) (v), over) >> 29))
	WholePoint* const even = (WholePoint*) memory;
	Whole* const mark = (Whole*) (even + room);			// how sharp a corner may be here; -1 for a cut
	WholePoint end = { 0, 0 };
	const WholePoint* p = points;
	for (long s = 0; s < strokes; p += counts[s], s++)
	{
		if (counts[s] == 0)
			continue;
		// even points along the stroke; lengths have 3 bits more
		#define X(i)	Units(p[i].fX - left)
		#define Y(i)	Units(p[i].fY - top)
		#define Far(i)	((int64_t) Root((uint64_t) (Wide(X(i) - X(i - 1), X(i) - X(i - 1)) + Wide(Y(i) - Y(i - 1), Y(i) - Y(i - 1))) << 6))
		int64_t length = 0;
		for (long i = 1; i < counts[s]; i++)
			length += Far(i);
		long n = 1;
		if (length > 0)
		{
			const int64_t steps = (Wide(length, (int64_t) 50) + 8 * unit - 1) / (8 * unit) + 1;
			if (steps > room)
				return 0;
			n = steps < 2 ? 2 : (long) steps;
		}
		else if (room < 1)
			return 0;
		even[0].fX = X(0); even[0].fY = Y(0);
		if (n > 1)
		{
			const int64_t apart = (length << 8) / (n - 1);
			int64_t before = 0, after = Far(1);
			for (long k = 1, at = 1; k < n - 1; k++)
			{
				const int64_t along = Wide(apart, (int64_t) k) >> 8;
				while (after < along && at + 1 < counts[s])
				{
					before = after;
					at++;
					after += Far(at);
				}
				const Whole part = along < after ? PartOf((uint64_t) (along - before), (uint64_t) (after - before)) : kOne, x = X(at - 1), y = Y(at - 1);
				even[k].fX = x + Times(X(at) - x, part);
				even[k].fY = y + Times(Y(at) - y, part);
			}
			even[n - 1].fX = X(counts[s] - 1); even[n - 1].fY = Y(counts[s] - 1);
		}
		// corners: turns of 70 degrees and more, the sharpest first, none within an arm of another
		memset(mark, 0, (size_t) n * sizeof(Whole));
		for (long i = kArm; i < n - kArm; i++)
		{
			const Whole ax = even[i].fX - even[i - kArm].fX, ay = even[i].fY - even[i - kArm].fY, bx = even[i + kArm].fX - even[i].fX, by = even[i + kArm].fY - even[i].fY;
			const Whole dot = ax * bx + ay * by, cross = ax * by - ay * bx;		// (an arm is under 5300: they fit)
			const int64_t both = Wide(ax * ax + ay * ay, bx * bx + by * by);
			if (both == 0 || (dot > 0 && Wide(dot, dot) > Wide(both >> 13, (int64_t) 30665) >> 5))
				continue;
			const uint32_t root = Root((uint64_t) both);
			const uint32_t size = (uint32_t) (dot < 0 ? -dot : dot), side = (uint32_t) (cross < 0 ? -cross : cross);
			mark[i] = dot < 0 && size > side ? 3 * kOne - PartOf(side, root + 1) : dot < 0 ? kOne + PartOf(size, root + 1) : kOne - PartOf(size, root + 1);
		}
		for (;;)
		{
			long best = 0;
			for (long i = kArm; i < n - kArm; i++)
				if (mark[i] > mark[best] && mark[i] > 0)
					best = i;
			if (best == 0)
				break;
			for (long i = best - kArm; i <= best + kArm; i++)
				if (mark[i] > 0)
					mark[i] = 0;
			mark[best] = -1;
		}
		// where the pen turns back up or down by 1/20 of the height
		for (long k = 1, low = 0, high = 0, way = 0; k < n; k++)
		{
			const Whole y = even[k].fY;
			if (y > even[high].fY)	high = k;
			if (y < even[low].fY)	low = k;
			if (way >= 0 && even[high].fY - y >= swing)
			{
				if (way != 0) mark[high] = -1;
				way = -1; low = k;
			}
			else if (way <= 0 && y - even[low].fY >= swing)
			{
				if (way != 0) mark[low] = -1;
				way = 1; high = k;
			}
		}
		long cuts = 0;
		for (long i = 1, from = 0; i < n - 1; i++)
			if (mark[i] != 0 && i - from >= 3 && n - 1 - i >= 3)
				from = i, cuts++;
			else
				mark[i] = 0;
		if (cuts == 0 && n > 30)
			mark[n / 2] = -1;					// (a long stroke of one curve is two, for "11" to be read)
		mark[n - 1] = -1;
		for (long i = n > 1, from = 0; i < n; i++)
		{
			if (mark[i] == 0)
				continue;
			if (made == most)
				return 0;
			const WholePoint a = even[from], b = { even[i].fX - a.fX, even[i].fY - a.fY };
			WholePoint c1 = { 0, 0 }, c2 = c1;
			if (i > from)
				Fit(even + from, i - from + 1, &c1, &c2);
			const Whole row[kCurveNumbers - 1] = { made > 0 ? a.fX - end.fX : 0, made > 0 ? a.fY - end.fY : 0, b.fX, b.fY, c1.fX, c1.fY, c2.fX - b.fX, c2.fY - b.fY };
			for (long k = 0; k < kCurveNumbers - 1; k++)
				rows[k] = Share(row[k]);
			rows[kCurveNumbers - 1] = from == 0 ? kOne : 0;
			rows += kCurveNumbers;
			made++;
			end = even[i];
			from = i;
		}
	}
	return made;
	#undef X
	#undef Y
	#undef Far
	#undef Units
	#undef Share
}
#undef MINSIZE
