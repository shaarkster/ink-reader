/*
	File:		InkLetters.cpp

	Contains:	a writer's own letters, and how like a word's ink they are -
				InkLetters.h.
*/

#include "InkLetters.h"
#include "InkInside.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

using namespace InkInside;

const long		kCharacters		= kInkLetterPlaces;
const long		kMostStrokes	= kInkLetterStrokes;
const long		kMostPoints		= kInkLetterPoints;		// as it is kept
const long		kMostSteps		= 1500;			// of a word that is compared: a long one has some 400
const double	kGap			= 0.16;			// between two letters, in x-heights as all here
const double	kUnit			= 4096;			// letters are kept in this part of an x-height,
const double	kFurthest		= 7.9;			// and reach no further than this
const double	kLeastMove		= 1. / 256;		// points nearer together than this are one (1 / 64 lost words)
const double	kFlat			= 0.3;			// a letter lower than this part of its width is measured by the width ("-")

// Where the top and the foot of each letter usually are, in thousandths of an x-height, down from the top of
// an "x": the middle of 54 writers' (UJIpenchars2; network/CREDITS.txt)
static const short	kEnds[kCharacters][2] =
{
	// 0-9
	{ -494, 1038 }, { -577, 1066 }, { -464, 1024 }, { -520, 1079 }, { -723, 1062 }, { -506, 1010 }, { -636, 1016 },
	{ -649, 1000 }, { -565, 1090 }, { -577, 1172 },
	// A-Z
	{ -766, 1127 }, { -655, 1160 }, { -512, 995 }, { -573, 1111 }, { -572, 1061 }, { -615, 1112 }, { -600, 1024 },
	{ -659, 1046 }, { -539, 1122 }, { -612, 1179 }, { -485, 1142 }, { -483, 1159 }, { -537, 1164 }, { -498, 1057 },
	{ -422, 1060 }, { -593, 1094 }, { -413, 1221 }, { -586, 1112 }, { -497, 1115 }, { -522, 1038 }, { -539, 1009 },
	{ -433, 1073 }, { -510, 1169 }, { -616, 1164 }, { -603, 1271 }, { -600, 1121 },
	// a-z
	{ -196, 1069 }, { -1045, 1162 }, { -56, 1087 }, { -966, 1109 }, { -10, 1159 }, { -967, 2073 }, { 14, 2167 },
	{ -1081, 1133 }, { -697, 1081 }, { -706, 2184 }, { -816, 1175 }, { -917, 1253 }, { 70, 1150 }, { 82, 1129 },
	{ 32, 1069 }, { 70, 1906 }, { 121, 2004 }, { 60, 1103 }, { -21, 1173 }, { -916, 1040 }, { 4, 1090 },
	{ 20, 1107 }, { 117, 1171 }, { -20, 1177 }, { 7, 1973 }, { -84, 1124 }
};

struct Letter
{
	short*			fPoints;					// right, down; nil: not written
	unsigned short	fCounts[kMostStrokes];
	long			fStrokes, fTotal;
	float			fWidth;
};

struct InkLetters
{
	Letter	fLetters[kCharacters][kInkLetterCopies];
};

// What is known of each step, each in a row of its own
enum
{
	kHeight,									// in the word, 0 to 2
	kRight, kDown,								// which way the pen goes
	kStarts,									// 1 when it was lifted before
	kStepParts
};

struct InkShape
{
	float*	fSteps;								// kStepParts rows of fCount
	long	fCount;
};


long
InkLetterPlace(char c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : c >= 'a' && c <= 'z' ? c - 'a' + 36 : -1;
}


/*------------------------------------------------------------------------
	The letters
------------------------------------------------------------------------*/

InkLetters*
NewInkLetters(void)
{
	return (InkLetters*) calloc(1, sizeof(InkLetters));
}


void
FreeInkLetters(InkLetters* letters)
{
	if (letters != nullptr)
		for (auto& copies : letters->fLetters)
			for (Letter& letter : copies)
				free(letter.fPoints);
	free(letters);
}


static float
Width(const Letter& letter)						// (its left end is at 0)
{
	short most = 0;
	for (long i = 0; i < letter.fTotal; i++)
		most = std::max(most, letter.fPoints[2 * i]);
	return (float) (most / kUnit);
}


bool
SetInkLetter(InkLetters* letters, char letter, long copy, const InkReaderPoint* points, const long* counts, long strokes)
{
	const long place = InkLetterPlace(letter);
	if (letters == nullptr || place < 0 || copy < 0 || copy >= kInkLetterCopies || strokes < 0)
		return false;
	Letter& old = letters->fLetters[place][copy];
	Letter made = {};
	if (strokes > 0)
	{
		long total = 0;
		double left = INFINITY, right = -INFINITY, top = INFINITY, foot = -INFINITY;
		for (long s = 0; s < strokes; s++)
		{
			if (counts[s] < 0 || counts[s] > 100000 || total > 100000)
				return false;
			for (long i = 0; i < counts[s]; i++, total++)
			{
				const InkReaderPoint& p = points[total];
				if (!isfinite(p.fX) || !isfinite(p.fY))
					return false;
				left = std::min(left, (double) p.fX);
				right = std::max(right, (double) p.fX);
				top = std::min(top, (double) p.fY);
				foot = std::max(foot, (double) p.fY);
			}
		}
		const double wide = right - left, high = foot - top;
		if (total == 0 || !(std::max(wide, high) > 0))
			return false;
		const double usualFoot = kEnds[place][1] / 1000., usualHigh = usualFoot - kEnds[place][0] / 1000.;
		const double scale = usualHigh / (high > kFlat * wide ? high : wide);
		if (!isfinite(scale) || (made.fPoints = (short*) malloc((size_t) kMostPoints * 2 * sizeof(short))) == nullptr)
			return false;
		bool ok = true;
		const InkReaderPoint* p = points;
		for (long s = 0; ok && s < strokes; p += counts[s], s++)
		{
			if (counts[s] == 0)
				continue;
			ok = made.fStrokes < kMostStrokes;
			double lastX = 0, lastY = 0;
			long kept = 0;
			for (long i = 0; ok && i < counts[s]; i++)
			{
				const double x = (p[i].fX - left) * scale, y = (p[i].fY - foot) * scale + usualFoot;
				if (i > 0 && i < counts[s] - 1 && hypot(x - lastX, y - lastY) < kLeastMove)
					continue;
				ok = made.fTotal < kMostPoints && fabs(x) <= kFurthest && fabs(y) <= kFurthest;
				if (ok)
				{
					made.fPoints[2 * made.fTotal] = (short) lround(x * kUnit);
					made.fPoints[2 * made.fTotal + 1] = (short) lround(y * kUnit);
					made.fTotal++;
					kept++;
				}
				lastX = x;
				lastY = y;
			}
			if (ok)
				made.fCounts[made.fStrokes++] = (unsigned short) kept;
		}
		if (!ok)
		{
			free(made.fPoints);
			return false;
		}
		short* fitted = (short*) realloc(made.fPoints, (size_t) made.fTotal * 2 * sizeof(short));
		if (fitted != nullptr)
			made.fPoints = fitted;
		made.fWidth = Width(made);
	}
	free(old.fPoints);
	old = made;
	return true;
}


bool
HasInkLetter(const InkLetters* letters, char letter, long copy)
{
	const long place = InkLetterPlace(letter);
	return letters != nullptr && place >= 0 && copy >= 0 && copy < kInkLetterCopies && letters->fLetters[place][copy].fPoints != nullptr;
}


long
GetInkLetter(const InkLetters* letters, char letter, long copy, InkReaderPoint* points, long* counts)
{
	if (!HasInkLetter(letters, letter, copy))
		return 0;
	const Letter& kept = letters->fLetters[InkLetterPlace(letter)][copy];
	for (long i = 0; i < kept.fTotal; i++)
		points[i] = { (float) (kept.fPoints[2 * i] / kUnit), (float) (kept.fPoints[2 * i + 1] / kUnit) };
	for (long s = 0; s < kept.fStrokes; s++)
		counts[s] = kept.fCounts[s];
	return kept.fStrokes;
}


// The file: "NINA", its version (1), how many bytes of letters; for each letter its place, its copy and how many strokes, a
// byte each, how many points in each stroke, and the points, two bytes a number; and the sum of all that.

const size_t	kLettersHead	= 12;
const size_t	kMostLetters	= (size_t) (kCharacters * kInkLetterCopies * (3 + 2 * kMostStrokes + 4 * kMostPoints));

static void
PutShort(uint8_t* p, long v)
{
	p[0] = (uint8_t) (v >> 8);
	p[1] = (uint8_t) v;
}


static long
Short(const uint8_t* p)
{
	return p[0] << 8 | p[1];
}


bool
SaveInkLetters(const InkLetters* letters, const char* path)
{
	if (letters == nullptr)
		return false;
	size_t size = kLettersHead + 8;
	for (auto& copies : letters->fLetters)
		for (const Letter& letter : copies)
			if (letter.fPoints != nullptr)
				size += (size_t) (3 + 2 * letter.fStrokes + 4 * letter.fTotal);
	uint8_t* bytes = (uint8_t*) malloc(size);
	if (bytes == nullptr)
		return false;
	memcpy(bytes, "NINA", 4);
	PutLong(bytes + 4, 1);
	PutLong(bytes + 8, (uint32_t) (size - kLettersHead - 8));
	uint8_t* p = bytes + kLettersHead;
	for (long place = 0; place < kCharacters; place++)
		for (long copy = 0; copy < kInkLetterCopies; copy++)
		{
			const Letter& letter = letters->fLetters[place][copy];
			if (letter.fPoints == nullptr)
				continue;
			*p++ = (uint8_t) place;
			*p++ = (uint8_t) copy;
			*p++ = (uint8_t) letter.fStrokes;
			for (long s = 0; s < letter.fStrokes; s++, p += 2)
				PutShort(p, letter.fCounts[s]);
			for (long i = 0; i < 2 * letter.fTotal; i++, p += 2)
				PutShort(p, letter.fPoints[i]);
		}
	PutSum(p, Sum(bytes, size - 8));
	const bool ok = SaveInkFile(path, bytes, size);
	free(bytes);
	return ok;
}


// One letter of the file ==> what follows it; nil when it is not as SaveInkLetters writes them
static const uint8_t*
TakeLetter(InkLetters* letters, const uint8_t* p, const uint8_t* end)
{
	if (end - p < 3 || p[0] >= kCharacters || p[1] >= kInkLetterCopies || p[2] == 0 || p[2] > kMostStrokes)
		return nullptr;
	Letter& letter = letters->fLetters[p[0]][p[1]];
	if (letter.fPoints != nullptr)
		return nullptr;
	const long strokes = p[2];
	p += 3;
	if (end - p < 2 * strokes)
		return nullptr;
	long total = 0;
	for (long s = 0; s < strokes; s++, p += 2)
	{
		letter.fCounts[s] = (unsigned short) Short(p);
		if (letter.fCounts[s] == 0)
			return nullptr;
		total += letter.fCounts[s];
	}
	if (total > kMostPoints || end - p < 4 * total || (letter.fPoints = (short*) malloc((size_t) total * 2 * sizeof(short))) == nullptr)
		return nullptr;
	letter.fStrokes = strokes;
	letter.fTotal = total;
	for (long i = 0; i < 2 * total; i++, p += 2)
	{
		letter.fPoints[i] = (short) Short(p);
		if (abs(letter.fPoints[i]) > kFurthest * kUnit + 1 || (i % 2 == 0 && letter.fPoints[i] < 0))
			return nullptr;
	}
	letter.fWidth = Width(letter);
	return p;
}


InkLetters*
LoadInkLetters(const char* path)
{
	FILE* f = path != nullptr ? fopen(path, "rb") : nullptr;
	if (f == nullptr)
		return nullptr;
	uint8_t head[kLettersHead], sum[8];
	uint8_t* bytes = nullptr;
	size_t size = 0;
	bool ok = fread(head, 1, kLettersHead, f) == kLettersHead && memcmp(head, "NINA", 4) == 0 && Long(head + 4) == 1 && Long(head + 8) <= kMostLetters;
	if (ok)
	{
		size = Long(head + 8);
		bytes = (uint8_t*) malloc(size + 8);
		ok = bytes != nullptr && fread(bytes, 1, size + 8, f) == size + 8 && fgetc(f) == EOF;
	}
	fclose(f);
	if (ok)
	{
		PutSum(sum, Sum(bytes, size, Sum(head, kLettersHead)));
		ok = memcmp(bytes + size, sum, 8) == 0;
	}
	InkLetters* letters = ok ? NewInkLetters() : nullptr;
	const uint8_t* p = bytes;
	while (letters != nullptr && p != bytes + size)
		if ((p = TakeLetter(letters, p, bytes + size)) == nullptr)
		{
			FreeInkLetters(letters);
			letters = nullptr;
		}
	free(bytes);
	return letters;
}


/*------------------------------------------------------------------------
	Comparing
------------------------------------------------------------------------*/

InkShape*
NewInkShape(const InkReaderPoint* points, const long* counts, long strokes)
{
	long frames = 0;
	float* moves = InkMoves(points, counts, strokes, &frames);
	InkShape* shape = moves != nullptr && frames <= kMostSteps ? (InkShape*) calloc(1, sizeof(InkShape)) : nullptr;
	if (shape != nullptr && (shape->fSteps = (float*) malloc((size_t) (kStepParts * frames) * sizeof(float))) == nullptr)
	{
		free(shape);
		shape = nullptr;
	}
	if (shape != nullptr)
	{
		shape->fCount = frames;
		float* const heights = shape->fSteps + kHeight * frames;
		float y = 0, top = 0, foot = 0;
		for (long i = 0; i < frames; i++)
		{
			const float* move = &moves[i * kInkMoveParts];
			const float length = std::max(sqrtf(move[0] * move[0] + move[1] * move[1]), 1e-6f);
			y += move[1];
			top = std::min(top, y);
			foot = std::max(foot, y);
			heights[i] = y;
			shape->fSteps[kRight * frames + i] = move[0] / length;
			shape->fSteps[kDown * frames + i] = move[1] / length;
			shape->fSteps[kStarts * frames + i] = move[2];
		}
		const float high = std::max(foot - top, 1e-6f);
		for (long i = 0; i < frames; i++)
			heights[i] = 2 * (heights[i] - top) / high;
	}
	free(moves);
	return shape;
}


void
FreeInkShape(InkShape* shape)
{
	if (shape != nullptr)
		free(shape->fSteps);
	free(shape);
}


// The text drawn: each letter's `copy`, or the other where that was not written
static InkShape*
Draw(const InkLetters* letters, const char* text, long copy)
{
	const Letter* word[kInkReaderMaxLength];
	long length = 0, total = 0, strokes = 0;
	for (; text[length] != 0; length++)
	{
		const long place = length < kInkReaderMaxLength ? InkLetterPlace(text[length]) : -1;
		if (place < 0)
			return nullptr;
		const Letter* letter = &letters->fLetters[place][copy];
		if (letter->fPoints == nullptr)
			letter = &letters->fLetters[place][1 - copy];
		if (letter->fPoints == nullptr)
			return nullptr;
		word[length] = letter;
		total += letter->fTotal;
		strokes += letter->fStrokes;
	}
	if (length == 0)
		return nullptr;
	InkReaderPoint* points = (InkReaderPoint*) malloc((size_t) total * sizeof(InkReaderPoint));
	long* counts = (long*) malloc((size_t) strokes * sizeof(long));
	InkShape* shape = nullptr;
	if (points != nullptr && counts != nullptr)
	{
		long n = 0, s = 0;
		double x = 0;
		for (long k = 0; k < length; k++)
		{
			for (long i = 0; i < word[k]->fTotal; i++, n++)
				points[n] = { (float) (x + word[k]->fPoints[2 * i] / kUnit), (float) (word[k]->fPoints[2 * i + 1] / kUnit) };
			for (long i = 0; i < word[k]->fStrokes; i++)
				counts[s++] = word[k]->fCounts[i];
			x += word[k]->fWidth + kGap;
		}
		shape = NewInkShape(points, counts, strokes);
	}
	free(points);
	free(counts);
	return shape;
}


// The cheapest way through both together, a step of each at a time, which counts twice, or of one alone, shared out over
// the steps of both; under 0 without memory; INFINITY as soon as every way is over `most`.
// It goes by those with as many steps done of both together: none of them needs another, so the compiler does several at a time.
static double
Between(const InkShape& a, const InkShape& b, double most)
{
	const long m = a.fCount, n = b.fCount;
	const double steps = (double) (m + n);
	const float over = (float) fmin(most * steps * (1 + 1e-6), 1e30);
	// three rows of ways, each for none of `b` to one step more than all of it, and `a` from its end
	float* rows = (float*) malloc((size_t) (3 * (n + 2) + kStepParts * m) * sizeof(float));
	if (rows == nullptr)
		return -1;
	for (long j = 0; j < 3 * (n + 2); j++)
		rows[j] = INFINITY;
	float* before = rows;						// [j]: the cheapest with j steps of `b` done, and two fewer in all than now,
	float* last = before + n + 2;				// one fewer,
	float* now = last + n + 2;
	float* back = rows + 3 * (n + 2);
	for (long part = 0; part < kStepParts; part++)
		for (long i = 0; i < m; i++)
			back[part * m + i] = a.fSteps[part * m + m - 1 - i];
	before[0] = 0;								// (nothing done; and no way does steps of one before any of the other)
	bool dear = false;
	double all = INFINITY;
	for (long done = 2; done <= m + n; done++)
	{
		const long from = std::max(1L, done - m), to = std::min(n, done - 1);
		const float* __restrict two = before;
		const float* __restrict one = last;
		float* __restrict out = now;
		const float* __restrict its = b.fSteps;				// ([j - 1])
		const float* __restrict ours = back + (m - done);	// ([j] is step done - j of `a`, the first being 1)
		int near = 0;
		for (long j = from; j <= to; j++)
		{
			const float h = ours[j] - its[j - 1], r = ours[kRight * m + j] - its[kRight * n + j - 1], d = ours[kDown * m + j] - its[kDown * n + j - 1],
						u = ours[kStarts * m + j] - its[kStarts * n + j - 1];
			const float cost = sqrtf(h * h + r * r + d * d + u * u);
			const float both = two[j - 1] + 2 * cost, alone = (one[j] < one[j - 1] ? one[j] : one[j - 1]) + cost;
			const float least = alone < both ? alone : both;
			out[j] = least;
			near |= least <= over;
		}
		now[from - 1] = INFINITY;
		now[to + 1] = INFINITY;
		// (a way does one step or two at a time, and none gets cheaper)
		if (near == 0 && dear)
		{
			free(rows);
			return INFINITY;
		}
		dear = near == 0;
		all = now[n];
		float* const oldest = before;
		before = last;
		last = now;
		now = oldest;
	}
	free(rows);
	return all / steps;
}


double
InkLettersDistance(const InkLetters* letters, const InkShape* shape, const char* text, double most)
{
	double least = -1;
	if (letters != nullptr && shape != nullptr && text != nullptr)
		for (long copy = 0; copy < kInkLetterCopies; copy++)
		{
			InkShape* drawn = Draw(letters, text, copy);
			const double far = drawn != nullptr ? Between(*shape, *drawn, least < 0 ? most : std::min(most, least)) : -1;
			FreeInkShape(drawn);
			if (far >= 0 && (least < 0 || far < least))
				least = far;
		}
	return least;
}
