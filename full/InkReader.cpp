/*
	File:		InkReader.cpp

	Contains:	the full-size reader of handwritten words -
				InkReader.h.
*/

#include "InkReader.h"
#include "InkInside.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "../small/SmallReader.h"
namespace { namespace Shared {		// (by themselves: a program may have the small reader too)
#include "../small/curves.inc"
} }

using namespace InkInside;

const double	kPointsPerHeight	= 20;		// InkMoves' are a twentieth of the ink's height
const long		kInputs				= kCurveNumbers;
const long		kBeam				= 32;
const double	kLeastChance		= -10;		// a letter less likely than this at a curve is not followed
const double	kUnlistedCost		= 4;		// a letter of what is no listed word
const double	kSymbolCost			= 1;		// a figure or a mark of what has no letter at all (a number, "?", "3,"):
											// 1 found on one writer's words (0.5 reads "do" as "/O")
const double	kNever				= -1e30;
const long		kMostFrames			= 4000;		// (a word has some 13 curves)
const long		kMostEven			= 200 * 50;	// even points along a stroke of 200 times the ink's height, for the curves
const double	kMostBonus			= 100;		// (a word's: the ones in use are up to 4.5)

// (found on 781 words of one writer's)
const int		kLearnSteps			= 3;		// for a word
const float		kLearnRate			= 0.02f;
const long		kMostLearnFrames	= 2000;		// (a long word has some 30)
const float		kMostWeight			= 1000;		// of the last layer: a learnt one past this is a mistake

struct InkReaderModel
{
	long	fLetters, fHidden, fLayers;
	char	fAlphabet[128];
	float*	fWeights;
	size_t	fCount;				// how many weights,
	size_t	fLast;				// and where the last layer's start, the ones that learn
	float*	fGiven;				// the last layer as it came; nil until something is learnt
	long	fLearnt;			// words
	uint64_t fSum;				// of the network as it came, its letters and all its weights
};


/*------------------------------------------------------------------------
	The network
------------------------------------------------------------------------*/

uint32_t
InkInside::Long(const uint8_t* p)
{
	return (uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3];
}


static uint64_t
ModelSum(const InkReaderModel* model)
{
	uint64_t sum = Sum((const uint8_t*) model->fAlphabet, (size_t) model->fLetters);
	for (size_t i = 0; i < model->fCount; i++)
	{
		uint8_t four[4];
		uint32_t bits;
		memcpy(&bits, &model->fWeights[i], sizeof(bits));
		PutLong(four, bits);
		sum = Sum(four, 4, sum);
	}
	return sum;
}


const long	kPanel	= 32;		// gates that are summed together

// The layers' weights put in the order AddPanels takes them: a panel of gates after another, each a row for each input
static bool
InPanels(InkReaderModel* model)
{
	const long h = model->fHidden, wide = 4 * h;
	float* const fresh = (float*) malloc((size_t) (wide * std::max(2 * h, kInputs)) * sizeof(float));
	if (fresh == nullptr)
		return false;
	float* weights = model->fWeights;
	for (long way = 0; way < 2 * model->fLayers; way++, weights += wide)		// (the bias stays)
		for (const long rows : { way < 2 ? kInputs : 2 * h, h })
		{
			float* to = fresh;
			for (long g = 0; g < wide; g += kPanel)
				for (long k = 0; k < rows; k++)
					for (long i = g; i < std::min(g + kPanel, wide); i++)
						*to++ = weights[k * wide + i];
			memcpy(weights, fresh, (size_t) (rows * wide) * sizeof(float));
			weights += rows * wide;
		}
	free(fresh);
	return true;
}


InkReaderModel*
LoadInkReaderModel(const char* path)
{
	FILE* f = path != nullptr ? fopen(path, "rb") : nullptr;
	if (f == nullptr)
		return nullptr;
	uint8_t head[24];
	InkReaderModel* model = (InkReaderModel*) calloc(1, sizeof(InkReaderModel));
	bool ok = model != nullptr && fread(head, 1, 24, f) == 24 && memcmp(head, "NINK", 4) == 0 && Long(head + 4) == 1
		   && Long(head + 8) > 0 && Long(head + 8) < 128 && Long(head + 12) > 0 && Long(head + 12) <= 1024
		   && Long(head + 16) > 0 && Long(head + 16) <= 8 && Long(head + 20) == (uint32_t) kInputs;
	if (ok)
	{
		model->fLetters = (long) Long(head + 8);
		model->fHidden = (long) Long(head + 12);
		model->fLayers = (long) Long(head + 16);
		const long h = model->fHidden;
		size_t count = 0;
		for (long layer = 0; layer < model->fLayers; layer++)
			count += (size_t) (2 * 4 * h * ((layer == 0 ? kInputs : 2 * h) + h + 1));
		count += (size_t) ((model->fLetters + 1) * (2 * h + 1));
		model->fCount = count;
		model->fLast = count - (size_t) ((model->fLetters + 1) * (2 * h + 1));
		model->fWeights = (float*) malloc(count * sizeof(float));
		ok = model->fWeights != nullptr && fread(model->fAlphabet, 1, (size_t) model->fLetters, f) == (size_t) model->fLetters
		  && fread(model->fWeights, sizeof(float), count, f) == count && fgetc(f) == EOF;
		// (the letters are printed into a log, and each has one place)
		for (long i = 0; ok && i < model->fLetters; i++)
			ok = model->fAlphabet[i] >= ' ' && model->fAlphabet[i] <= '~' && memchr(model->fAlphabet, model->fAlphabet[i], (size_t) i) == nullptr;
		for (size_t i = 0; ok && i < count; i++)
		{
			uint32_t bits = Long((const uint8_t*) &model->fWeights[i]);
			memcpy(&model->fWeights[i], &bits, sizeof(bits));
			ok = isfinite(model->fWeights[i]);
		}
	}
	fclose(f);
	if (!ok)
	{
		FreeInkReaderModel(model);
		return nullptr;
	}
	model->fSum = ModelSum(model);
	if (!InPanels(model))
	{
		FreeInkReaderModel(model);
		return nullptr;
	}
	return model;
}


void
FreeInkReaderModel(InkReaderModel* model)
{
	if (model != nullptr)
	{
		free(model->fWeights);
		free(model->fGiven);
	}
	free(model);
}


// to[0..n) += a * from[0..n): all the network's multiplying, which the
// compiler turns into four or eight at a time
static inline void
AddTimes(float* __restrict to, const float* __restrict from, float a, long n)
{
	for (long i = 0; i < n; i++)
		to[i] += a * from[i];
}


// The same for `rows` numbers, each with its row of `from`: four at a time, so that `to` is fetched and put back once for them.
// (One after the other, as AddTimes does: the sums are the same to the last bit)
static inline void
AddRows(float* __restrict to, const float* __restrict from, const float* __restrict a, long rows, long n)
{
	long k = 0;
	for (; k + 4 <= rows; k += 4, from += 4 * n)
	{
		const float a0 = a[k], a1 = a[k + 1], a2 = a[k + 2], a3 = a[k + 3];
		for (long i = 0; i < n; i++)
		{
			float sum = to[i];
			sum += a0 * from[i];
			sum += a1 * from[n + i];
			sum += a2 * from[2 * n + i];
			sum += a3 * from[3 * n + i];
			to[i] = sum;
		}
	}
	for (; k < rows; k++, from += n)
		AddTimes(to, from, a[k], n);
}


// to[0..n) += the `rows` numbers of `a`, each times its row of weights, which are InPanels': a panel's sums stay in registers all the way down
static inline void
AddPanels(float* __restrict to, const float* __restrict from, const float* __restrict a, long rows, long n)
{
	for (; n >= kPanel; n -= kPanel, to += kPanel)
	{
		float sums[kPanel];
		memcpy(sums, to, sizeof(sums));
		for (long k = 0; k < rows; k++, from += kPanel)
			for (long i = 0; i < kPanel; i++)
				sums[i] += a[k] * from[i];
		memcpy(to, sums, sizeof(sums));
	}
	for (long k = 0; k < rows; k++, from += n)
		AddTimes(to, from, a[k], n);
}


// e^x to a last place or two, in steps the compiler does for four or eight numbers at a time: expf and tanhf one by one took half the
// network's time.  Under e^-87 and over e^88 it stays there
static inline float
Exp(float x)
{
	x = x < -87 ? -87 : x > 88 ? 88 : x;
	const float shifted = x * 1.44269504f + 12582912.f;		// (the nearest whole number is in its last bits)
	const float whole = shifted - 12582912.f;
	const float r = x - whole * 0.693359375f + whole * 2.12194440e-4f;
	const float e = 1 + r * (1 + r * (.5f + r * (.166666667f + r * (.0416666667f + r * (.00833333333f + r * .00138888889f)))));
	uint32_t bits, up;
	memcpy(&bits, &e, sizeof(bits));
	memcpy(&up, &shifted, sizeof(up));
	bits += up << 23;
	float all;
	memcpy(&all, &bits, sizeof(all));
	return all;
}

static inline float	Sigmoid(float x)	{ return 1 / (1 + Exp(-x)); }
static inline float	Tanh(float x)		{ return 1 - 2 / (1 + Exp(2 * x)); }


// One layer one way over the frames; `out` is every second half-row
static void
RunLayer(const float* weights, const float* in, long inputs, long hidden, long frames, bool backwards,
		 float* out, long stride, float* work)
{
	const float* byInput = weights;
	const float* byHidden = byInput + inputs * 4 * hidden;
	const float* bias = byHidden + hidden * 4 * hidden;
	float* __restrict gates = work;
	float* __restrict cell = work + 4 * hidden;
	float* __restrict state = work + 5 * hidden;
	memset(cell, 0, (size_t) (2 * hidden) * sizeof(float));
	for (long t = 0; t < frames; t++)
	{
		const long at = backwards ? frames - 1 - t : t;
		memcpy(gates, bias, (size_t) (4 * hidden) * sizeof(float));
		AddPanels(gates, byInput, in + at * inputs, inputs, 4 * hidden);
		AddPanels(gates, byHidden, state, hidden, 4 * hidden);
		for (long i = 0; i < hidden; i++)
		{
			const float now = Sigmoid(gates[hidden + i]) * cell[i] + Sigmoid(gates[i]) * Tanh(gates[2 * hidden + i]);
			cell[i] = now;
			state[i] = Sigmoid(gates[3 * hidden + i]) * Tanh(now);
		}
		memcpy(out + at * stride, state, (size_t) hidden * sizeof(float));
	}
}


// (hypot minds numbers of any size, and takes far longer: these are parts of a word's height)
static inline double
Far(double right, double down)
{
	return sqrt(right * right + down * down);
}


float*
InkInside::InkMoves(const InkReaderPoint* points, const long* counts, long strokes, long* outFrames)
{
	long total = 0;
	for (long s = 0; s < strokes; s++)
		total += counts[s];
	if (total == 0)
		return nullptr;
	for (long i = 0; i < total; i++)
		if (!isfinite(points[i].fX) || !isfinite(points[i].fY))
			return nullptr;
	double left = points[0].fX, right = left, top = points[0].fY, bottom = top;
	for (long i = 0; i < total; i++)
	{
		left = std::min(left, (double) points[i].fX);
		right = std::max(right, (double) points[i].fX);
		top = std::min(top, (double) points[i].fY);
		bottom = std::max(bottom, (double) points[i].fY);
	}
	double height = bottom - top;
	if (height <= 0)
		height = std::max(right - left, 1.0);
	const double x0 = points[0].fX;

	float* moves = nullptr;
	for (int pass = 0; pass < 2; pass++)
	{
		// (counted first, then made)
		long n = 0;
		double lastX = 0, lastY = 0;
		const InkReaderPoint* p = points;
		for (long s = 0; s < strokes; p += counts[s], s++)
		{
			if (counts[s] == 0)
				continue;
			double length = 0;
			for (long i = 1; i < counts[s]; i++)
				length += Far((p[i].fX - p[i - 1].fX) / height, (p[i].fY - p[i - 1].fY) / height);
			if (length * kPointsPerHeight > kMostFrames)
				return nullptr;		// (in the first pass, so nothing is made yet)
			const long steps = length > 0 ? std::max(2L, (long) ceil(length * kPointsPerHeight)) : 1;
			if (pass == 0)
			{
				n += steps;
				continue;
			}
			long at = 0;			// the point before the step
			double before = 0, after = 0;	// how far along the stroke it and the next are
			if (counts[s] > 1)
				after = Far((p[1].fX - p[0].fX) / height, (p[1].fY - p[0].fY) / height);
			for (long k = 0; k < steps; k++, n++)
			{
				const double along = steps > 1 ? (k == steps - 1 ? length : k * (length / (steps - 1))) : 0;
				while (at + 2 < counts[s] && after <= along)
				{
					at++;
					before = after;
					after += Far((p[at + 1].fX - p[at].fX) / height, (p[at + 1].fY - p[at].fY) / height);
				}
				double x = (p[at].fX - x0) / height, y = (p[at].fY - top) / height;
				if (after > before)
				{
					const double part = std::min(1.0, (along - before) / (after - before));
					x += part * (p[at + 1].fX - p[at].fX) / height;
					y += part * (p[at + 1].fY - p[at].fY) / height;
				}
				moves[n * kInkMoveParts] = n > 0 ? (float) (x - lastX) : 0;
				moves[n * kInkMoveParts + 1] = n > 0 ? (float) (y - lastY) : 0;
				moves[n * kInkMoveParts + 2] = k == 0 ? 1 : 0;
				lastX = x;
				lastY = y;
			}
		}
		if (pass == 0)
		{
			if (n == 0 || n > kMostFrames || (moves = (float*) malloc((size_t) (n * kInkMoveParts) * sizeof(float))) == nullptr)
				return nullptr;
			*outFrames = n;
		}
	}
	return moves;
}


// The ink as the curves the network reads, a row of kInputs for each, to be freed; nil when there is none, or more than a word could have.
// The points are made whole numbers first, 2^20 to the ink's height
static float*
InkCurves(const InkReaderPoint* points, const long* counts, long strokes, long* outFrames)
{
	long total = 0;
	for (long s = 0; s < strokes; s++)
		total += counts[s];
	if (total == 0)
		return nullptr;
	double left = points[0].fX, right = left, top = points[0].fY, bottom = top;
	for (long i = 0; i < total; i++)
	{
		if (!isfinite(points[i].fX) || !isfinite(points[i].fY))
			return nullptr;
		left = std::min(left, (double) points[i].fX);
		right = std::max(right, (double) points[i].fX);
		top = std::min(top, (double) points[i].fY);
		bottom = std::max(bottom, (double) points[i].fY);
	}
	const double height = bottom > top ? bottom - top : std::max(right - left, 1.0);
	if (right - left >= 250 * height)			// (WholeCurves takes no wider: nor would its numbers hold it)
		return nullptr;
	const double scale = (1 << 20) / height;
	WholePoint* whole = (WholePoint*) malloc((size_t) total * sizeof(WholePoint));
	void* room = malloc(Shared::CurveRoom(kMostEven));
	int32_t* rows = (int32_t*) malloc((size_t) (kMostFrames * kInputs) * sizeof(int32_t));
	float* curves = nullptr;
	if (whole != nullptr && room != nullptr && rows != nullptr)
	{
		for (long i = 0; i < total; i++)
			whole[i] = { (int32_t) lround((points[i].fX - left) * scale), (int32_t) lround((points[i].fY - top) * scale) };
		const long n = Shared::WholeCurves(whole, counts, strokes, rows, kMostFrames, room, kMostEven);
		if (n > 0 && (curves = (float*) malloc((size_t) (n * kInputs) * sizeof(float))) != nullptr)
			for (long i = 0; i < n * kInputs; i++)
				curves[i] = (float) rows[i] / 65536;
		*outFrames = n;
	}
	free(whole);
	free(room);
	free(rows);
	return curves;
}


// What the layers but the last make of the ink: a row of 2 * fHidden for each
// curve, to be freed; nil without memory or ink
static float*
HiddenRows(const InkReaderModel* model, const InkReaderPoint* points, const long* counts, long strokes, long* frames)
{
	float* curves = InkCurves(points, counts, strokes, frames);
	if (curves == nullptr)
		return nullptr;
	const long n = *frames, h = model->fHidden;
	float* in = curves;
	float* a = (float*) malloc((size_t) (n * 2 * h) * sizeof(float));
	float* b = (float*) malloc((size_t) (n * 2 * h) * sizeof(float));
	float* work = (float*) malloc((size_t) (6 * h) * sizeof(float));
	const bool ok = a != nullptr && b != nullptr && work != nullptr;
	if (ok)
	{
		const float* weights = model->fWeights;
		for (long layer = 0; layer < model->fLayers; layer++)
		{
			const long inputs = layer == 0 ? kInputs : 2 * h;
			const long size = 4 * h * (inputs + h + 1);
			RunLayer(weights, in, inputs, h, n, false, a, 2 * h, work);
			RunLayer(weights + size, in, inputs, h, n, true, a + h, 2 * h, work);
			weights += 2 * size;
			in = a;
			std::swap(a, b);
		}
	}
	free(curves);
	free(work);
	free(a);				// (swapped after the last layer: its rows are b's)
	if (!ok)
	{
		free(b);
		return nullptr;
	}
	return b;
}


// The last layer: the letters' chances at one curve, natural logarithms ==>
// false when they are no numbers (weights too big to multiply)
static bool
LetterRow(const InkReaderModel* model, const float* hidden, float* row)
{
	const long h = model->fHidden, letters = model->fLetters + 1;
	const float* weights = model->fWeights + model->fLast;
	memcpy(row, weights + 2 * h * letters, (size_t) letters * sizeof(float));
	AddRows(row, weights, hidden, 2 * h, letters);
	float most = row[0];
	for (long i = 1; i < letters; i++)
		most = std::max(most, row[i]);
	double sum = 0;
	for (long i = 0; i < letters; i++)
		sum += exp((double) (row[i] - most));
	const float all = most + (float) log(sum);
	for (long i = 0; i < letters; i++)
		row[i] -= all;
	return isfinite(sum);
}


float*
InkLetterChances(const InkReaderModel* model, const InkReaderPoint* points, const long* counts, long strokes,
				 long* frames, long* columns)
{
	float* hidden = HiddenRows(model, points, counts, strokes, frames);
	if (hidden == nullptr)
		return nullptr;
	const long letters = model->fLetters + 1;
	*columns = letters;
	float* chances = (float*) malloc((size_t) (*frames * letters) * sizeof(float));
	bool ok = chances != nullptr;
	for (long t = 0; ok && t < *frames; t++)
		ok = LetterRow(model, hidden + t * 2 * model->fHidden, chances + t * letters);
	free(hidden);
	if (!ok)
	{
		free(chances);
		return nullptr;
	}
	return chances;
}


/*------------------------------------------------------------------------
	Learning a hand
------------------------------------------------------------------------*/

static inline double
AddLogs(double a, double b)
{
	if (a < b)
		std::swap(a, b);
	return b <= kNever ? a : a + log1p(exp(b - a));
}


// How the last layer's sums should move for the ink to say the word: at each
// curve the word's share of each letter less the letter's chance (the slope
// of the logarithm of the word's chance, connectionist temporal
// classification: Graves and others, 2006).  `chances` becomes it.  `places`
// is the word with "no letter" before, between and after its letters, `table`
// room for frames * count and 3 * count.  ==> false when the ink cannot say it
static bool
TowardsWord(float* chances, long frames, long letters, const uint8_t* places, long count, double* table)
{
	double* forward = table;					// up to and with a curve, at a place
	double* later = table + frames * count;		// after a curve, from a place
	double* now = later + count;
	double* share = now + count;
	for (long t = 0; t < frames; t++)
		for (long k = 0; k < count; k++)
		{
			double way = t == 0 ? (k <= 1 ? 0 : kNever) : forward[(t - 1) * count + k];
			if (t > 0 && k > 0)
				way = AddLogs(way, forward[(t - 1) * count + k - 1]);
			// (a letter straight after another, unless they are the same)
			if (t > 0 && k > 1 && places[k] != 0 && places[k] != places[k - 2])
				way = AddLogs(way, forward[(t - 1) * count + k - 2]);
			forward[t * count + k] = way <= kNever ? kNever : way + chances[t * letters + places[k]];
		}
	const double* end = forward + (frames - 1) * count;
	const double all = AddLogs(end[count - 1], end[count - 2]);
	if (all <= kNever)
		return false;
	for (long k = 0; k < count; k++)
		later[k] = k >= count - 2 ? 0 : kNever;
	for (long t = frames - 1; t >= 0; t--)
	{
		float* row = chances + t * letters;
		for (long k = 0; k < count; k++)
		{
			const double through = forward[t * count + k] <= kNever || later[k] <= kNever ? kNever : forward[t * count + k] + later[k] - all;
			share[k] = through <= kNever ? 0 : exp(through);
			now[k] = later[k] <= kNever ? kNever : later[k] + row[places[k]];
		}
		for (long k = 0; k < count; k++)
		{
			double way = now[k];
			if (k + 1 < count)
				way = AddLogs(way, now[k + 1]);
			if (k + 2 < count && places[k] != 0 && places[k] != places[k + 2])
				way = AddLogs(way, now[k + 2]);
			later[k] = way;
		}
		for (long i = 0; i < letters; i++)
			row[i] = -expf(row[i]);
		for (long k = 0; k < count; k++)
			row[places[k]] += (float) share[k];
	}
	return true;
}


bool
LearnInkWord(InkReaderModel* model, const InkReaderPoint* points, const long* counts, long strokes, const char* text)
{
	const long length = (long) strlen(text), letters = model->fLetters + 1, wide = 2 * model->fHidden;
	if (length == 0 || length >= kInkReaderMaxLength)
		return false;
	uint8_t places[2 * kInkReaderMaxLength + 1];
	const long count = 2 * length + 1;
	for (long i = 0; i < length; i++)
	{
		const char* at = (const char*) memchr(model->fAlphabet, text[i], (size_t) model->fLetters);
		if (at == nullptr)
			return false;
		places[2 * i] = 0;
		places[2 * i + 1] = (uint8_t) (at - model->fAlphabet + 1);
	}
	places[2 * length] = 0;

	const size_t size = model->fCount - model->fLast;
	float* const weights = model->fWeights + model->fLast;
	if (model->fGiven == nullptr)
	{
		if ((model->fGiven = (float*) malloc(size * sizeof(float))) == nullptr)
			return false;
		memcpy(model->fGiven, weights, size * sizeof(float));
	}
	long frames = 0;
	float* hidden = HiddenRows(model, points, counts, strokes, &frames);
	if (hidden == nullptr || frames > kMostLearnFrames)
	{
		free(hidden);
		return false;
	}
	float* rows = (float*) malloc((size_t) (frames * letters) * sizeof(float));
	float* before = (float*) malloc(size * sizeof(float));
	double* table = (double*) malloc((size_t) (frames * count + 3 * count) * sizeof(double));
	bool ok = rows != nullptr && before != nullptr && table != nullptr;
	if (ok)
		memcpy(before, weights, size * sizeof(float));
	bool moved = false;
	for (int step = 0; ok && step < kLearnSteps; step++)
	{
		for (long t = 0; ok && t < frames; t++)
			ok = LetterRow(model, hidden + t * wide, rows + t * letters);
		ok = ok && TowardsWord(rows, frames, letters, places, count, table);
		if (!ok)
			break;
		moved = true;
		for (long t = 0; t < frames; t++)
		{
			for (long i = 0; i < wide; i++)
				AddTimes(weights + i * letters, rows + t * letters, kLearnRate * hidden[t * wide + i], letters);
			AddTimes(weights + wide * letters, rows + t * letters, kLearnRate, letters);
		}
		for (size_t i = 0; ok && i < size; i++)
			ok = fabsf(weights[i]) <= kMostWeight;		// (nor is one that is no number)
	}
	if (ok)
		model->fLearnt++;
	else if (moved)
		memcpy(weights, before, size * sizeof(float));
	free(hidden);
	free(rows);
	free(before);
	free(table);
	return ok;
}


long
InkWordsLearnt(const InkReaderModel* model)
{
	return model->fLearnt;
}


void
ForgetInkWords(InkReaderModel* model)
{
	if (model->fGiven != nullptr)
		memcpy(model->fWeights + model->fLast, model->fGiven, (model->fCount - model->fLast) * sizeof(float));
	model->fLearnt = 0;
}


// The file: "NINL", its version (1), the network's own sum, how many words
// were learnt, how many weights, the weights, and the sum of all that.

const size_t	kLearntHead		= 28;

uint64_t
InkInside::Sum(const uint8_t* p, size_t n, uint64_t sum)
{
	for (; n > 0; n--)
		sum = (sum ^ *p++) * 0x100000001b3u;
	return sum;
}


void
InkInside::PutLong(uint8_t* p, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		p[i] = (uint8_t) (v >> (24 - 8 * i));
}


void
InkInside::PutSum(uint8_t* p, uint64_t v)
{
	PutLong(p, (uint32_t) (v >> 32));
	PutLong(p + 4, (uint32_t) v);
}


bool
InkInside::SaveInkFile(const char* path, const uint8_t* bytes, size_t size)
{
	char fresh[4096];
	const int length = path != nullptr ? snprintf(fresh, sizeof(fresh), "%s.new", path) : 0;
	if (length <= 0 || (size_t) length >= sizeof(fresh))
		return false;
	// (written beside it and put in its place, so that there is always a whole one)
#if defined(__unix__) || defined(__APPLE__)
	remove(fresh);
	const int fd = open(fresh, O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
	FILE* f = fd >= 0 ? fdopen(fd, "wb") : nullptr;
	if (fd >= 0 && f == nullptr)
		close(fd);
#else
	FILE* f = fopen(fresh, "wb");
#endif
	bool ok = f != nullptr && fwrite(bytes, 1, size, f) == size && fflush(f) == 0;
#if defined(__unix__) || defined(__APPLE__)
	ok = ok && fsync(fileno(f)) == 0;
#endif
	if (f != nullptr)
		ok = fclose(f) == 0 && ok;
#ifdef _WIN32
	if (ok)
		remove(path);			// (its rename does not replace)
#endif
	ok = ok && rename(fresh, path) == 0;
	if (!ok && f != nullptr)
		remove(fresh);
	return ok;
}


bool
SaveInkWords(const InkReaderModel* model, const char* path)
{
	const size_t count = model->fCount - model->fLast, size = kLearntHead + 4 * count + 8;
	uint8_t* bytes = (uint8_t*) malloc(size);
	if (bytes == nullptr)
		return false;
	memcpy(bytes, "NINL", 4);
	PutLong(bytes + 4, 1);
	PutSum(bytes + 8, model->fSum);
	PutLong(bytes + 16, 0);
	PutLong(bytes + 20, (uint32_t) model->fLearnt);
	PutLong(bytes + 24, (uint32_t) count);
	for (size_t i = 0; i < count; i++)
	{
		uint32_t bits;
		memcpy(&bits, &model->fWeights[model->fLast + i], sizeof(bits));
		PutLong(bytes + kLearntHead + 4 * i, bits);
	}
	PutSum(bytes + size - 8, Sum(bytes, size - 8));
	const bool ok = SaveInkFile(path, bytes, size);
	free(bytes);
	return ok;
}


bool
LoadInkWords(InkReaderModel* model, const char* path)
{
	const size_t count = model->fCount - model->fLast, size = kLearntHead + 4 * count + 8;
	FILE* f = fopen(path, "rb");
	if (f == nullptr)
		return false;
	uint8_t* bytes = (uint8_t*) malloc(size);
	float* weights = (float*) malloc(count * sizeof(float));
	uint8_t sums[16];
	bool ok = bytes != nullptr && weights != nullptr && fread(bytes, 1, size, f) == size && fgetc(f) == EOF;
	fclose(f);
	if (ok)
	{
		PutSum(sums, model->fSum);
		PutSum(sums + 8, Sum(bytes, size - 8));
		ok = memcmp(bytes, "NINL", 4) == 0 && Long(bytes + 4) == 1 && memcmp(bytes + 8, sums, 8) == 0
		  && Long(bytes + 16) == 0 && Long(bytes + 20) <= 0x7fffffff && Long(bytes + 24) == count && memcmp(bytes + size - 8, sums + 8, 8) == 0;
	}
	for (size_t i = 0; ok && i < count; i++)
	{
		const uint32_t bits = Long(bytes + kLearntHead + 4 * i);
		memcpy(&weights[i], &bits, sizeof(bits));
		ok = fabsf(weights[i]) <= kMostWeight;
	}
	if (ok && model->fGiven == nullptr)
	{
		ok = (model->fGiven = (float*) malloc(count * sizeof(float))) != nullptr;
		if (ok)
			memcpy(model->fGiven, model->fWeights + model->fLast, count * sizeof(float));
	}
	if (ok)
	{
		memcpy(model->fWeights + model->fLast, weights, count * sizeof(float));
		model->fLearnt = (long) Long(bytes + 20);
	}
	free(bytes);
	free(weights);
	return ok;
}


/*------------------------------------------------------------------------
	The words, as a tree of their letters
------------------------------------------------------------------------*/

struct WordNode
{
	uint32_t	fChild : 23;	// its first letter after this, the others follow it; 0 for none
	uint32_t	fLetter : 7;
	uint32_t	fMore : 1;		// another letter in this one's place follows
	uint32_t	fEnds : 1;		// a word ends here
	float		fBonus;
};
const long	kMostNodes	= 1 << 23;

static inline long	After(const WordNode* nodes, long c)	{ return nodes[c].fMore ? c + 1 : 0; }		// in its place; 0: none

struct InkReaderWords
{
	WordNode*	fNodes;		// the first is the root
};

// The tree while it grows
struct NewNode
{
	int32_t	fChild;		// 0 for none
	int32_t	fNext;		// the next letter in this one's place; 0 for none
	char	fLetter;
	bool	fEnds;
	float	fBonus;
};

struct NewWords
{
	NewNode*	fNodes;
	long		fCount, fRoom;
};


static long
Child(const NewWords* words, long node, char letter)
{
	for (long c = words->fNodes[node].fChild; c != 0; c = words->fNodes[c].fNext)
		if (words->fNodes[c].fLetter == letter)
			return c;
	return 0;
}


static bool
AddWord(NewWords* words, const char* word, float bonus)
{
	long node = 0;
	for (; *word != 0; word++)
	{
		long child = Child(words, node, *word);
		if (child == 0)
		{
			if (words->fCount == words->fRoom)
			{
				long room = words->fRoom * 2;
				NewNode* more = room <= kMostNodes ? (NewNode*) realloc(words->fNodes, (size_t) room * sizeof(NewNode)) : nullptr;
				if (more == nullptr)
					return false;
				words->fNodes = more;
				words->fRoom = room;
			}
			child = words->fCount++;
			NewNode fresh = { 0, words->fNodes[node].fChild, *word, false, 0 };
			words->fNodes[child] = fresh;
			words->fNodes[node].fChild = (int32_t) child;
		}
		node = child;
	}
	words->fNodes[node].fEnds = true;
	words->fNodes[node].fBonus = bonus;
	return true;
}


// The letters that may follow a letter side by side, in the order they were in
static InkReaderWords*
Fitted(const NewWords* from)
{
	InkReaderWords* words = (InkReaderWords*) malloc(sizeof(InkReaderWords));
	WordNode* nodes = (WordNode*) malloc((size_t) from->fCount * sizeof(WordNode));
	if (words == nullptr || nodes == nullptr)
	{
		free(words);
		free(nodes);
		return nullptr;
	}
	words->fNodes = nodes;
	nodes[0] = { (uint32_t) from->fNodes[0].fChild, 0, 0, 0, 0 };
	long count = 1;
	for (long i = 0; i < count; i++)
	{
		long c = (long) nodes[i].fChild;		// (still where it was in `from`)
		if (c != 0)
			nodes[i].fChild = (uint32_t) count;
		for (; c != 0; c = from->fNodes[c].fNext)
		{
			const NewNode& n = from->fNodes[c];
			nodes[count++] = { (uint32_t) n.fChild, (uint32_t) n.fLetter, n.fNext != 0, n.fEnds, n.fBonus };
		}
	}
	return words;
}


InkReaderWords*
LoadInkReaderWords(const char* path)
{
	FILE* f = path != nullptr ? fopen(path, "rb") : nullptr;
	if (f == nullptr)
		return nullptr;
	NewWords all = { (NewNode*) calloc(1024, sizeof(NewNode)), 1, 1024 };
	bool ok = all.fNodes != nullptr;
	// (anything that is not such a line, and the file is damaged: a list that
	// is partly wrong would only read worse, and nobody would know why)
	bool whole = false;
	long count = 0;
	char line[kInkReaderMaxLength + 32];
	while (ok && fgets(line, sizeof(line), f) != nullptr)
	{
		char* end = strchr(line, '\n');
		ok = end != nullptr && !whole;
		if (!ok)
			break;
		*end = 0;
		double number = 0;
		char* tab = strchr(line, '\t');
		if (tab != nullptr)
		{
			*tab = 0;
			number = strtod(tab + 1, &end);
			ok = end != tab + 1 && *end == 0;
		}
		if (line[0] == 0)
		{
			// the last line: how many words there were
			whole = true;
			ok = ok && tab != nullptr && count > 0 && number == count;
			continue;
		}
		for (const char* p = line; ok && *p != 0; p++)
			ok = *p >= ' ' && *p <= '~' && !(*p >= 'A' && *p <= 'Z');
		ok = ok && strlen(line) < (size_t) kInkReaderMaxLength - 4 && fabs(number) <= kMostBonus && AddWord(&all, line, (float) number);
		count++;
	}
	ok = ok && whole && !ferror(f);
	fclose(f);
	InkReaderWords* words = ok ? Fitted(&all) : nullptr;
	free(all.fNodes);
	return words;
}


void
FreeInkReaderWords(InkReaderWords* words)
{
	if (words != nullptr)
		free(words->fNodes);
	free(words);
}


/*------------------------------------------------------------------------
	The search: at each curve the likeliest beginnings of the word so far
------------------------------------------------------------------------*/

enum { kInWord, kMarks, kFree };	// in a listed word; after it, in its end marks; in what is no listed word
									// (kFree's node: 1 once it has a letter, 0 while only figures and marks)

struct Beginning				// one of the beam
{
	char		fText[kInkReaderMaxLength];
	int			fLength;
	int			fLast;				// the last letter's column; 0 for none
	int			fKind;
	int32_t		fNode;				// kInWord: where in the tree.  kMarks: how many marks
	uint32_t	fHash;				// of its text
	double		fBlank, fLetter;	// its chance ending in no letter, and in its last
};

struct Next						// what may be one of the next: one of the beam, as it is or with a letter more
{
	double		fBlank, fLetter, fBoth;
	uint32_t	fHash;				// of its text
	int32_t		fNode;
	int16_t		fMore;				// the one before it of the same place in the table; -1 for none
	uint8_t		fFrom, fColumn, fKind;		// column 0: as it is
};
static_assert(kBeam <= 256, "fFrom");

const long	kHashSize	= 2048;
const long	kMostNew	= 8000;


// "20" and "1970" before an s: how much likelier a decade is than the number.
// Without it the s costs what a letter does in no word, and a 5 is read for it
// or nothing.  ("305" and "30s" are both met, "19705" hardly.)
const double	kDecade	= 0.5;
const double	kYears	= 3;

static double
DecadeBonus(const Beginning& b, char letter)		// 0: none
{
	const char* s = b.fText;
	const int n = b.fLength;
	if (letter != 's' || b.fKind != kFree || b.fNode != 0 || (n != 2 && n != 4) || s[n - 1] != '0')
		return 0;
	for (int i = 0; i < n; i++)
		if (s[i] < '0' || s[i] > '9')
			return 0;
	if (n == 2)
		return s[0] != '0' ? kDecade : 0;
	return (s[0] == '1' && s[1] >= '7') || (s[0] == '2' && s[1] == '0') ? kYears : 0;
}


static double
AddChances(double a, double b)
{
	if (a < b)
		std::swap(a, b);
	return b <= kNever / 2 ? a : a + log1p(exp(b - a));
}


struct Search
{
	const char*	fAlphabet;
	Beginning	fBeams[2][kBeam];
	Beginning*	fBeam;
	Next		fNew[kMostNew];
	int			fCount;
	int16_t		fHash[kHashSize];

	uint32_t	Hash(const Beginning& from, int column) const	{ return column != 0 ? from.fHash * 33 + (unsigned char) fAlphabet[column - 1] : from.fHash; }

	bool	SameText(const Next& n, const Beginning& from, int column) const
	{
		const Beginning& other = fBeam[n.fFrom];
		if (&other == &from)
			return n.fColumn == column;			// (each letter has one column)
		const int length = from.fLength + (column != 0);
		if (other.fLength + (n.fColumn != 0) != length)
			return false;
		const int both = std::min(from.fLength, other.fLength);
		if (memcmp(other.fText, from.fText, (size_t) both) != 0)
			return false;
		// (the last letter, where one has it in its text and the other as its column)
		return both == length || (n.fColumn != 0 ? fAlphabet[n.fColumn - 1] : other.fText[both]) == (column != 0 ? fAlphabet[column - 1] : from.fText[both]);
	}

	// The beginning `from` of the beam with a letter more (`column` 0: as it is)
	Next*	Find(int from, int column, int kind, long node)
	{
		const Beginning& b = fBeam[from];
		const uint32_t text = Hash(b, column), hash = (text ^ (uint32_t) (kind * 31 + node)) * 2654435761u;
		int16_t* const last = &fHash[(hash ^ hash >> 15) % kHashSize];
		for (int i = *last; i >= 0; i = fNew[i].fMore)
		{
			Next& n = fNew[i];
			if (n.fHash == text && n.fKind == kind && n.fNode == node && SameText(n, b, column))
				return &n;
		}
		if (fCount == kMostNew || b.fLength + (column != 0) >= kInkReaderMaxLength)
			return nullptr;
		Next& n = fNew[fCount];
		n = { kNever, kNever, 0, text, (int32_t) node, *last, (uint8_t) from, (uint8_t) column, (uint8_t) kind };
		*last = (int16_t) fCount++;
		return &n;
	}
};


long
ReadInk(const InkReaderModel* model, const InkReaderWords* words, const InkReaderPoint* points, const long* counts,
		long strokes, InkReaderWord* out, long room)
{
	long frames, columns;
	float* chances = InkLetterChances(model, points, counts, strokes, &frames, &columns);
	const long found = chances != nullptr ? ReadInkChances(model, words, chances, frames, columns, out, room) : 0;
	free(chances);
	return found;
}


long
ReadInkChances(const InkReaderModel* model, const InkReaderWords* words, const float* chances, long frames, long columns,
			   InkReaderWord* out, long room)
{
	if (room < 1)
		return 0;

	if (words == nullptr)
	{
		// letter by letter: the likeliest at each curve
		long last = 0, n = 0;
		double score = 0;
		for (long t = 0; t < frames; t++)
		{
			const float* row = chances + t * columns;
			long best = std::max_element(row, row + columns) - row;
			score += row[best];
			if (best != last && best != 0 && n < kInkReaderMaxLength - 1)
				out[0].fText[n++] = model->fAlphabet[best - 1];
			last = best;
		}
		out[0].fText[n] = 0;
		out[0].fScore = score;
		return n > 0;
	}

	Search* search = (Search*) malloc(sizeof(Search));
	long found = 0;
	if (search != nullptr)
	{
		const WordNode* nodes = words->fNodes;
		search->fAlphabet = model->fAlphabet;
		Beginning* beam = search->fBeam = search->fBeams[0];
		memset(beam, 0, sizeof(Beginning));
		beam[0].fLetter = kNever;
		long held = 1;
		int32_t children[128] = {};					// of the node in hand, by their letters
		for (long t = 0; t < frames; t++)
		{
			const float* row = chances + t * columns;
			int live[128], lives = 0;
			for (int i = 1; i < columns; i++)
				if (row[i] > kLeastChance)
					live[lives++] = i;
			search->fCount = 0;
			memset(search->fHash, 0xff, sizeof(search->fHash));
			for (int k = 0; k < held; k++)
			{
				const Beginning& b = beam[k];
				const double both = AddChances(b.fBlank, b.fLetter);
				Next* same = search->Find(k, 0, b.fKind, b.fNode);
				if (same != nullptr)
				{
					same->fBlank = AddChances(same->fBlank, both + row[0]);
					if (b.fLast != 0)
						// the same letter again with nothing between: still the one
						same->fLetter = AddChances(same->fLetter, b.fLetter + row[b.fLast]);
				}
				const bool inWord = b.fKind == kInWord, atStart = inWord && b.fNode == 0;
				const bool ends = inWord && nodes[b.fNode].fEnds;
				const long first = inWord && lives > 0 ? (long) nodes[b.fNode].fChild : 0;
				for (long c = first; c != 0; c = After(nodes, c))
					children[nodes[c].fLetter] = (int32_t) c;
				for (int j = 0; j < lives; j++)
				{
					const char letter = model->fAlphabet[live[j] - 1];
					// (a letter twice needs nothing between the two)
					const double chance = (live[j] == b.fLast ? b.fBlank : both) + row[live[j]];
					auto add = [&](int kind, long node, double more)
					{
						Next* next = search->Find(k, live[j], kind, node);
						if (next != nullptr)
							next->fLetter = AddChances(next->fLetter, chance + more);
					};
					if (inWord)
					{
						const char small = letter >= 'A' && letter <= 'Z' ? (char) (letter + 'a' - 'A') : letter;
						const long child = small == letter || atStart ? children[(unsigned char) small] : 0;
						if (child != 0)
							add(kInWord, child, 0);
					}
					if ((ends || (b.fKind == kMarks && b.fNode < 2) || b.fKind == kFree) && strchr(".,?!;:\"'", letter) != nullptr)
						add(kMarks, b.fKind == kMarks ? b.fNode + 1 : 1, ends ? nodes[b.fNode].fBonus : 0);
					if ((atStart || b.fKind == kFree) && letter != ' ')
					{
						const bool isLetter = (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
						const long hasLetter = isLetter || (b.fKind == kFree && b.fNode == 1);
						const double decade = DecadeBonus(b, letter);
						add(kFree, hasLetter, decade != 0 ? decade : -(hasLetter ? kUnlistedCost : kSymbolCost));
					}
				}
				for (long c = first; c != 0; c = After(nodes, c))
					children[nodes[c].fLetter] = 0;
			}
			int order[kMostNew];
			for (int i = 0; i < search->fCount; i++)
			{
				order[i] = i;
				search->fNew[i].fBoth = AddChances(search->fNew[i].fBlank, search->fNew[i].fLetter);
			}
			held = std::min((long) search->fCount, kBeam);
			std::partial_sort(order, order + held, order + search->fCount, [&](int a, int b)
				{
					const double x = search->fNew[a].fBoth, y = search->fNew[b].fBoth;
					return x != y ? x > y : a < b;
				});
			Beginning* const after = search->fBeams[beam == search->fBeams[0]];
			for (long i = 0; i < held; i++)
			{
				const Next& n = search->fNew[order[i]];
				const Beginning& from = beam[n.fFrom];
				Beginning& b = after[i];
				memcpy(b.fText, from.fText, (size_t) from.fLength);
				b.fLength = from.fLength;
				if (n.fColumn != 0)
					b.fText[b.fLength++] = model->fAlphabet[n.fColumn - 1];
				b.fText[b.fLength] = 0;
				b.fLast = n.fColumn != 0 ? n.fColumn : from.fLast;
				b.fKind = n.fKind;
				b.fNode = n.fNode;
				b.fHash = n.fHash;
				b.fBlank = n.fBlank;
				b.fLetter = n.fLetter;
			}
			beam = search->fBeam = after;
		}

		// what is a whole word, the same spelling come by two ways added up
		for (long k = 0; k < held; k++)
		{
			const Beginning& b = beam[k];
			if (b.fLength == 0 || (b.fKind == kInWord && !nodes[b.fNode].fEnds))
				continue;
			const double score = AddChances(b.fBlank, b.fLetter) + (b.fKind == kInWord ? nodes[b.fNode].fBonus : 0);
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
			std::sort(out, out + found, [](const InkReaderWord& x, const InkReaderWord& y) { return x.fScore > y.fScore; });
		}
	}
	free(search);
	return found;
}


/*------------------------------------------------------------------------
	Listed words like other guesses
------------------------------------------------------------------------*/

const long		kMostHints		= 16;
const float		kMostSlips		= 2;
const float		kTooFar			= 99;
const double	kFaintest		= 1e-9;		// no letter is less likely than this

const char		kAlike[]		= "aouaceceolilrvrnunuvvynhhbftijgyqgmnwuosszl1i1o0s5z2g9b6t7";	// pairs written much alike


// The words' tree walked, no further than the hints allow.  The chance of a beginning of a
// word is carried on from the one a letter shorter, and worked out only on the way to a word
// that is near enough.
struct Walk
{
	const WordNode*			fNodes;
	long					fFrames, fHints;
	const InkReaderHint*	fHint;
	char					fTexts[kMostHints][kInkReaderMaxLength];	// small, without the marks around them
	long					fLengths[kMostHints];
	double*					fLetters;			// for each curve: no letter, then a character of fRow each, the likeliest 1
	long					fRow[128];			// 0 for none
	long					fColumns;
	double					fMost;				// what the likeliest of each curve come to
	double*					fBeginnings;		// for each length and curve: ending in no letter, and in its last
	long					fDone;				// lengths worked out
	long					fDeepest;
	char					fText[kInkReaderMaxLength];
	uint8_t					fHalf[128][256];	// 1 for letters written much alike
	// for each length: the hints still near enough, and how far each beginning of theirs is
	// (only of two letters more or less: further ones are too far)
	long					fNear[kInkReaderMaxLength];
	uint8_t					fWho[kInkReaderMaxLength][kMostHints];
	float					fSlips[kInkReaderMaxLength][kMostHints][kInkReaderMaxLength + 1];
	InkReaderWord*			fOut;
	long					fRoom, fFound;

	double*	At(long length) const	{ return fBeginnings + 2 * length * fFrames; }

	// The chance of the first `length` letters
	void	Work(long length)
	{
		const double* before = At(length - 1);
		double* now = At(length);
		const long letter = fRow[(unsigned char) fText[length - 1]];
		const bool twice = length > 1 && fText[length - 1] == fText[length - 2];
		double blank = 0, last = 0;
		for (long t = 0; t < fFrames; t++)
		{
			const double* row = fLetters + t * fColumns;
			const double from = t == 0 ? (double) (length == 1) : before[2 * t - 2] + (twice ? 0 : before[2 * t - 1]);
			const double held = blank + last;
			last = (last + from) * row[letter];
			blank = held * row[0];
			now[2 * t] = blank;
			now[2 * t + 1] = last;
		}
	}

	void	Word(long length, float slips, float bonus)
	{
		for (long i = 0; i < fHints; i++)
			if (strcmp(fTexts[i], fText) == 0)
				return;
		for (; fDone < length; fDone++)
			Work(fDone + 1);
		const double* end = At(length) + 2 * (fFrames - 1);
		const double chance = end[0] + end[1];
		if (!(chance > 0))
			return;
		const double score = log(chance) + fMost + bonus - slips;
		long at = fFound;
		while (at > 0 && score > fOut[at - 1].fScore)
			at--;
		if (at == fRoom)
			return;
		if (fFound < fRoom)
			fFound++;
		memmove(fOut + at + 1, fOut + at, (size_t) (fFound - 1 - at) * sizeof(InkReaderWord));
		strcpy(fOut[at].fText, fText);
		fOut[at].fScore = score;
	}

	// The words that go on from the node, `length` letters down
	void	From(long node, long length)
	{
		if (length == fDeepest)
			return;
		for (long c = fNodes[node].fChild; c != 0; c = After(fNodes, c))
		{
			const char letter = (char) fNodes[c].fLetter;
			if (fRow[(unsigned char) letter] == 0)
				continue;
			const uint8_t* half = fHalf[(unsigned char) letter];
			const long now = length + 1;
			float whole = kTooFar;				// the word so far
			long near = 0;
			for (long k = 0; k < fNear[length]; k++)
			{
				const long who = fWho[length][k], n = fLengths[who];
				const float* above = fSlips[length][who];
				float* row = fSlips[now][who];
				const long from = std::max(now - (long) kMostSlips, 0L), to = std::min(now + (long) kMostSlips, n);
				float least = kTooFar;
				for (long j = from; j <= to; j++)
				{
					float slips = above[j] + 1;
					if (j > 0)
					{
						const char its = fTexts[who][j - 1];
						slips = std::min(slips, above[j - 1] + (its == letter ? 0 : half[(unsigned char) its] ? 0.5f : 1));
						if (j > from)
							slips = std::min(slips, row[j - 1] + 1);
					}
					row[j] = slips;
					least = std::min(least, slips);
				}
				if (least > kMostSlips)
					continue;
				row[to + 1] = kTooFar;			// (the next length looks there)
				if (to == n)
					whole = std::min(whole, row[n]);
				fWho[now][near++] = (uint8_t) who;
			}
			if (near == 0)
				continue;
			fNear[now] = near;
			fText[length] = letter;
			fText[length + 1] = 0;
			fDone = std::min(fDone, length);
			if (fNodes[c].fEnds && whole <= kMostSlips)
				Word(length + 1, whole, fNodes[c].fBonus);
			From(c, length + 1);
		}
	}
};


long
WordsLikeInk(const InkReaderModel* model, const InkReaderWords* words, const float* chances, long frames, long columns,
			 const InkReaderHint* hints, long count, InkReaderWord* out, long room)
{
	Walk* walk = room > 0 && frames > 0 ? (Walk*) calloc(1, sizeof(Walk)) : nullptr;
	if (walk == nullptr)
		return 0;
	walk->fNodes = words->fNodes;
	walk->fOut = out;
	walk->fRoom = room;
	walk->fFrames = frames;
	for (long i = 0; i < count && walk->fHints < kMostHints; i++)
	{
		const char* s = hints[i].fText;
		s += strspn(s, ".,?!;:\"() ");
		size_t n = strlen(s);
		while (n > 0 && strchr(".,?!;:\"() ", s[n - 1]) != nullptr)
			n--;
		if (n == 0 || n >= (size_t) kInkReaderMaxLength || !(hints[i].fFar <= kMostSlips))
			continue;
		const long h = walk->fHints++;
		for (size_t j = 0; j < n; j++)
			walk->fTexts[h][j] = s[j] >= 'A' && s[j] <= 'Z' ? (char) (s[j] + 'a' - 'A') : s[j];
		walk->fLengths[h] = (long) n;
		for (size_t j = 0; j <= n; j++)
			walk->fSlips[0][h][j] = hints[i].fFar + (float) j;
		walk->fWho[0][h] = (uint8_t) h;
		walk->fDeepest = std::max(walk->fDeepest, std::min((long) n + (long) kMostSlips, kInkReaderMaxLength - 1));
	}

	walk->fNear[0] = walk->fHints;
	for (const char* p = kAlike; *p != 0; p += 2)
		walk->fHalf[(int) p[0]][(int) p[1]] = walk->fHalf[(int) p[1]][(int) p[0]] = 1;

	// a capital counts as its small letter
	walk->fColumns = columns;
	for (long i = 1; i < columns; i++)
		walk->fRow[(unsigned char) model->fAlphabet[i - 1]] = i;
	walk->fLetters = (double*) malloc((size_t) (frames * columns) * sizeof(double));
	walk->fBeginnings = (double*) malloc((size_t) ((walk->fDeepest + 1) * frames * 2) * sizeof(double));
	if (walk->fHints > 0 && walk->fLetters != nullptr && walk->fBeginnings != nullptr)
	{
		for (long t = 0; t < frames; t++)
		{
			const float* from = chances + t * columns;
			double* row = walk->fLetters + t * columns;
			const double most = *std::max_element(from, from + columns), faintest = kFaintest * exp(-most);
			walk->fMost += most;
			for (long i = 0; i < columns; i++)
				row[i] = exp(from[i] - most);
			for (int c = 'a'; c <= 'z'; c++)
				if (walk->fRow[c] != 0 && walk->fRow[c + 'A' - 'a'] != 0)
					row[walk->fRow[c]] += row[walk->fRow[c + 'A' - 'a']];
			for (long i = 0; i < columns; i++)
				row[i] = std::max(row[i], faintest);
		}
		memset(walk->fBeginnings, 0, (size_t) (2 * frames) * sizeof(double));
		double none = 1;							// (nothing written yet)
		for (long t = 0; t < frames; t++)
			walk->fBeginnings[2 * t] = none *= walk->fLetters[t * columns];
		walk->From(0, 0);
	}
	const long found = walk->fFound;
	free(walk->fLetters);
	free(walk->fBeginnings);
	free(walk);
	return found;
}
